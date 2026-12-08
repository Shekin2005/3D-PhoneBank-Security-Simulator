// Implements guided training, terminal actions, and security-tool views.
#include "HackerUI.h"
#include "UIComponents.h"
#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
// Scales the training panel layout to fit the available panel.
float ScaleFor(Rectangle panel) {
    return std::min(panel.width / 420.0f, panel.height / 680.0f);
}

// Converts a design-space vertical position into a panel row.
Rectangle Row(Rectangle panel, float y, float height = 42.0f) {
    const float s = ScaleFor(panel);
    return {panel.x + 23.0f * s, panel.y + y * s, panel.width - 46.0f * s, height * s};
}

// Formats an amount in cents for display in training screens.
std::string Cash(long long cents) {
    std::ostringstream stream;
    stream << '$' << cents / 100 << '.' << std::setw(2) << std::setfill('0') << cents % 100;
    return stream.str();
}

// Returns the current time as a readable UTC timestamp.
std::string Timestamp() {
    const std::time_t now = std::time(nullptr);
    const std::tm* utc = std::gmtime(&now);
    if (!utc) return "UTC unavailable";
    std::ostringstream stream;
    stream << std::put_time(utc, "%Y-%m-%d %H:%M:%S UTC");
    return stream.str();
}

// Validates the entered dollar amount and converts it to cents.
long long ParseAmount(const std::string& text) {
    if (text.empty()) throw std::runtime_error("Enter an amount in dollars, e.g. 50.00.");
    const size_t dot = text.find('.');
    if (dot != std::string::npos && text.find('.', dot + 1) != std::string::npos)
        throw std::runtime_error("Use one decimal point at most.");
    const std::string wholeText = dot == std::string::npos ? text : text.substr(0, dot);
    const std::string fraction = dot == std::string::npos ? "" : text.substr(dot + 1);
    if (wholeText.empty() || fraction.size() > 2 || (dot != std::string::npos && fraction.empty()))
        throw std::runtime_error("Enter a valid positive dollar amount.");
    for (char c : wholeText) if (c < '0' || c > '9') throw std::runtime_error("Amount must be numeric.");
    for (char c : fraction) if (c < '0' || c > '9') throw std::runtime_error("Amount must be numeric.");
    try {
        const long long whole = std::stoll(wholeText);
        const long long cents = fraction.empty() ? 0 : std::stoll(fraction) * (fraction.size() == 1 ? 10 : 1);
        if (whole > (std::numeric_limits<long long>::max() - cents) / 100)
            throw std::runtime_error("Amount is too large.");
        const long long result = whole * 100 + cents;
        if (result <= 0 || result > 1000000000) throw std::runtime_error("Amount must be between $0.01 and $10,000,000.00.");
        return result;
    } catch (const std::invalid_argument&) {
        throw std::runtime_error("Enter a valid positive dollar amount.");
    } catch (const std::out_of_range&) {
        throw std::runtime_error("Amount is too large.");
    }
}
}

// Initializes the hacker UI and pentest terminal.
#ifdef __EMSCRIPTEN__
HackerUI::HackerUI(Database& database) : db(database), terminal(database) {}
#else
HackerUI::HackerUI(Database& database, ApiServer& apiServer)
    : db(database), terminal(database, apiServer) {}
#endif

// Ends training authorization and resets the mode.
void HackerUI::ResetAuthorization() {
    authorized = false;
    mode = Mode::Choose;
    userFocused = amountFocused = commandFocused = false;
}

// Adds terminal output while bounding history length.
void HackerUI::AddOutput(const std::string& text) {
    output.push_back(text);
    outputTimes.push_back(GetTime());
    if (output.size() > 2000) {
        output.erase(output.begin());
        outputTimes.erase(outputTimes.begin());
        outputScroll = std::min(outputScroll, static_cast<int>(output.size()));
    }
}

// Dispatches the authorized training workspace.
void HackerUI::Draw(Rectangle panel) {
    for (const std::string& line : terminal.DrainOutput()) AddOutput(line);
    UIComponents::DrawPanel(panel, "LOCAL LAB  /  AUDIT TERMINAL", Color{46, 218, 121, 255});
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 52.0f * s,
                            "AUTHORIZED FICTIONAL ENVIRONMENT ONLY", 12,
                            Color{106, 228, 151, 255});
    if (!authorized) {
        DrawAuthorization(panel);
        return;
    }
    if (mode == Mode::Choose) {
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 140.0f * s,
                                "Select a training mode", 21);
        UIComponents::DrawLabel(panel.x + 30.0f * s, panel.y + 186.0f * s,
                                "Guided mode explains each local exercise.", 15,
                                Color{165, 187, 176, 255});
        UIComponents::DrawLabel(panel.x + 30.0f * s, panel.y + 215.0f * s,
                                "Manual mode accepts documented commands.", 15,
                                Color{165, 187, 176, 255});
        if (UIComponents::Button(Row(panel, 284.0f), "Guided training", true, Color{30, 133, 78, 255})) {
            mode = Mode::Guided;
            showPentestTools = false;
        }
        if (UIComponents::Button(Row(panel, 344.0f), "Manual command mode", true, Color{37, 91, 67, 255}))
            mode = Mode::Manual;
        if (UIComponents::Button(Row(panel, 404.0f), "End authorized session", true, Color{81, 64, 57, 255})) {
            authorized = false;
            mode = Mode::Choose;
        }
        return;
    }
    DrawWorkspace(panel);
}

// Draws the local-training authorization gate.
void HackerUI::DrawAuthorization(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 28.0f * s, panel.y + 153.0f * s,
                            "Offline cybersecurity simulator", 20);
    UIComponents::DrawLabel(panel.x + 28.0f * s, panel.y + 198.0f * s,
                            "All actions use fictional customers in this local", 14,
                            Color{170, 188, 180, 255});
    UIComponents::DrawLabel(panel.x + 28.0f * s, panel.y + 222.0f * s,
                            "SQLite training database. No network access.", 14,
                            Color{170, 188, 180, 255});
    if (UIComponents::Button(Row(panel, 300.0f), "Authorize local training", true,
                             Color{38, 146, 77, 255})) {
        authorized = true;
        mode = Mode::Choose;
        message = "Training session authorized.";
        messageSuccess = true;
        AddOutput("Local training session authorized at " + Timestamp());
    }
}

// Dispatches guided or manual workspace views.
void HackerUI::DrawWorkspace(Rectangle panel) {
    if (showEventDetails) {
        DrawEventDetails(panel);
        return;
    }
    if (mode == Mode::Guided) {
        DrawGuided(panel);
        return;
    }

    const float s = ScaleFor(panel);
    auto safely = [this](const auto& action) {
        try {
            action();
        } catch (const std::exception& e) {
            message = e.what();
            messageSuccess = false;
            AddOutput("ERROR: " + message);
        }
    };
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            "MANUAL COMMAND MODE", 16, Color{140, 255, 170, 255});
    if (mode == Mode::Manual &&
        UIComponents::Button({panel.x + panel.width - 188.0f * s, panel.y + 73.0f * s,
                              165.0f * s, 33.0f * s}, "Pentest tools", true,
                             Color{28, 99, 62, 255}))
        showPentestTools = true;
    if (mode == Mode::Manual && showPentestTools) {
        DrawPentestTools(panel);
        return;
    }

    if (terminal.IsBusy()) {
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 180.0f * s,
                                "A local security operation is running.", 19);
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 220.0f * s,
                                terminal.Status(), 13, Color{146, 220, 164, 255});
        if (mode == Mode::Manual &&
            UIComponents::Button(Row(panel, 280.0f), "Open pentest tools", true,
                                 Color{28, 99, 62, 255}))
            showPentestTools = true;
        return;
    }

    if (UIComponents::TextField(Row(panel, 126.0f), "REGISTERED USERNAME",
                                selectedUsername, userFocused)) {
        userFocused = true;
        amountFocused = commandFocused = false;
    }
    const Rectangle chequing{panel.x + 23.0f * s, panel.y + 190.0f * s,
                             (panel.width - 50.0f * s) / 2.0f, 38.0f * s};
    if (UIComponents::Button(chequing, "Chequing", accountType == "Chequing", Color{35, 101, 63, 255})) {
        accountType = "Chequing";
        selectedTrainingAccountId = 0;
    }
    if (UIComponents::Button({chequing.x + chequing.width + 4.0f * s, chequing.y, chequing.width, chequing.height},
                             "Savings", accountType == "Savings", Color{35, 101, 63, 255})) {
        accountType = "Savings";
        selectedTrainingAccountId = 0;
    }

    if (UIComponents::TextField(Row(panel, 255.0f), "COMMAND  (type help for commands)",
                                command, commandFocused)) {
        commandFocused = true;
        userFocused = amountFocused = false;
    }
    if (UIComponents::Button(Row(panel, 308.0f), "Run local command", true,
                             Color{31, 123, 74, 255}) ||
        (commandFocused && UIComponents::KeyboardEnabled() && IsKeyPressed(KEY_ENTER))) {
        safely([this] { ExecuteCommand(command); });
        command.clear();
    }

    const float buttonsY = 365.0f;
    if (UIComponents::Button({panel.x + 23.0f * s, panel.y + buttonsY * s,
                              (panel.width - 50.0f * s) / 2.0f, 38.0f * s},
                             "Transactions", true, Color{33, 91, 64, 255}))
        safely([this] { ShowTransactions(); });
    if (UIComponents::Button({panel.x + panel.width / 2.0f + 2.0f * s, panel.y + buttonsY * s,
                              (panel.width - 50.0f * s) / 2.0f, 38.0f * s},
                             "Security logs", true, Color{33, 91, 64, 255}))
        safely([this] { ShowSecurityLogs(); });
    if (UIComponents::Button(Row(panel, buttonsY + 48.0f, 38.0f), "Restore last simulation", true,
                             Color{92, 82, 43, 255}))
        safely([this] { RestoreLastSimulation(); });
    if (UIComponents::Button(Row(panel, buttonsY + 94.0f, 34.0f), "Change mode / exit", true,
                             Color{61, 69, 61, 255})) mode = Mode::Choose;

    const float outputY = panel.y + 511.0f * s;
    const float outputHeight =
        std::max(58.0f * s, panel.y + panel.height - outputY - 18.0f * s);
    DrawRectangleRounded({panel.x + 22.0f * s, outputY, panel.width - 44.0f * s,
                          outputHeight},
                         0.08f, 6, Color{5, 15, 11, 245});
    if (UIComponents::Wheel() > 0.0f) outputScroll = std::min(outputScroll + 1, static_cast<int>(output.size()));
    else if (UIComponents::Wheel() < 0.0f) outputScroll = std::max(0, outputScroll - 1);
    const size_t end = output.size() - std::min(static_cast<size_t>(outputScroll), output.size());
    const float fontScale = UIComponents::FontScale();
    const size_t visibleLines = static_cast<size_t>(
        std::max(1.0f, outputHeight / (19.0f * fontScale)));
    const size_t maxLines = std::min(end, visibleLines);
    for (size_t i = 0; i < maxLines; ++i) {
        const std::string& line = output[end - maxLines + i];
        const size_t maxChars = static_cast<size_t>(
            std::max(18.0f, (panel.width - 62.0f * s) / (7.0f * fontScale)));
        const size_t typedChars = static_cast<size_t>(std::max(
            1.0, std::min(static_cast<double>(line.size()), (GetTime() - outputTimes[end - maxLines + i]) * 42.0)));
        const std::string typed = line.substr(0, typedChars);
        const std::string shown = typed.size() > maxChars ? typed.substr(0, maxChars - 3) + "..." : typed;
        UIComponents::DrawLabel(panel.x + 31.0f * s,
                                outputY + 8.0f * s + i * 19.0f * fontScale,
                                shown, 11, Color{123, 225, 148, 255});
    }
    if (!message.empty()) {
        UIComponents::DrawNotice({panel.x + 22.0f * s, panel.y + panel.height - 44.0f * s,
                                  panel.width - 44.0f * s, 32.0f * s}, message, messageSuccess);
    }
}

// Dispatches the guided training sub-screen.
void HackerUI::DrawGuided(Rectangle panel) {
    try {
        switch (guidedScreen) {
        case GuidedScreen::Customers:
            DrawGuidedCustomers(panel);
            break;
        case GuidedScreen::Options:
            DrawGuidedOptions(panel);
            break;
        case GuidedScreen::Information:
            DrawGuidedInformation(panel);
            break;
        case GuidedScreen::MoneyModification:
            DrawMoneyModification(panel);
            break;
        }
    } catch (const std::exception& e) {
        message = e.what();
        messageSuccess = false;
        UIComponents::DrawNotice({panel.x + 22.0f, panel.y + panel.height - 42.0f,
                                  panel.width - 44.0f, 32.0f}, message, false);
    }
}

// Lists registered customers for guided selection.
void HackerUI::DrawGuidedCustomers(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            "GUIDED EXERCISES  /  REGISTERED CUSTOMERS", 16,
                            Color{140, 255, 170, 255});
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 108.0f * s,
                            "Select a customer from the live SQLite database.", 13,
                            Color{165, 187, 176, 255});

    const Rows customers = db.query("SELECT id,name,username FROM users ORDER BY id");
    const float listTop = panel.y + 130.0f * s;
    const float backTop = panel.y + panel.height - 98.0f * s;
    const Rectangle listBounds{panel.x + 20.0f * s, listTop,
                               panel.width - 40.0f * s,
                               std::max(1.0f, backTop - listTop - 10.0f * s)};
    const float rowStep = 86.0f * s;
    const float rowHeight = 80.0f * s;
    const int visibleRows = std::max(1, static_cast<int>(
        (listBounds.height + 5.0f * s) / rowStep));
    const int maxScroll = std::max(0, static_cast<int>(customers.size()) - visibleRows);
    customerListScroll = std::clamp(customerListScroll, 0, maxScroll);
    if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
        if (UIComponents::Wheel() > 0.0f)
            customerListScroll = std::max(0, customerListScroll - 2);
        else if (UIComponents::Wheel() < 0.0f)
            customerListScroll = std::min(maxScroll, customerListScroll + 2);
    }

    if (customers.empty()) {
        UIComponents::DrawLabel(listBounds.x + 12.0f * s, listBounds.y + 14.0f * s,
                                "No registered customers found.", 15,
                                Color{205, 169, 139, 255});
    } else {
        BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                         static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
        const int end = std::min(static_cast<int>(customers.size()),
                                 customerListScroll + visibleRows);
        for (int index = customerListScroll; index < end; ++index) {
            const auto& customer = customers[static_cast<size_t>(index)];
            const auto customerAccounts = db.accounts(std::stoi(customer[0]));
            const Rectangle row{listBounds.x,
                                listBounds.y + (index - customerListScroll) * rowStep,
                                listBounds.width, rowHeight};
            const bool isSelected = std::stoi(customer[0]) == selectedCustomerId;
            if (UIComponents::Button(row, "", true,
                    isSelected ? Color{32, 132, 95, 255} : Color{31, 44, 49, 255})) {
                selectedCustomerId = std::stoi(customer[0]);
                selectedUsername = customer[2];
                selectedTrainingAccountId = 0;
                guidedScreen = GuidedScreen::Options;
                guidedInfoScroll = 0;
                break;
            }
            UIComponents::DrawLabel(row.x + 12.0f * s, row.y + 6.0f * s,
                                    customer[1], 15, RAYWHITE);
            UIComponents::DrawLabel(row.x + 12.0f * s, row.y + 29.0f * s,
                                    "@" + customer[2], 12, Color{155, 197, 177, 255});
            UIComponents::DrawLabel(row.x + row.width - 108.0f * s, row.y + 29.0f * s,
                                    "ID " + customer[0], 12, Color{174, 191, 197, 255});
            const auto chequing = std::find_if(customerAccounts.begin(), customerAccounts.end(),
                [](const Account& account) { return account.category == "chequing"; });
            const auto savings = std::find_if(customerAccounts.begin(), customerAccounts.end(),
                [](const Account& account) { return account.category == "savings"; });
            const auto Summary = [](const Account& account) {
                return account.type + " #" + account.number + " " + Cash(account.cents);
            };
            const std::string accountLine1 = chequing == customerAccounts.end() ?
                "Chequing unavailable" : Summary(*chequing);
            std::string accountLine2 = savings == customerAccounts.end() ?
                "Savings unavailable" : Summary(*savings);
            const size_t displayedAccounts =
                (chequing == customerAccounts.end() ? 0U : 1U) +
                (savings == customerAccounts.end() ? 0U : 1U);
            if (customerAccounts.size() > displayedAccounts)
                accountLine2 += "  |  +" +
                    std::to_string(customerAccounts.size() - displayedAccounts) + " more";
            UIComponents::DrawLabel(row.x + 12.0f * s, row.y + 49.0f * s,
                                    accountLine1, 10,
                                    Color{190, 213, 203, 255});
            UIComponents::DrawLabel(row.x + 12.0f * s, row.y + 65.0f * s,
                                    accountLine2, 10, Color{190, 213, 203, 255});
        }
        EndScissorMode();
    }

    if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                             "Back to training modes", true, Color{59, 70, 75, 255})) {
        mode = Mode::Choose;
        amountFocused = false;
    }
}

// Lists guided operations for one customer.
void HackerUI::DrawGuidedOptions(Rectangle panel) {
    const float s = ScaleFor(panel);
    const Rows customer = selectedCustomerId > 0 ?
        db.query("SELECT id,name FROM users WHERE id=?", {std::to_string(selectedCustomerId)}) :
        db.query("SELECT id,name FROM users WHERE username=?", {selectedUsername});
    if (customer.empty()) {
        message = "Select a registered customer first.";
        messageSuccess = false;
        guidedScreen = GuidedScreen::Customers;
        return;
    }

    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            "GUIDED EXERCISES  /  CUSTOMER OPTIONS", 16,
                            Color{140, 255, 170, 255});
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 108.0f * s,
                            customer[0][1] + "  @" + selectedUsername +
                                "  |  Customer ID " + customer[0][0],
                            13, Color{165, 210, 185, 255});

    struct Option {
        const char* label;
        Color color;
    };
    const Option options[] = {
        {"Account Numbers and Balances", Color{33, 111, 73, 255}},
        {"Credential Security", Color{39, 93, 91, 255}},
        {"Add Fictional Money", Color{30, 133, 78, 255}},
        {"Remove Fictional Money", Color{147, 73, 58, 255}},
        {"Transaction History", Color{38, 89, 84, 255}},
        {"Security Logs", Color{38, 89, 84, 255}},
        {"Restore Last Modification", Color{113, 91, 43, 255}},
        {"Back to Registered Customers", Color{59, 70, 75, 255}}
    };
    const float firstY = 132.0f;
    const float rowStep = 51.0f;
    for (size_t i = 0; i < sizeof(options) / sizeof(options[0]); ++i) {
        if (!UIComponents::Button(Row(panel, firstY + i * rowStep, 43.0f),
                                  options[i].label, true, options[i].color))
            continue;
        switch (i) {
        case 0:
            guidedInfo = GuidedInfo::AccountBalances;
            guidedInfoScroll = 0;
            guidedScreen = GuidedScreen::Information;
            break;
        case 1:
            guidedInfo = GuidedInfo::CredentialSecurity;
            guidedInfoScroll = 0;
            guidedScreen = GuidedScreen::Information;
            break;
        case 2:
        case 3:
            moneyIncrease = i == 2;
            amount.clear();
            amountFocused = false;
            trainingAccountScroll = 0;
            guidedScreen = GuidedScreen::MoneyModification;
            break;
        case 4:
            guidedInfo = GuidedInfo::Transactions;
            guidedInfoScroll = 0;
            guidedScreen = GuidedScreen::Information;
            break;
        case 5:
            guidedInfo = GuidedInfo::SecurityLogs;
            guidedInfoScroll = 0;
            guidedScreen = GuidedScreen::Information;
            break;
        case 6:
            RestoreLastSimulation(true);
            break;
        case 7:
            guidedScreen = GuidedScreen::Customers;
            break;
        }
        break;
    }
}

// Displays account, credential, or audit information.
void HackerUI::DrawGuidedInformation(Rectangle panel) {
    const float s = ScaleFor(panel);
    const Rows customer = selectedCustomerId > 0 ?
        db.query("SELECT id,name FROM users WHERE id=?", {std::to_string(selectedCustomerId)}) :
        db.query("SELECT id,name FROM users WHERE username=?", {selectedUsername});
    if (customer.empty()) {
        message = "The selected customer is no longer registered.";
        messageSuccess = false;
        guidedScreen = GuidedScreen::Customers;
        return;
    }

    std::string title;
    std::vector<std::string> lines;
    switch (guidedInfo) {
    case GuidedInfo::AccountBalances: {
        title = "ACCOUNT NUMBERS AND BALANCES";
        const auto accounts = db.accounts(std::stoi(customer[0][0]));
        for (const Account& account : accounts) {
            std::string line = account.type + "  #" + account.number +
                "  |  " + account.nickname + "  |  " + Cash(account.cents) +
                "  |  " + account.status;
            if (account.category == "credit") {
                line += "  |  Available " + Cash(account.creditLimitCents - account.cents);
                line += "  |  Due " + Cash(account.statementBalanceCents);
            }
            lines.push_back(std::move(line));
        }
        if (lines.empty()) lines.push_back("No accounts are registered for this customer.");
        break;
    }
    case GuidedInfo::CredentialSecurity:
        title = "CREDENTIAL SECURITY";
        lines.push_back("Customer ID: " + customer[0][0]);
        lines.push_back("Full name: " + customer[0][1]);
        lines.push_back("Username: @" + selectedUsername);
        lines.push_back("Password protection: PBKDF2-HMAC-SHA256 with a unique salt.");
        lines.push_back("Plaintext passwords are not stored or displayed.");
        break;
    case GuidedInfo::Transactions: {
        title = "TRANSACTION HISTORY";
        const auto rows = db.transactions(std::stoi(customer[0][0]), 500);
        for (const TransactionActivity& row : rows) {
            lines.push_back(row.timestamp + "  |  " +
                (row.fromAccountNumber.empty() ? "N/A" : "#" + row.fromAccountNumber) +
                " -> " +
                (row.toAccountNumber.empty() ? "N/A" : "#" + row.toAccountNumber) +
                "  " + row.kind + "  " + Cash(row.amountCents) +
                (row.message.empty() ? "" : "  " + row.message));
        }
        if (lines.empty()) lines.push_back("No transactions recorded for this customer.");
        break;
    }
    case GuidedInfo::SecurityLogs: {
        title = "SECURITY LOGS";
        const auto rows = db.query(
            "SELECT stamp,action FROM security_logs "
            "WHERE user_id=? OR instr(action, ?) > 0 ORDER BY id DESC",
            {customer[0][0], selectedUsername});
        for (const auto& row : rows) lines.push_back(row[0] + "  |  " + row[1]);
        if (lines.empty()) lines.push_back("No security logs are recorded for this customer.");
        break;
    }
    }

    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            title, 16, Color{140, 255, 170, 255});
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 108.0f * s,
                            customer[0][1] + "  @" + selectedUsername +
                                "  |  Customer ID " + customer[0][0],
                            13, Color{165, 210, 185, 255});
    const float backY = panel.y + panel.height - 98.0f * s;
    const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 132.0f * s,
                               panel.width - 40.0f * s,
                               std::max(1.0f, backY - panel.y - 143.0f * s)};
    const float rowStep = 36.0f * s;
    const int visibleRows = std::max(1, static_cast<int>(listBounds.height / rowStep));
    const int maxScroll = std::max(0, static_cast<int>(lines.size()) - visibleRows);
    guidedInfoScroll = std::clamp(guidedInfoScroll, 0, maxScroll);
    if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
        if (UIComponents::Wheel() > 0.0f)
            guidedInfoScroll = std::max(0, guidedInfoScroll - 2);
        else if (UIComponents::Wheel() < 0.0f)
            guidedInfoScroll = std::min(maxScroll, guidedInfoScroll + 2);
    }

    BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                     static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
    const int end = std::min(static_cast<int>(lines.size()), guidedInfoScroll + visibleRows);
    for (int i = guidedInfoScroll; i < end; ++i) {
        const float y = listBounds.y + (i - guidedInfoScroll) * rowStep;
        DrawRectangleRounded({listBounds.x, y, listBounds.width, 32.0f * s},
                             0.08f, 5, Color{20, 33, 37, 255});
        UIComponents::DrawLabel(listBounds.x + 10.0f * s, y + 7.0f * s,
                                lines[static_cast<size_t>(i)], 12,
                                Color{190, 213, 203, 255});
    }
    EndScissorMode();

    if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                             "Back to customer options", true, Color{59, 70, 75, 255}))
        guidedScreen = GuidedScreen::Options;
}

// Draws guided add/remove balance controls.
void HackerUI::DrawMoneyModification(Rectangle panel) {
    const float s = ScaleFor(panel);
    const std::string operation = moneyIncrease ? "ADD FICTIONAL MONEY" : "REMOVE FICTIONAL MONEY";
    const Rows customer = selectedCustomerId > 0 ?
        db.query("SELECT id,name FROM users WHERE id=?", {std::to_string(selectedCustomerId)}) :
        db.query("SELECT id,name FROM users WHERE username=?", {selectedUsername});
    if (customer.empty()) {
        message = "The selected customer is no longer registered.";
        messageSuccess = false;
        guidedScreen = GuidedScreen::Customers;
        return;
    }

    std::vector<Account> eligibleAccounts = db.accounts(std::stoi(customer[0][0]));
    eligibleAccounts.erase(std::remove_if(eligibleAccounts.begin(), eligibleAccounts.end(),
        [](const Account& account) {
            return (account.category != "chequing" && account.category != "savings") ||
                   account.status != "Active";
        }), eligibleAccounts.end());
    const auto selectedAccountIt = std::find_if(
        eligibleAccounts.begin(), eligibleAccounts.end(), [this](const Account& account) {
            return account.id == selectedTrainingAccountId;
        });
    if (selectedAccountIt == eligibleAccounts.end()) {
        selectedTrainingAccountId = eligibleAccounts.empty() ? 0 : eligibleAccounts.front().id;
    }

    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            operation, 17,
                            moneyIncrease ? Color{140, 255, 170, 255} :
                                            Color{255, 166, 142, 255});
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 108.0f * s,
                            customer[0][1] + "  @" + selectedUsername +
                                "  |  Customer ID " + customer[0][0],
                            13, Color{165, 210, 185, 255});

    const float listTop = panel.y + 132.0f * s;
    const Rectangle listBounds{panel.x + 23.0f * s, listTop,
                               panel.width - 46.0f * s, 92.0f * s};
    const float rowStep = 41.0f * s;
    const int visibleRows = std::max(1, static_cast<int>(listBounds.height / rowStep));
    const int maxScroll = std::max(0, static_cast<int>(eligibleAccounts.size()) - visibleRows);
    trainingAccountScroll = std::clamp(trainingAccountScroll, 0, maxScroll);
    if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
        if (UIComponents::Wheel() > 0.0f)
            trainingAccountScroll = std::max(0, trainingAccountScroll - 1);
        else if (UIComponents::Wheel() < 0.0f)
            trainingAccountScroll = std::min(maxScroll, trainingAccountScroll + 1);
    }
    if (eligibleAccounts.empty()) {
        UIComponents::DrawLabel(listBounds.x + 8.0f * s, listBounds.y + 10.0f * s,
                                "No active chequing or savings accounts are available.",
                                12, Color{255, 166, 142, 255});
    } else {
        BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                         static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
        const int end = std::min(static_cast<int>(eligibleAccounts.size()),
                                 trainingAccountScroll + visibleRows);
        for (int index = trainingAccountScroll; index < end; ++index) {
            const Account& account = eligibleAccounts[static_cast<size_t>(index)];
            const Rectangle row{listBounds.x, listBounds.y +
                (index - trainingAccountScroll) * rowStep,
                listBounds.width, 37.0f * s};
            const bool selected = account.id == selectedTrainingAccountId;
            if (UIComponents::Button(row, "", true,
                    selected ? Color{32, 132, 95, 255} : Color{31, 44, 49, 255})) {
                selectedTrainingAccountId = account.id;
                amountFocused = false;
            }
            UIComponents::DrawLabel(row.x + 9.0f * s, row.y + 8.0f * s,
                                    account.type + "  #" + account.number +
                                        "  |  " + Cash(account.cents),
                                    11, Color{190, 213, 203, 255});
        }
        EndScissorMode();
    }

    const auto selectedAccount = std::find_if(
        eligibleAccounts.begin(), eligibleAccounts.end(), [this](const Account& account) {
            return account.id == selectedTrainingAccountId;
        });
    if (selectedAccount != eligibleAccounts.end()) {
        DrawRectangleRounded({panel.x + 23.0f * s, panel.y + 231.0f * s,
                              panel.width - 46.0f * s, 42.0f * s},
                             0.1f, 5, Color{27, 38, 41, 255});
        UIComponents::DrawLabel(panel.x + 35.0f * s, panel.y + 242.0f * s,
                                "Selected: " + selectedAccount->type + " #" +
                                    selectedAccount->number + "  Current " +
                                    Cash(selectedAccount->cents),
                                12, Color{190, 213, 203, 255});
    }

    if (UIComponents::TextField(Row(panel, 282.0f), "AMOUNT IN DOLLARS",
                                amount, amountFocused)) {
        amountFocused = true;
        userFocused = commandFocused = false;
    }

    bool amountValid = false;
    long long enteredCents = 0;
    long long previewBalance = 0;
    std::string validation;
    if (selectedAccount == eligibleAccounts.end()) {
        validation = "Select an available account.";
    } else {
        const long long currentBalance = selectedAccount->cents;
        try {
            enteredCents = ParseAmount(amount);
            if (moneyIncrease &&
                currentBalance > std::numeric_limits<long long>::max() - enteredCents)
                throw std::runtime_error("Balance limit reached.");
            if (!moneyIncrease && enteredCents > currentBalance)
                throw std::runtime_error("Amount exceeds the current balance.");
            previewBalance = moneyIncrease ? currentBalance + enteredCents :
                                             currentBalance - enteredCents;
            amountValid = true;
        } catch (const std::exception& e) {
            validation = e.what();
        }
        UIComponents::DrawLabel(panel.x + 25.0f * s, panel.y + 340.0f * s,
                                "Before: " + Cash(currentBalance), 14,
                                Color{184, 205, 199, 255});
        UIComponents::DrawLabel(panel.x + 25.0f * s, panel.y + 368.0f * s,
                                "After:  " + (amountValid ? Cash(previewBalance) : "--"),
                                14, amountValid ?
                                    (moneyIncrease ? Color{140, 255, 170, 255} :
                                                     Color{255, 166, 142, 255}) :
                                    Color{133, 151, 155, 255});
    }
    if (!validation.empty())
        UIComponents::DrawLabel(panel.x + 25.0f * s, panel.y + 398.0f * s,
                                validation, 12, Color{255, 166, 142, 255});

    const Rectangle confirm{panel.x + 23.0f * s, panel.y + 442.0f * s,
                            (panel.width - 50.0f * s) / 2.0f, 44.0f * s};
    const Rectangle cancel{confirm.x + confirm.width + 4.0f * s, confirm.y,
                           confirm.width, confirm.height};
    if (UIComponents::Button(confirm,
                             moneyIncrease ? "Confirm Add Money" : "Confirm Remove Money",
                             amountValid,
                             moneyIncrease ? Color{30, 133, 78, 255} :
                                             Color{147, 73, 58, 255}))
        SimulateBalanceChange(moneyIncrease);
    if (UIComponents::Button(cancel, "Cancel", true, Color{59, 70, 75, 255})) {
        guidedScreen = GuidedScreen::Options;
        amountFocused = false;
    }
}

// Draws fixed-target security tools and report controls.
void HackerUI::DrawPentestTools(Rectangle panel) {
    const float s = ScaleFor(panel);
    const bool enabled = !terminal.IsBusy();
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            "GUIDED LOCAL SECURITY TESTS", 16, Color{140, 255, 170, 255});
    const float half = (panel.width - 50.0f * s) / 2.0f;
    const float left = panel.x + 23.0f * s;
    const float right = left + half + 4.0f * s;
#ifdef __EMSCRIPTEN__
    if (UIComponents::Button(Row(panel, 122.0f), "Check database integrity", enabled, Color{31, 123, 74, 255}))
        terminal.RunChecks();
#else
    if (UIComponents::Button(Row(panel, 122.0f), "Run API and database checks", enabled,
                             Color{31, 123, 74, 255}))
        terminal.RunChecks();
    if (UIComponents::Button({left, panel.y + 174.0f * s, half, 39.0f * s},
                             "Nmap: local port", enabled, Color{34, 102, 67, 255}))
        terminal.RunTool(SecurityTool::Nmap);
    if (UIComponents::Button({right, panel.y + 174.0f * s, half, 39.0f * s},
                             "curl: local API", enabled, Color{34, 102, 67, 255}))
        terminal.RunTool(SecurityTool::Curl);
    if (UIComponents::Button(Row(panel, 223.0f), "Nikto: local HTTP checks", enabled,
                             Color{34, 102, 67, 255}))
        terminal.RunTool(SecurityTool::Nikto);

#endif
    if (UIComponents::Button({left, panel.y + 274.0f * s, half, 38.0f * s},
                             "Generate report", enabled, Color{91, 91, 42, 255}))
        terminal.GenerateReport();
    if (UIComponents::Button({right, panel.y + 274.0f * s, half, 38.0f * s},
                             "Back to exercises", true, Color{55, 72, 61, 255}))
        showPentestTools = false;

#ifdef __EMSCRIPTEN__
    UIComponents::DrawLabel(left, panel.y + 325.0f * s, "Database in this browser", 11, Color{138, 187, 150, 255});
#else
    UIComponents::DrawLabel(left, panel.y + 325.0f * s,
                            "API: " + terminal.ApiStatus(), 11, Color{138, 187, 150, 255});
    UIComponents::DrawLabel(left, panel.y + 346.0f * s,
                            "Fixed target 127.0.0.1 only; no shell or custom targets.", 11,
                            Color{138, 187, 150, 255});

#endif
    const float outputY = panel.y + 375.0f * s;
    const float outputHeight = std::max(80.0f * s, panel.y + panel.height - outputY - 40.0f * s);
    DrawRectangleRounded({left, outputY, panel.width - 46.0f * s, outputHeight},
                         0.06f, 5, Color{5, 15, 11, 245});
    if (UIComponents::Wheel() > 0.0f)
        outputScroll = std::min(outputScroll + 2, static_cast<int>(output.size()));
    else if (UIComponents::Wheel() < 0.0f)
        outputScroll = std::max(0, outputScroll - 2);
    const size_t end = output.size() -
        std::min(static_cast<size_t>(outputScroll), output.size());
    const float fontScale = UIComponents::FontScale();
    const size_t visible = std::min<size_t>(
        end, static_cast<size_t>(outputHeight / (17.0f * fontScale)));
    const size_t start = end - visible;
    const size_t maxChars = static_cast<size_t>(
        std::max(18.0f, (panel.width - 66.0f * s) / (7.0f * fontScale)));
    for (size_t i = 0; i < visible; ++i) {
        const std::string& line = output[start + i];
        const std::string shown = line.size() > maxChars ?
            line.substr(0, maxChars - 3) + "..." : line;
        UIComponents::DrawLabel(left + 8.0f * s,
                                outputY + 6.0f * s + i * 17.0f * fontScale,
                                shown, 10, Color{123, 225, 148, 255});
    }
    UIComponents::DrawLabel(left, panel.y + panel.height - 18.0f * s,
                            terminal.Status(), 10, Color{159, 189, 165, 255});
}

// Displays evidence for a training event.
void HackerUI::DrawEventDetails(Rectangle panel) {
    const float s = ScaleFor(panel);
    DrawRectangleRec({panel.x + 2.0f, panel.y + 52.0f * s, panel.width - 4.0f,
                      panel.height - 54.0f * s}, Color{6, 12, 10, 248});
    UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 82.0f * s,
                            "TRAINING MODIFICATION EVIDENCE", 17, Color{141, 255, 164, 255});
    const std::string fields[] = {
        "Modification: " + lastEventAttack,
        "Customer ID: " + lastEventCustomerId,
        "Customer: " + lastEventCustomer,
        "Username: @" + lastEventUsername,
        "Account number: #" + lastEventAccountNumber,
        "Account type: " + lastEventAccountType,
        "Original balance: " + lastEventPrevious,
        "Amount: " + lastEventAmount,
        "Updated balance: " + lastEventModified,
        "Date and time: " + lastEventTimestamp,
        "Result: " + lastEventResult
    };
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        UIComponents::DrawLabel(panel.x + 27.0f * s, panel.y + (126.0f + i * 26.0f) * s,
                                fields[i], 14,
                                i == 10 && !messageSuccess ? Color{255, 144, 126, 255} :
                                Color{184, 219, 188, 255});
    }
    UIComponents::DrawLabel(panel.x + 27.0f * s, panel.y + 420.0f * s,
                            "Security event evidence:", 14, Color{126, 233, 153, 255});
    const size_t charsPerLine = static_cast<size_t>(
        std::max(20.0f, (panel.width - 56.0f * s) / (7.0f * UIComponents::FontScale())));
    for (size_t offset = 0, line = 0; offset < lastSecurityEvidence.size() && line < 4;
         offset += charsPerLine, ++line) {
        UIComponents::DrawLabel(panel.x + 27.0f * s, panel.y + (446.0f + line * 17.0f) * s,
                                lastSecurityEvidence.substr(offset, charsPerLine), 12,
                                Color{135, 193, 145, 255});
    }
    const std::string closeLabel = mode == Mode::Guided ?
        "Back to customer options" : "Close event details";
    if (UIComponents::Button(Row(panel, 580.0f), closeLabel, true,
                             Color{42, 105, 68, 255})) {
        showEventDetails = false;
        if (mode == Mode::Guided) guidedScreen = GuidedScreen::Options;
    }
}

// Parses the current amount field into cents.
long long HackerUI::ReadAmount() const {
    return ParseAmount(amount);
}

// Lists registered fictional customers.
void HackerUI::DiscoverCustomers() {
    const auto rows = db.query("SELECT id,username,name FROM users ORDER BY id");
    if (rows.empty()) {
        AddOutput("No registered fictional customers. Create one in the Bank App.");
        message = "No customers are registered.";
        messageSuccess = false;
        return;
    }
    AddOutput("Registered customers (" + std::to_string(rows.size()) + "):");
    for (const auto& row : rows)
        AddOutput("ID " + row[0] + " | " + row[2] + " | @" + row[1]);
    message = "Customer discovery completed from the local database.";
    messageSuccess = true;
}

// Displays a selected customer's account details.
void HackerUI::InspectCustomer() {
    if (selectedUsername.empty()) throw std::runtime_error("Enter a registered username first.");
    const auto customer = db.query("SELECT id,name FROM users WHERE username=?",
                                   {selectedUsername});
    if (customer.empty()) throw std::runtime_error("Customer not found in this training database.");
    selectedCustomerId = std::stoi(customer[0][0]);
    const auto accounts = db.accounts(selectedCustomerId);
    AddOutput("Customer ID " + customer[0][0] + ": " + customer[0][1] +
              " (@" + selectedUsername + ")");
    AddOutput("Password protection: PBKDF2-SHA256; no plaintext stored.");
    for (const Account& account : accounts)
        AddOutput(account.type + " #" + account.number + " " + Cash(account.cents) +
                  " [" + account.status + "]");
    message = "Customer records inspected; credentials remain hashed.";
    messageSuccess = true;
}

// Displays recent transaction records.
void HackerUI::ShowTransactions() {
    const auto rows = selectedCustomerId > 0 ?
        db.transactions(selectedCustomerId, 8) :
        std::vector<TransactionActivity>{};
    if (selectedCustomerId == 0) {
        const auto allRows = db.query(
            "SELECT t.stamp,COALESCE(sa.account_number,''),COALESCE(ra.account_number,''),"
            "t.kind,t.amount,t.message FROM transactions t "
            "LEFT JOIN accounts sa ON sa.id=t.sender LEFT JOIN accounts ra ON ra.id=t.receiver "
            "ORDER BY t.id DESC LIMIT 8");
        if (allRows.empty()) AddOutput("No transaction records.");
        for (const auto& row : allRows)
            AddOutput(row[0] + " #" + row[1] + " -> #" + row[2] + " " +
                      row[3] + " " + Cash(std::stoll(row[4])) +
                      (row[5].empty() ? "" : " | " + row[5]));
    } else {
        if (rows.empty()) AddOutput("No transaction records for the selected customer.");
        for (const TransactionActivity& row : rows)
            AddOutput(row.timestamp + " #" + row.fromAccountNumber + " -> #" +
                      row.toAccountNumber + " " + row.kind + " " + Cash(row.amountCents) +
                      (row.message.empty() ? "" : " | " + row.message));
    }
    message = "Recent transaction records loaded.";
    messageSuccess = true;
}

// Displays recent security-log records.
void HackerUI::ShowSecurityLogs() {
    const auto rows = db.query("SELECT stamp,action FROM security_logs ORDER BY id DESC LIMIT 8");
    if (rows.empty()) AddOutput("No security events logged.");
    for (const auto& row : rows) AddOutput(row[0] + " " + row[1]);
    message = "Security event records loaded.";
    messageSuccess = true;
}

// Persists and timestamps a training event.
void HackerUI::RecordEvent(const std::string& event) {
    db.query("INSERT INTO security_logs(action) VALUES(?)", {event});
    const auto record = db.query("SELECT id,stamp FROM security_logs ORDER BY id DESC LIMIT 1");
    const std::string stamp = record.empty() ? Timestamp() : record[0][1] + " UTC";
    lastSecurityEvidence = record.empty() ? event : "#" + record[0][0] + " " + stamp + " | " + event;
    AddOutput(stamp + " | " + event);
}

// Applies or rejects an add/remove balance change.
void HackerUI::SimulateBalanceChange(bool increase) {
    // Prepare details so the event screen can explain either outcome.
    const std::string attack = increase ? "Add fictional money" : "Remove fictional money";
    std::string customer = selectedUsername.empty() ? "(not selected)" : selectedUsername;
    std::string account = accountType;
    std::string accountNumber = "N/A";
    std::string previous = "N/A";
    std::string modified = "N/A";
    std::string amountValue = amount;
    std::string customerName = customer;
    std::string customerId = selectedCustomerId > 0 ?
        std::to_string(selectedCustomerId) : "N/A";
    std::string timestamp = Timestamp();
    bool succeeded = false;
    std::string result = "FAILURE";
    TrainingChange change;

    // Confirm authorization and choose an eligible account before changing its balance.
    try {
        if (!authorized) throw std::runtime_error("Authorize the local training session first.");
        if (selectedUsername.empty()) throw std::runtime_error("Select a registered fictional customer.");
        const auto customerRows = db.query(
            "SELECT id,name FROM users WHERE username=?", {selectedUsername});
        if (customerRows.empty())
            throw std::runtime_error("Customer not found in this training database.");
        selectedCustomerId = std::stoi(customerRows[0][0]);
        customerId = customerRows[0][0];
        customerName = customerRows[0][1];
        bool selectedAccountIsEligible = false;
        const auto customerAccounts = db.accounts(selectedCustomerId);
        for (const Account& currentSelection : customerAccounts) {
            if (currentSelection.id == selectedTrainingAccountId &&
                currentSelection.status == "Active" &&
                (currentSelection.category == "chequing" ||
                 currentSelection.category == "savings")) {
                selectedAccountIsEligible = true;
                break;
            }
        }
        if (!selectedAccountIsEligible) {
            selectedTrainingAccountId = 0;
            const std::string category = accountType == "Savings" ? "savings" : "chequing";
            for (const Account& candidate : customerAccounts) {
                if (candidate.category == category && candidate.status == "Active") {
                    selectedTrainingAccountId = candidate.id;
                    break;
                }
            }
        }
        const long long cents = ReadAmount();
        amountValue = Cash(cents);
        change = db.applyTrainingBalanceChange(selectedCustomerId,
                                               selectedTrainingAccountId,
                                               cents, increase);
        account = change.accountType;
        accountNumber = change.accountNumber;
        customerName = change.customerName;
        customer = change.username;
        customerId = std::to_string(change.userId);
        previous = Cash(change.oldBalanceCents);
        modified = Cash(change.newBalanceCents);
        timestamp = change.timestamp;
        succeeded = true;
        result = "SUCCESS";
        message = attack + " completed.";
        messageSuccess = true;
        lastSecurityEvidence = "Training change #" + std::to_string(change.id) +
            " recorded at " + change.timestamp;
        AddOutput(lastSecurityEvidence + " | " + account + " #" + accountNumber +
                  " " + previous + " -> " + modified);
    } catch (const std::exception& e) {
        result = "FAILURE: " + std::string(e.what());
        message = attack + " was not applied: " + e.what();
        messageSuccess = false;
    }

    // Record a failed attempt and retain the result for the event-details screen.
    const std::string event =
        "TRAINING MODIFICATION | type=" + attack + " | customer=" + customerName +
        " | customer_id=" + customerId + " | username=" + customer +
        " | account_number=" + accountNumber +
        " | account_type=" + account + " | original=" + previous +
        " | amount=" + amountValue + " | updated=" + modified +
        " | result=" + result + " | time=" + timestamp;
    if (!succeeded) RecordEvent(event);
    lastEventAttack = attack;
    lastEventCustomer = customerName;
    lastEventCustomerId = customerId;
    lastEventUsername = customer;
    lastEventAccountNumber = accountNumber;
    lastEventAccountType = account;
    lastEventPrevious = previous;
    lastEventAmount = amountValue;
    lastEventModified = modified;
    lastEventResult = result;
    lastEventTimestamp = timestamp;
    showEventDetails = true;
}

// Restores the latest training change and records evidence.
void HackerUI::RestoreLastSimulation(bool selectedCustomerOnly) {
    std::string customerName = selectedUsername;
    std::string username = selectedUsername;
    std::string customerId = selectedCustomerId > 0 ?
        std::to_string(selectedCustomerId) : "N/A";
    std::string accountType = "N/A";
    std::string accountNumber = "N/A";
    std::string previous = "N/A";
    std::string amountValue = "N/A";
    std::string updated = "N/A";
    std::string result = "FAILURE";
    std::string timestamp = Timestamp();
    bool succeeded = false;
    try {
        if (!authorized) throw std::runtime_error("Authorize the local training session first.");
        if (selectedCustomerOnly && selectedCustomerId <= 0)
            throw std::runtime_error("Select a registered customer first.");
        const TrainingChange change = db.restoreLastTrainingChange(
            selectedCustomerOnly ? selectedCustomerId : 0);
        selectedCustomerId = change.userId;
        selectedTrainingAccountId = change.accountId;
        customerId = std::to_string(change.userId);
        username = change.username;
        customerName = change.customerName;
        accountType = change.accountType;
        accountNumber = change.accountNumber;
        previous = Cash(change.oldBalanceCents);
        amountValue = Cash(change.amountCents);
        updated = Cash(change.newBalanceCents);
        timestamp = change.timestamp;
        result = "SUCCESS";
        succeeded = true;
        message = "Last modification explicitly restored.";
        messageSuccess = true;
        lastSecurityEvidence = "Training change #" + std::to_string(change.id) +
            " explicitly restored at " + change.timestamp;
        AddOutput(lastSecurityEvidence + " | " + accountType + " #" + accountNumber +
                  " " + previous + " -> " + updated);
    } catch (const std::exception& e) {
        message = "Restore failed: " + std::string(e.what());
        messageSuccess = false;
        result = "FAILURE: " + std::string(e.what());
    }
    const std::string event =
        "TRAINING RESTORE | customer=" + customerName + " | customer_id=" + customerId +
        " | username=" + username + " | account_number=" + accountNumber +
        " | account_type=" + accountType + " | original=" + previous +
        " | amount=" + amountValue + " | updated=" + updated +
        " | result=" + result + " | time=" + timestamp;
    if (!succeeded) RecordEvent(event);
    if (selectedCustomerOnly) {
        lastEventAttack = "Restore last modification";
        lastEventCustomer = customerName;
        lastEventCustomerId = customerId;
        lastEventUsername = username;
        lastEventAccountNumber = accountNumber;
        lastEventAccountType = accountType;
        lastEventPrevious = previous;
        lastEventAmount = amountValue;
        lastEventModified = updated;
        lastEventResult = result;
        lastEventTimestamp = timestamp;
        showEventDetails = true;
    }
}

// Parses and executes one manual command.
void HackerUI::ExecuteCommand(const std::string& input) {
    std::istringstream parser(input);
    std::string action;
    parser >> action;
    if (action == "help") {
        AddOutput("commands: customers, accounts, security, select <username>");
        AddOutput("inspect, account <chequing|savings>, transactions, logs, restore");
        AddOutput("simulate <increase|decrease> <dollars>");
#ifdef __EMSCRIPTEN__
        AddOutput("test | report");
#else
        AddOutput("test | scan <nmap|curl|nikto> | report");
#endif
        AddOutput("Scanners accept no custom targets or shell commands.");
        message = "Manual command help displayed.";
        messageSuccess = true;
        return;
    }
    if (action == "customers") { DiscoverCustomers(); return; }
    if (action == "accounts") {
        const auto rows = db.query(
            "SELECT u.username,a.account_number,p.name,a.balance,a.status,a.nickname "
            "FROM users u JOIN accounts a ON a.user_id=u.id "
            "JOIN account_products p ON p.id=a.product_id ORDER BY u.id,a.id");
        if (rows.empty()) AddOutput("No registered fictional accounts.");
        for (const auto& row : rows) {
            AddOutput(row[0] + " #" + row[1] + " " + row[2] + " (" + row[5] +
                      ") " + Cash(std::stoll(row[3])) + " [" + row[4] + "]");
        }
        message = "Registered account records loaded from the local database.";
        messageSuccess = true;
        return;
    }
    if (action == "security") {
        const auto rows = db.query("SELECT username FROM users ORDER BY id");
        if (rows.empty()) AddOutput("No customer credentials to inspect.");
        for (const auto& row : rows)
            AddOutput(row[0] + ": PBKDF2-SHA256; plaintext not stored.");
        message = "Password protection status inspected; no credentials exposed.";
        messageSuccess = true;
        return;
    }
    if (action == "select") {
        parser >> selectedUsername;
        if (selectedUsername.empty()) throw std::runtime_error("Usage: select <registered-username>");
        const auto customer = db.query("SELECT id FROM users WHERE username=?",
                                       {selectedUsername});
        if (customer.empty())
            throw std::runtime_error("Customer not found in the local training database.");
        selectedCustomerId = std::stoi(customer[0][0]);
        selectedTrainingAccountId = 0;
        AddOutput("Selected local customer: " + selectedUsername);
        message = "Customer selected.";
        messageSuccess = true;
        return;
    }
    if (action == "account") {
        std::string type;
        parser >> type;
        std::transform(type.begin(), type.end(), type.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        if (type == "chequing") accountType = "Chequing";
        else if (type == "savings") accountType = "Savings";
        else throw std::runtime_error("Usage: account <chequing|savings>");
        selectedTrainingAccountId = 0;
        AddOutput("Selected account type: " + accountType);
        return;
    }
    if (action == "inspect") { InspectCustomer(); return; }
    if (action == "transactions") { ShowTransactions(); return; }
    if (action == "logs") { ShowSecurityLogs(); return; }
    if (action == "restore") { RestoreLastSimulation(); return; }
    if (action == "test") {
        if (!terminal.RunChecks()) AddOutput(terminal.Status());
#ifndef __EMSCRIPTEN__
        else AddOutput("Started actual local API and database security checks.");
#endif
        return;
    }
#ifndef __EMSCRIPTEN__
    if (action == "scan") {
        std::string tool;
        parser >> tool;
        std::transform(tool.begin(), tool.end(), tool.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        if (tool == "nmap") terminal.RunTool(SecurityTool::Nmap);
        else if (tool == "curl") terminal.RunTool(SecurityTool::Curl);
        else if (tool == "nikto") terminal.RunTool(SecurityTool::Nikto);
        else throw std::runtime_error("Usage: scan <nmap|curl|nikto>. Target is fixed to localhost.");
        AddOutput(terminal.Status());
        return;
    }
#endif
    if (action == "report") {
        if (!terminal.GenerateReport()) AddOutput(terminal.Status());
        else AddOutput("Generating a report from completed test results...");
        return;
    }
    if (action == "simulate") {
        std::string operation;
        std::string requestedAmount;
        parser >> operation >> requestedAmount;
        if (requestedAmount.empty()) throw std::runtime_error("Usage: simulate <increase|decrease> <dollars>");
        amount = requestedAmount;
        if (operation == "increase") SimulateBalanceChange(true);
        else if (operation == "decrease") SimulateBalanceChange(false);
        else throw std::runtime_error("Choose increase or decrease.");
        return;
    }
    throw std::runtime_error("Unsupported command. Type help to see the local command list.");
}
