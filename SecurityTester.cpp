// Implements local API and database integrity checks.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include "SecurityTester.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <sstream>
#include <stdexcept>

namespace {
// Stores the status, headers, body, and error from one local HTTP response.
struct HttpResponse {
    int status = 0;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    std::string error;
};

// Converts text to lowercase for case-insensitive HTTP/header handling.
std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

// Sends a complete HTTP request, retrying until every byte is written.
bool SendRequest(SOCKET socket, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int count = send(socket, data.data() + sent,
                               static_cast<int>(data.size() - sent), 0);
        if (count <= 0) return false;
        sent += static_cast<size_t>(count);
    }
    return true;
}

// Sends one request to the application's loopback API and parses its reply.
HttpResponse Request(ApiServer& api, const std::string& method,
                     const std::string& path, const std::string& body = {}) {
    HttpResponse response;
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        response.error = "Winsock initialization failed.";
        return response;
    }
    const SOCKET socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socketHandle == INVALID_SOCKET) {
        response.error = "Could not create a local test socket.";
        WSACleanup();
        return response;
    }
    DWORD timeout = 2500;
    setsockopt(socketHandle, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(socketHandle, SOL_SOCKET, SO_SNDTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(api.Port());
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(socketHandle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
        response.error = "Could not connect to this application's loopback API.";
        closesocket(socketHandle);
        WSACleanup();
        return response;
    }

    std::ostringstream wire;
    wire << method << ' ' << path << " HTTP/1.1\r\n"
         << "Host: 127.0.0.1:" << api.Port() << "\r\n"
         << "Connection: close\r\n";
    if (!body.empty()) {
        wire << "Content-Type: application/x-www-form-urlencoded\r\n"
             << "Content-Length: " << body.size() << "\r\n";
    }
    wire << "\r\n" << body;
    if (!SendRequest(socketHandle, wire.str())) {
        response.error = "Could not send request to the loopback API.";
        closesocket(socketHandle);
        WSACleanup();
        return response;
    }

    std::string received;
    std::array<char, 2048> buffer{};
    while (received.size() < 65536) {
        const int count = recv(socketHandle, buffer.data(), static_cast<int>(buffer.size()), 0);
        if (count <= 0) break;
        received.append(buffer.data(), static_cast<size_t>(count));
    }
    closesocket(socketHandle);
    WSACleanup();

    const size_t headerEnd = received.find("\r\n\r\n");
    if (headerEnd == std::string::npos) {
        response.error = "Loopback API returned an incomplete HTTP response.";
        return response;
    }
    std::istringstream headers(received.substr(0, headerEnd));
    std::string statusLine;
    std::getline(headers, statusLine);
    if (!statusLine.empty() && statusLine.back() == '\r') statusLine.pop_back();
    std::istringstream statusParser(statusLine);
    std::string version;
    statusParser >> version >> response.status;
    if (version != "HTTP/1.1" || response.status == 0) {
        response.error = "Loopback API returned an invalid status line.";
        return response;
    }
    for (std::string headerLine; std::getline(headers, headerLine);) {
        if (!headerLine.empty() && headerLine.back() == '\r') headerLine.pop_back();
        const size_t colon = headerLine.find(':');
        if (colon == std::string::npos) continue;
        std::string name = Lower(headerLine.substr(0, colon));
        size_t valueStart = colon + 1;
        while (valueStart < headerLine.size() && headerLine[valueStart] == ' ') ++valueStart;
        response.headers[std::move(name)] = headerLine.substr(valueStart);
    }
    response.body = received.substr(headerEnd + 4);
    return response;
}

// Checks whether every character in a string is a hexadecimal digit.
bool IsHex(const std::string& value) {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
               (ch >= 'A' && ch <= 'F');
    });
}

// Keeps security-check details short enough to display and store safely.
std::string ShortDetails(std::string details) {
    if (details.size() > 200) details.resize(200);
    return details;
}
}

// Stores API and database dependencies for tests.
SecurityTester::SecurityTester(Database& database, ApiServer& apiServer)
    : db(database), api(apiServer) {}

// Runs loopback security and SQLite integrity checks.
std::vector<SecurityCheckResult> SecurityTester::Run() {
    std::vector<SecurityCheckResult> results;
    auto add = [&results](const std::string& name, const std::string& status,
                          const std::string& details, long long duration) {
        results.push_back({name, status, ShortDetails(details), duration});
    };

    // Exercise HTTP routes only when the owned local server is available.
    if (api.IsRunning()) {
        const auto started = std::chrono::steady_clock::now();
        const HttpResponse health = Request(api, "GET", "/health");
        const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        add("Local API health", health.status == 200 ? "PASS" : "FAIL",
            health.error.empty() ? "GET /health returned HTTP " + std::to_string(health.status) :
                                   health.error, elapsed);

        const auto headers = health.headers;
        const bool secureHeaders =
            headers.count("x-content-type-options") && headers.at("x-content-type-options") == "nosniff" &&
            headers.count("x-frame-options") && headers.at("x-frame-options") == "DENY" &&
            headers.count("content-security-policy") &&
            headers.at("content-security-policy").find("default-src 'none'") != std::string::npos;
        add("HTTP security headers", secureHeaders ? "PASS" : "FAIL",
            "Checks nosniff, frame denial, and restrictive Content-Security-Policy.", elapsed);

        const auto unauth = Request(api, "GET", "/api/customers");
        add("Authentication gate", unauth.status == 401 ? "PASS" : "FAIL",
            "Unauthenticated customer listing returned HTTP " + std::to_string(unauth.status) +
            (unauth.error.empty() ? "." : ": " + unauth.error), 0);

        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::string absentUsername = "__phonebank_local_security_test_" +
                                           std::to_string(nonce) + "__";
        const auto rejectedLogin = Request(api, "POST", "/api/login",
            "username=" + absentUsername + "&password=invalid");
        add("Authentication rejects invalid credentials",
            rejectedLogin.status == 401 ? "PASS" : "FAIL",
            "Invalid local test login returned HTTP " + std::to_string(rejectedLogin.status) + ".", 0);

        const auto injection = Request(api, "POST", "/api/login",
            "username=%27%20OR%201%3D1%20--&password=invalid");
        add("SQL injection resistance", injection.status == 401 ? "PASS" : "FAIL",
            "An SQL metacharacter username sent through the real login route returned HTTP " +
            std::to_string(injection.status) + ".", 0);

        const auto malformed = Request(api, "POST", "/api/login",
                                       "username=%GG&password=test");
        add("Login input validation", malformed.status == 400 ? "PASS" : "FAIL",
            "Malformed percent-encoding returned HTTP " + std::to_string(malformed.status) + ".", 0);
    } else {
        add("Local API health", "SKIP", "The owned local API server is not running.", 0);
        add("HTTP security headers", "SKIP", "The owned local API server is not running.", 0);
        add("Authentication gate", "SKIP", "The owned local API server is not running.", 0);
        add("Authentication rejects invalid credentials", "SKIP",
            "The owned local API server is not running.", 0);
        add("SQL injection resistance", "SKIP", "The owned local API server is not running.", 0);
        add("Login input validation", "SKIP", "The owned local API server is not running.", 0);
    }

    // Keep database checks together so their shared fixture cannot change mid-check.
    db.synchronize([&] {
    // Verify invalid transfer amounts and non-owner identities make no changes.
    try {
        const auto started = std::chrono::steady_clock::now();
        const auto users = db.query("SELECT id FROM users ORDER BY id LIMIT 1");
        if (users.empty()) {
            add("Transfer amount validation", "SKIP", "No registered customer is available.", 0);
        } else {
            const int user = std::stoi(users[0][0]);
            const auto accounts = db.accounts(user);
            if (accounts.size() < 2) {
                add("Transfer amount validation", "SKIP",
                    "The registered customer does not have two accounts to test.", 0);
            } else {
                const auto beforeCount = db.query("SELECT COUNT(*) FROM transactions");
                bool rejected = false;
                try {
                    db.transfer(user, accounts[0].id, accounts[1].id, 0);
                } catch (const std::exception&) {
                    rejected = true;
                }
                const auto afterCount = db.query("SELECT COUNT(*) FROM transactions");
                const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started).count();
                const bool unchanged = rejected && beforeCount[0][0] == afterCount[0][0];
                add("Transfer amount validation", unchanged ? "PASS" : "FAIL",
                    "A zero-cent transfer was rejected without adding a transaction.", elapsed);
            }
        }
    } catch (const std::exception& e) {
        add("Transfer amount validation", "FAIL", e.what(), 0);
    }

    // Verify that a customer cannot transfer funds from someone else's accounts.
    try {
        const auto started = std::chrono::steady_clock::now();
        const auto users = db.query("SELECT id FROM users ORDER BY id LIMIT 1");
        if (users.empty()) {
            add("Account authorization", "SKIP", "No registered customer is available.", 0);
        } else {
            const int owner = std::stoi(users[0][0]);
            const auto accounts = db.accounts(owner);
            if (accounts.size() < 2) {
                add("Account ownership authorization", "SKIP",
                    "The registered customer does not have two accounts to test.", 0);
            } else {
                const auto before = db.query(
                    "SELECT balance FROM accounts WHERE id IN (?,?) ORDER BY id",
                    {std::to_string(accounts[0].id), std::to_string(accounts[1].id)});
                const auto beforeCount = db.query("SELECT COUNT(*) FROM transactions");
                bool rejected = false;
                try {
                    db.transfer(-1, accounts[0].id, accounts[1].id, 1);
                } catch (const std::exception&) {
                    rejected = true;
                }
                const auto after = db.query(
                    "SELECT balance FROM accounts WHERE id IN (?,?) ORDER BY id",
                    {std::to_string(accounts[0].id), std::to_string(accounts[1].id)});
                const auto afterCount = db.query("SELECT COUNT(*) FROM transactions");
                const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started).count();
                const bool unchanged = rejected && before == after &&
                                       beforeCount[0][0] == afterCount[0][0];
                add("Account ownership authorization", unchanged ? "PASS" : "FAIL",
                    "A transfer with a non-owner identity was denied without changing balances or history.",
                    elapsed);
            }
        }
    } catch (const std::exception& e) {
        add("Account ownership authorization", "FAIL", e.what(), 0);
    }

    // Check that stored credentials are salted hashes, not plaintext passwords.
    try {
        const auto started = std::chrono::steady_clock::now();
        const auto rows = db.query("SELECT salt,password_hash FROM users");
        bool valid = true;
        for (const auto& row : rows) {
            valid = valid && row.size() == 2 && row[0].size() == 32 &&
                    row[1].size() == 64 && IsHex(row[0]) && IsHex(row[1]);
        }
        const auto columns = db.query("PRAGMA table_info(users)");
        for (const auto& column : columns) {
            if (column.size() > 1 && Lower(column[1]).find("password") != std::string::npos &&
                Lower(column[1]) != "password_hash") valid = false;
        }
        const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        add("Password protection", valid ? "PASS" : "FAIL",
            "Stored credentials use salt and a fixed-length hash; no plaintext password column exists.",
            elapsed);
    } catch (const std::exception& e) {
        add("Password protection", "FAIL", e.what(), 0);
    }

    // Run SQLite's built-in integrity and foreign-key validation checks.
    try {
        const auto started = std::chrono::steady_clock::now();
        const auto integrity = db.query("PRAGMA integrity_check");
        const auto foreignKeys = db.query("PRAGMA foreign_key_check");
        const bool ok = integrity.size() == 1 && integrity[0][0] == "ok" && foreignKeys.empty();
        const long long elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started).count();
        add("SQLite transaction integrity", ok ? "PASS" : "FAIL",
            "SQLite integrity_check and foreign_key_check executed against the local database.", elapsed);
    } catch (const std::exception& e) {
        add("SQLite transaction integrity", "FAIL", e.what(), 0);
    }

    // Persist a short audit record for each completed security check.
    for (const auto& result : results) {
        const std::string event = "Security test " + result.status + " | " +
                                  result.name + " | " + ShortDetails(result.details);
        db.query("INSERT INTO security_logs(action) VALUES(?)", {event});
    }
    });
    return results;
}
