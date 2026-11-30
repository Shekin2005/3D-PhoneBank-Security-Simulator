// Implements the local HTTP API, request parsing, and route handling.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include "ApiServer.h"
#include <openssl/rand.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
constexpr size_t MaxHeaderBytes = 16384;
constexpr size_t MaxBodyBytes = 16384;
constexpr size_t MaxSessions = 128;
constexpr int ClientTimeoutMs = 2500;

// Converts text to lowercase for case-insensitive comparisons.
std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

// Escapes special characters before text is placed in JSON.
std::string JsonEscape(const std::string& value) {
    std::ostringstream result;
    for (unsigned char ch : value) {
        switch (ch) {
        case '"': result << "\\\""; break;
        case '\\': result << "\\\\"; break;
        case '\b': result << "\\b"; break;
        case '\f': result << "\\f"; break;
        case '\n': result << "\\n"; break;
        case '\r': result << "\\r"; break;
        case '\t': result << "\\t"; break;
        default:
            if (ch < 0x20) {
                result << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                       << static_cast<int>(ch) << std::dec;
            } else {
                result << static_cast<char>(ch);
            }
        }
    }
    return result.str();
}

// Converts one hexadecimal character to its numeric value.
int HexValue(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

// Decodes one URL-encoded form value and rejects invalid input.
bool DecodeFormValue(const std::string& value, std::string& decoded) {
    decoded.clear();
    if (value.size() > 4096) return false;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') {
            decoded.push_back(' ');
        } else if (value[i] == '%') {
            if (i + 2 >= value.size()) return false;
            const int high = HexValue(value[i + 1]);
            const int low = HexValue(value[i + 2]);
            if (high < 0 || low < 0) return false;
            const char ch = static_cast<char>((high << 4) | low);
            if (ch == '\0') return false;
            decoded.push_back(ch);
            i += 2;
        } else {
            decoded.push_back(value[i]);
        }
    }
    return true;
}

// Splits a form body into unique, decoded key/value pairs.
bool ParseForm(const std::string& body, std::unordered_map<std::string, std::string>& fields) {
    if (body.size() > MaxBodyBytes) return false;
    size_t start = 0;
    while (start <= body.size()) {
        const size_t end = body.find('&', start);
        const std::string pair = body.substr(start, end == std::string::npos ? end : end - start);
        if (!pair.empty()) {
            const size_t equal = pair.find('=');
            const std::string keyRaw = pair.substr(0, equal);
            const std::string valueRaw = equal == std::string::npos ? "" : pair.substr(equal + 1);
            std::string key, value;
            if (!DecodeFormValue(keyRaw, key) || !DecodeFormValue(valueRaw, value) ||
                key.empty() || !fields.emplace(std::move(key), std::move(value)).second) return false;
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return true;
}

// Parses a positive integer only when the full string is valid.
bool ParsePositiveInt(const std::string& value, int& number) {
    if (value.empty() || value.size() > 10) return false;
    for (char ch : value) if (ch < '0' || ch > '9') return false;
    try {
        const long long parsed = std::stoll(value);
        if (parsed <= 0 || parsed > std::numeric_limits<int>::max()) return false;
        number = static_cast<int>(parsed);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// Parses a bounded positive whole-number amount expressed in cents.
bool ParseCents(const std::string& value, long long& cents) {
    if (value.empty() || value.size() > 10) return false;
    for (char ch : value) if (ch < '0' || ch > '9') return false;
    try {
        cents = std::stoll(value);
        return cents > 0 && cents <= 1000000000;
    } catch (const std::exception&) {
        return false;
    }
}

// Formats binary data as lowercase hexadecimal text.
std::string Hex(const unsigned char* bytes, size_t count) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (size_t i = 0; i < count; ++i) out << std::setw(2) << static_cast<int>(bytes[i]);
    return out.str();
}

// Sends all response bytes, including when the socket writes partially.
bool SendAll(SOCKET socket, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int remaining = static_cast<int>(std::min(data.size() - sent,
                                                        static_cast<size_t>(std::numeric_limits<int>::max())));
        const int count = send(socket, data.data() + sent, remaining, 0);
        if (count <= 0) return false;
        sent += static_cast<size_t>(count);
    }
    return true;
}

// Returns the standard short label for an HTTP status code.
std::string StatusText(int code) {
    switch (code) {
    case 200: return "OK";
    case 201: return "Created";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Payload Too Large";
    case 500: return "Internal Server Error";
    default: return "Error";
    }
}
}

// Holds the parsed parts of one HTTP request.
struct ApiServer::Request {
    std::string method;
    std::string path;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
};

// Holds the status and body sent for one HTTP response.
struct ApiServer::Response {
    int status = 200;
    std::string body = "{}";
};

// Initializes the database-backed loopback API.
ApiServer::ApiServer(Database& database, unsigned short listenPort)
    : db(database), port(listenPort) {}

// Stops the server before object destruction.
ApiServer::~ApiServer() {
    Stop();
}

// Starts the Winsock listener and accept thread.
bool ApiServer::Start() {
    if (running.load()) return true;
    WSADATA data{};
    const int startup = WSAStartup(MAKEWORD(2, 2), &data);
    if (startup != 0) {
        SetStatus("Winsock startup failed: " + std::to_string(startup));
        return false;
    }
    winsockStarted = true;

    const SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCKET) {
        SetStatus("Local API socket creation failed: " + std::to_string(WSAGetLastError()));
        WSACleanup();
        winsockStarted = false;
        return false;
    }
    BOOL exclusive = TRUE;
    setsockopt(server, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
               reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        listen(server, 8) == SOCKET_ERROR) {
        const int error = WSAGetLastError();
        closesocket(server);
        SetStatus("Could not bind the local-only API on 127.0.0.1:" +
                  std::to_string(port) + " (Winsock " + std::to_string(error) + ")");
        WSACleanup();
        winsockStarted = false;
        return false;
    }
    listener = static_cast<std::uintptr_t>(server);
    running.store(true);
    SetStatus("Local-only API listening at 127.0.0.1:" + std::to_string(port));
    // Accepts loopback connections until shutdown.
    serverThread = std::thread(&ApiServer::AcceptLoop, this);
    return true;
}

// Closes the listener and joins the accept thread.
void ApiServer::Stop() {
    if (running.exchange(false)) {
        if (serverThread.joinable()) serverThread.join();
    } else if (serverThread.joinable()) {
        serverThread.join();
    }
    if (listener != static_cast<std::uintptr_t>(-1)) {
        closesocket(static_cast<SOCKET>(listener));
        listener = static_cast<std::uintptr_t>(-1);
    }
    if (winsockStarted) {
        WSACleanup();
        winsockStarted = false;
    }
    SetStatus("API server stopped");
    std::lock_guard<std::mutex> lock(sessionsMutex);
    sessions.clear();
}

// Reports whether the accept loop is active.
bool ApiServer::IsRunning() const {
    return running.load();
}

// Returns the configured loopback port.
unsigned short ApiServer::Port() const {
    return port;
}

// Returns the latest listener status under lock.
std::string ApiServer::Status() const {
    std::lock_guard<std::mutex> lock(statusMutex);
    return status;
}

// Updates the status message and API state.
void ApiServer::SetStatus(const std::string& value) {
    std::lock_guard<std::mutex> lock(statusMutex);
    status = value;
}

// Accepts loopback connections until shutdown.
void ApiServer::AcceptLoop() {
    const SOCKET server = static_cast<SOCKET>(listener);
    while (running.load()) {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(server, &readSet);
        timeval timeout{0, 100000};
        const int ready = select(0, &readSet, nullptr, nullptr, &timeout);
        if (!running.load()) break;
        if (ready == SOCKET_ERROR) {
            SetStatus("Local API listener failed: " + std::to_string(WSAGetLastError()));
            running.store(false);
            break;
        }
        if (ready == 0) continue;
        const SOCKET client = accept(server, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (running.load()) SetStatus("Local API accept failed: " + std::to_string(WSAGetLastError()));
            continue;
        }
        DWORD timeoutMs = ClientTimeoutMs;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        HandleClient(static_cast<std::uintptr_t>(client));
        closesocket(client);
    }
}

// Reads and responds to one HTTP client connection.
void ApiServer::HandleClient(std::uintptr_t handle) {
    const SOCKET client = static_cast<SOCKET>(handle);
    std::string data;
    data.reserve(4096);
    std::array<char, 2048> buffer{};
    size_t headerEnd = std::string::npos;
    // Read until the headers are complete, enforcing the configured size limit.
    while (headerEnd == std::string::npos && data.size() <= MaxHeaderBytes) {
        const int count = recv(client, buffer.data(), static_cast<int>(buffer.size()), 0);
        if (count <= 0) return;
        data.append(buffer.data(), static_cast<size_t>(count));
        headerEnd = data.find("\r\n\r\n");
    }
    if (headerEnd == std::string::npos) {
        SendAll(client, "HTTP/1.1 413 Payload Too Large\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        return;
    }

    Request request;
    // Parse the request line and headers before accepting any body data.
    const std::string headers = data.substr(0, headerEnd);
    std::istringstream lines(headers);
    std::string line;
    if (!std::getline(lines, line)) return;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::istringstream requestLine(line);
    std::string version;
    if (!(requestLine >> request.method >> request.path >> version) ||
        version != "HTTP/1.1" || request.path.empty() || request.path[0] != '/') {
        SendAll(client, "HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        return;
    }
    for (std::string headerLine; std::getline(lines, headerLine);) {
        if (!headerLine.empty() && headerLine.back() == '\r') headerLine.pop_back();
        const size_t colon = headerLine.find(':');
        if (colon == std::string::npos) continue;
        std::string name = Lower(headerLine.substr(0, colon));
        size_t valueStart = colon + 1;
        while (valueStart < headerLine.size() && headerLine[valueStart] == ' ') ++valueStart;
        request.headers[std::move(name)] = headerLine.substr(valueStart);
    }
    size_t contentLength = 0;
    const auto lengthHeader = request.headers.find("content-length");
    if (lengthHeader != request.headers.end()) {
        try {
            size_t parsed = 0;
            const unsigned long long length = std::stoull(lengthHeader->second, &parsed);
            if (parsed != lengthHeader->second.size() || length > MaxBodyBytes) {
                SendAll(client, "HTTP/1.1 413 Payload Too Large\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
                return;
            }
            contentLength = static_cast<size_t>(length);
        } catch (const std::exception&) {
            SendAll(client, "HTTP/1.1 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
            return;
        }
    }
    const size_t bodyStart = headerEnd + 4;
    // Read the declared body, then remove any query string from the route path.
    while (data.size() - bodyStart < contentLength) {
        const int count = recv(client, buffer.data(), static_cast<int>(buffer.size()), 0);
        if (count <= 0) return;
        data.append(buffer.data(), static_cast<size_t>(count));
    }
    request.body = data.substr(bodyStart, contentLength);
    const size_t query = request.path.find('?');
    if (query != std::string::npos) request.path.resize(query);

    Response response;
    // Turn route failures into a generic response and record the local error.
    try {
        response = Route(request);
    } catch (const std::exception& e) {
        db.query("INSERT INTO security_logs(action) VALUES(?)",
                 {std::string("Local API internal error: ") + e.what()});
        response = {500, "{\"error\":\"internal server error\"}"};
    }
    std::ostringstream wire;
    // Attach restrictive response headers before sending the route result.
    wire << "HTTP/1.1 " << response.status << ' ' << StatusText(response.status) << "\r\n"
         << "Content-Type: application/json; charset=utf-8\r\n"
         << "X-Content-Type-Options: nosniff\r\n"
         << "X-Frame-Options: DENY\r\n"
         << "Cache-Control: no-store\r\n"
         << "Content-Security-Policy: default-src 'none'; frame-ancestors 'none'\r\n"
         << "Connection: close\r\n"
         << "Content-Length: " << response.body.size() << "\r\n\r\n"
         << response.body;
    SendAll(client, wire.str());
}

// Resolves an authenticated bearer token to its user ID.
int ApiServer::SessionUser(const Request& request) const {
    const auto header = request.headers.find("authorization");
    if (header == request.headers.end() || header->second.rfind("Bearer ", 0) != 0) return 0;
    const std::string token = header->second.substr(7);
    if (token.size() != 64) return 0;
    std::lock_guard<std::mutex> lock(sessionsMutex);
    const auto session = sessions.find(token);
    return session == sessions.end() ? 0 : session->second;
}

// Dispatches an HTTP request to login, account, or data routes.
ApiServer::Response ApiServer::Route(const Request& request) {
    // Health checks do not require a signed-in session.
    if (request.method == "GET" && (request.path == "/health" || request.path == "/")) {
        return {200, "{\"status\":\"ok\",\"scope\":\"localhost\"}"};
    }

    // Validate credentials and create an in-memory login token.
    if (request.method == "POST" && request.path == "/api/login") {
        std::unordered_map<std::string, std::string> fields;
        if (!ParseForm(request.body, fields) || fields["username"].empty() ||
            fields["password"].empty() || fields["username"].size() > 64 ||
            fields["password"].size() > 256) {
            return {400, "{\"error\":\"invalid form data\"}"};
        }
        const int user = db.login(fields["username"], fields["password"]);
        if (user <= 0) {
            db.query("INSERT INTO security_logs(action) VALUES(?)",
                     {"Local API authentication rejected"});
            return {401, "{\"error\":\"authentication failed\"}"};
        }
        std::array<unsigned char, 32> bytes{};
        if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1)
            throw std::runtime_error("session token generation failed");
        const std::string token = Hex(bytes.data(), bytes.size());
        {
            std::lock_guard<std::mutex> lock(sessionsMutex);
            if (sessions.size() >= MaxSessions) sessions.erase(sessions.begin());
            sessions.emplace(token, user);
        }
        return {200, "{\"token\":\"" + token + "\",\"authenticated\":true}"};
    }

    // Require a valid session for every remaining customer-data route.
    const int user = SessionUser(request);
    if (request.method == "POST" && request.path == "/api/logout") {
        const auto header = request.headers.find("authorization");
        if (user <= 0 || header == request.headers.end()) return {401, "{\"error\":\"unauthorized\"}"};
        std::lock_guard<std::mutex> lock(sessionsMutex);
        sessions.erase(header->second.substr(7));
        return {200, "{\"logged_out\":true}"};
    }
    if (user <= 0) {
        db.query("INSERT INTO security_logs(action) VALUES(?)", {"Local API unauthenticated route denied"});
        return {401, "{\"error\":\"authentication required\"}"};
    }

    if (request.method == "GET" && request.path == "/api/customers") {
        const auto rows = db.query("SELECT id,name,username FROM users ORDER BY id");
        std::ostringstream json;
        json << "{\"customers\":[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) json << ',';
            json << "{\"id\":" << rows[i][0] << ",\"name\":\"" << JsonEscape(rows[i][1])
                 << "\",\"username\":\"" << JsonEscape(rows[i][2]) << "\"}";
        }
        json << "]}";
        return {200, json.str()};
    }

    if (request.method == "GET" && request.path == "/api/accounts") {
        const auto accounts = db.accounts(user);
        std::ostringstream json;
        json << "{\"accounts\":[";
        for (size_t i = 0; i < accounts.size(); ++i) {
            if (i) json << ',';
            json << "{\"id\":" << accounts[i].id << ",\"number\":\""
                 << JsonEscape(accounts[i].number) << "\",\"type\":\""
                 << JsonEscape(accounts[i].type) << "\",\"category\":\""
                 << JsonEscape(accounts[i].category) << "\",\"nickname\":\""
                 << JsonEscape(accounts[i].nickname) << "\",\"status\":\""
                 << JsonEscape(accounts[i].status) << "\",\"opened_at\":\""
                 << JsonEscape(accounts[i].openedAt) << "\",\"matures_at\":\""
                 << JsonEscape(accounts[i].maturesAt) << "\",\"term_months\":"
                 << accounts[i].termMonths << ",\"balance_cents\":" << accounts[i].cents
                 << ",\"daily_transfer_limit_cents\":" << accounts[i].dailyTransferLimitCents
                 << ",\"annual_interest_bps\":" << accounts[i].annualInterestBps
                 << ",\"monthly_fee_cents\":" << accounts[i].monthlyFeeCents
                 << ",\"credit_limit_cents\":" << accounts[i].creditLimitCents
                 << ",\"cardholder_name\":\"" << JsonEscape(accounts[i].cardholderName)
                 << "\",\"masked_card_number\":\"" << JsonEscape(accounts[i].maskedCardNumber)
                 << "\",\"expiry_date\":\"" << JsonEscape(accounts[i].expiryDate)
                 << "\",\"card_status\":\"" << JsonEscape(accounts[i].cardStatus)
                 << "\",\"statement_balance_cents\":" << accounts[i].statementBalanceCents
                 << ",\"minimum_payment_cents\":" << accounts[i].minimumPaymentCents
                 << ",\"payment_due_date\":\"" << JsonEscape(accounts[i].paymentDueDate)
                 << "\"}";
        }
        json << "]}";
        return {200, json.str()};
    }

    if (request.method == "GET" && request.path == "/api/transactions") {
        const auto rows = db.transactions(user, 100);
        std::ostringstream json;
        json << "{\"transactions\":[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) json << ',';
            json << "{\"id\":" << rows[i].id << ",\"timestamp\":\""
                 << JsonEscape(rows[i].timestamp) << "\",\"kind\":\""
                 << JsonEscape(rows[i].kind) << "\",\"message\":\""
                 << JsonEscape(rows[i].message) << "\",\"sender_account_number\":\""
                 << JsonEscape(rows[i].fromAccountNumber) << "\",\"receiver_account_number\":\""
                 << JsonEscape(rows[i].toAccountNumber) << "\",\"sender_name\":\""
                 << JsonEscape(rows[i].fromName) << "\",\"receiver_name\":\""
                 << JsonEscape(rows[i].toName) << "\",\"amount_cents\":"
                 << rows[i].amountCents << '}';
        }
        json << "]}";
        return {200, json.str()};
    }

    if (request.method == "GET" && request.path == "/api/security/logs") {
        const auto rows = db.query("SELECT stamp,action FROM security_logs ORDER BY id DESC LIMIT 100");
        std::ostringstream json;
        json << "{\"events\":[";
        for (size_t i = 0; i < rows.size(); ++i) {
            if (i) json << ',';
            json << "{\"timestamp\":\"" << JsonEscape(rows[i][0]) << "\",\"action\":\""
                 << JsonEscape(rows[i][1]) << "\"}";
        }
        json << "]}";
        return {200, json.str()};
    }

    if (request.method == "POST" && request.path == "/api/transfers") {
        std::unordered_map<std::string, std::string> fields;
        int from = 0, to = 0;
        long long amount = 0;
        if (!ParseForm(request.body, fields) ||
            !ParsePositiveInt(fields["from_account"], from) ||
            !ParsePositiveInt(fields["to_account"], to) ||
            !ParseCents(fields["amount_cents"], amount))
            return {400, "{\"error\":\"invalid transfer fields\"}"};
        try {
            db.transfer(user, from, to, amount);
        } catch (const std::runtime_error& e) {
            const std::string error = e.what();
            if (error == "Invalid amount or destination" ||
                error == "Invalid account or insufficient funds") {
                db.query("INSERT INTO security_logs(action) VALUES(?)",
                         {"Authenticated local API transfer rejected"});
                return {400, "{\"error\":\"transfer rejected\"}"};
            }
            throw;
        }
        db.query("INSERT INTO security_logs(action) VALUES(?)",
                 {"Authenticated local API transfer completed"});
        return {200, "{\"transferred\":true}"};
    }

    if (request.method != "GET" && request.method != "POST")
        return {405, "{\"error\":\"method not allowed\"}"};
    return {404, "{\"error\":\"route not found\"}"};
}
