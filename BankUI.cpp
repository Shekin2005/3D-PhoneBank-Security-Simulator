// Implements the phone banking screens and their user interactions.
#include "BankUI.h"
#include "Input.h"
#include "UIComponents.h"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>

namespace {
// Chooses a scale that lets the phone layout fit inside its panel.
float ScaleFor(Rectangle panel) {
    return std::min(panel.width / 420.0f, panel.height / 700.0f);
}

// Converts a vertical design position into a panel-relative row.
Rectangle Row(Rectangle panel, float y, float height = 46.0f) {
    const float s = ScaleFor(panel);
    return {panel.x + 24.0f * s, panel.y + y * s, panel.width - 48.0f * s, height * s};
}

// Parses a positive dollar amount and converts it to cents.
bool ParseCents(const std::string& text, long long& cents) {
    if (text.empty()) return false;
    const size_t dot = text.find('.');
    if (dot != std::string::npos && text.find('.', dot + 1) != std::string::npos) return false;
    const std::string dollars = dot == std::string::npos ? text : text.substr(0, dot);
    const std::string fraction = dot == std::string::npos ? "" : text.substr(dot + 1);
    if (dollars.empty() || fraction.size() > 2 || (dot != std::string::npos && fraction.empty())) return false;
    for (char c : dollars) if (c < '0' || c > '9') return false;
    for (char c : fraction) if (c < '0' || c > '9') return false;
    try {
        const long long whole = std::stoll(dollars);
        const long long partial = fraction.empty() ? 0 : std::stoll(fraction) * (fraction.size() == 1 ? 10 : 1);
        if (whole > (std::numeric_limits<long long>::max() - partial) / 100) return false;
        cents = whole * 100 + partial;
        return cents > 0 && cents <= 1000000000;
    } catch (...) {
        return false;
    }
}

// Formats an amount in cents as dollars with two decimal places.
std::string Money(long long cents) {
    std::ostringstream stream;
    stream << '$' << cents / 100 << '.' << std::setw(2) << std::setfill('0') << cents % 100;
    return stream.str();
}

// Formats a basis-point rate as a percentage.
std::string Rate(long long basisPoints) {
    std::ostringstream stream;
    stream << basisPoints / 100 << '.' << std::setw(2) << std::setfill('0')
           << basisPoints % 100 << '%';
    return stream.str();
}

// Converts an internal account category into its display label.
std::string CategoryLabel(const std::string& category) {
    if (category == "chequing") return "CHEQUING";
    if (category == "savings") return "SAVINGS";
    if (category == "credit") return "CREDIT CARD";
    return "FIXED DEPOSIT";
}

// Reports whether an account can be used as a deposit account.
bool IsDeposit(const Account& account) {
    return account.category != "credit";
}

// Returns a readable local date and time for the phone display.
std::string CurrentClock() {
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    if (!local) return "Local time unavailable";
    std::ostringstream stream;
    stream << std::put_time(local, "%A, %B %d  %I:%M %p");
    return stream.str();
}
}

// Initializes the bank UI with a database reference.
BankUI::BankUI(Database& database) : db(database) {}

// Stores a status message and success indicator.
void BankUI::SetMessage(const std::string& text, bool success) {
    message = text;
    messageSuccess = success;
}

// Clears all text-field focus flags.
void BankUI::ClearFields() {
    pinFocused = loginNameFocused = loginPasswordFocused = false;
    fullNameFocused = newUsernameFocused = newPasswordFocused = false;
    recipientFocused = recipientNicknameFocused = amountFocused = false;
    accountNicknameFocused = transferMessageFocused = merchantFocused = false;
}

// Returns to the phone home screen.
void BankUI::GoHome() {
    screen = Screen::Home;
    ClearFields();
}

// Begins the timed PIN unlock transition.
void BankUI::BeginUnlock() {
    unlocking = true;
    unlockStartedAt = GetTime();
    message.clear();
}

// Dispatches the currently selected bank screen.
void BankUI::Draw(Rectangle panel) {
    const float s = ScaleFor(panel);
    if (screen != lastRenderedScreen) {
        transitionFade = 0.12f;
        lastRenderedScreen = screen;
    }
    UIComponents::DrawPanel(panel, "PHONEBANK  /  SECURE APP", Color{48, 181, 139, 255});
    const Rectangle tabs{panel.x + panel.width - 136.0f * s, panel.y + 13.0f * s, 112.0f * s, 30.0f * s};
    if (UIComponents::Button(tabs, "Phone home", true, Color{51, 79, 87, 255})) {
        screen = Screen::Home;
        ClearFields();
    }
    if (message.size() && screen != Screen::Lock && screen != Screen::Pin) {
        UIComponents::DrawNotice({panel.x + 22.0f * s, panel.y + panel.height - 42.0f * s,
                                  panel.width - 44.0f * s, 32.0f * s}, message, messageSuccess);
    }

    switch (screen) {
    case Screen::Lock: DrawLock(panel); break;
    case Screen::Pin: DrawPin(panel); break;
    case Screen::Home: DrawHome(panel); break;
    case Screen::Login: DrawLogin(panel); break;
    case Screen::Register: DrawRegistration(panel); break;
    case Screen::Dashboard: DrawDashboard(panel); break;
    case Screen::AccountDetails: DrawAccountDetails(panel); break;
    case Screen::OpenAccount: DrawOpenAccount(panel); break;
    case Screen::AccountReview: DrawAccountReview(panel); break;
    case Screen::TransferMenu: DrawTransferMenu(panel); break;
    case Screen::InternalTransfer: DrawInternalTransfer(panel); break;
    case Screen::RecipientTransfer: DrawRecipientTransfer(panel); break;
    case Screen::ManageRecipients: DrawManageRecipients(panel); break;
    case Screen::AddRecipient: DrawAddRecipient(panel); break;
    case Screen::EditRecipient: DrawEditRecipient(panel); break;
    case Screen::RemoveRecipientConfirm: DrawRemoveRecipientConfirm(panel); break;
    case Screen::PayCard: DrawPayCard(panel); break;
    case Screen::CardPurchase: DrawCardPurchase(panel); break;
    case Screen::TransferConfirm: DrawTransferConfirm(panel); break;
    case Screen::AccountSettings: DrawAccountSettings(panel); break;
    case Screen::History: DrawHistory(panel); break;
    }
    if (transitionFade > 0.0f) {
        DrawRectangleRec({panel.x + 2.0f, panel.y + 55.0f * s, panel.width - 4.0f,
                          panel.height - 58.0f * s},
                         Color{220, 237, 232,
                               static_cast<unsigned char>(transitionFade * 110.0f / 0.12f)});
        transitionFade = std::max(0.0f, transitionFade - GetFrameTime());
    }
}

// Draws the locked phone screen and unlock button.
void BankUI::DrawLock(Rectangle panel) {
    const float s = ScaleFor(panel);
    const float cx = panel.x + panel.width / 2.0f;
    UIComponents::DrawLabel(cx - 125.0f * s, panel.y + 180.0f * s, CurrentClock(), 20, Color{177, 205, 215, 255});
    UIComponents::DrawLabel(cx - 84.0f * s, panel.y + 226.0f * s, "BATTERY  92%     LTE  SECURE", 15, Color{88, 207, 165, 255});
    UIComponents::DrawLabel(cx - 109.0f * s, panel.y + 290.0f * s, "Your phone is locked", 22, RAYWHITE);
    UIComponents::DrawLabel(cx - 96.0f * s, panel.y + 330.0f * s, "Tap below to unlock", 17, Color{164, 179, 187, 255});
    if (UIComponents::Button({cx - 130.0f * s, panel.y + 392.0f * s, 260.0f * s, 52.0f * s},
                             "Unlock phone", true, Color{44, 153, 123, 255})) {
        screen = Screen::Pin;
        pin.clear();
        SetMessage("", false);
    }
}

// Handles device PIN entry and starts the unlock animation.
void BankUI::DrawPin(Rectangle panel) {
    const float s = ScaleFor(panel);
    if (unlocking) {
        const float progress = static_cast<float>(std::min((GetTime() - unlockStartedAt) / 0.65, 1.0));
        const Vector2 center{panel.x + panel.width / 2.0f, panel.y + 288.0f * s};
        DrawRing(center, 20.0f * s, 25.0f * s, -90.0f,
                 -90.0f + progress * 360.0f, 32, Color{76, 222, 164, 255});
        UIComponents::DrawLabel(center.x - 53.0f * s, center.y + 34.0f * s,
                                "Unlocking...", 17, Color{178, 213, 203, 255});
        if (progress >= 1.0f) {
            unlocking = false;
            screen = Screen::Home;
            ClearFields();
        }
        return;
    }
    UIComponents::DrawLabel(panel.x + 40.0f * s, panel.y + 82.0f * s, "Enter your 4-digit device PIN", 19);
    bool clicked = UIComponents::TextField(Row(panel, 130.0f), "DEVICE PIN", pin, pinFocused, true);
    if (clicked) ClearFields(), pinFocused = true;
    const float keyW = 92.0f * s;
    const float gap = 12.0f * s;
    const float startX = panel.x + (panel.width - (3.0f * keyW + 2.0f * gap)) / 2.0f;
    for (int i = 1; i <= 9; ++i) {
        const int col = (i - 1) % 3;
        const int row = (i - 1) / 3;
        if (UIComponents::Button({startX + col * (keyW + gap), panel.y + (203.0f + row * 57.0f) * s,
                                  keyW, 46.0f * s}, std::to_string(i), true,
                                 Color{43, 62, 70, 255})) {
            if (pin.size() < 8) pin += std::to_string(i);
        }
    }
    if (UIComponents::Button({startX, panel.y + 374.0f * s, keyW, 46.0f * s}, "Clear", true,
                             Color{78, 71, 68, 255})) pin.clear();
    if (UIComponents::Button({startX + keyW + gap, panel.y + 374.0f * s, keyW, 46.0f * s}, "0", true,
                             Color{43, 62, 70, 255})) if (pin.size() < 8) pin += '0';
    if (UIComponents::Button({startX + 2.0f * (keyW + gap), panel.y + 374.0f * s, keyW, 46.0f * s},
                             "Unlock", true, Color{44, 153, 123, 255})) {
        if (pin == "1234") {
            BeginUnlock();
        } else {
            SetMessage("Incorrect PIN. Try again.", false);
            pin.clear();
        }
    }
    if (!message.empty()) UIComponents::DrawNotice(Row(panel, 442.0f), message, false);
    if (UIComponents::KeyboardEnabled() && IsKeyPressed(KEY_ENTER)) {
        if (pin == "1234") BeginUnlock();
        else { SetMessage("Incorrect PIN. Try again.", false); pin.clear(); }
    }
}

// Draws the phone home screen and Bank App entry.
void BankUI::DrawHome(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 30.0f * s, panel.y + 88.0f * s, CurrentClock(), 17, Color{175, 198, 208, 255});
    UIComponents::DrawLabel(panel.x + 30.0f * s, panel.y + 140.0f * s, "Welcome to your device", 24);
    DrawRectangleRounded({panel.x + 58.0f * s, panel.y + 222.0f * s, 116.0f * s, 116.0f * s},
                         0.22f, 10, Color{29, 158, 118, 255});
    UIComponents::DrawLabel(panel.x + 100.0f * s, panel.y + 243.0f * s, "$",
                            static_cast<int>(45.0f * s), RAYWHITE);
    if (UIComponents::Button({panel.x + 40.0f * s, panel.y + 350.0f * s, 154.0f * s, 44.0f * s},
                             "Bank App", true, Color{42, 113, 94, 255})) {
        screen = Screen::Login;
        SetMessage("", false);
        ClearFields();
    }
    UIComponents::DrawLabel(panel.x + 34.0f * s, panel.y + 435.0f * s,
                            "Fictional local training environment", 14, Color{131, 148, 157, 255});
}

// Handles customer sign-in and navigation.
void BankUI::DrawLogin(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 77.0f * s, "Sign in to your bank", 22);
    if (UIComponents::TextField(Row(panel, 139.0f), "USERNAME", loginName, loginNameFocused)) {
        ClearFields(); loginNameFocused = true;
    }
    if (UIComponents::TextField(Row(panel, 216.0f), "PASSWORD", loginPassword, loginPasswordFocused, true)) {
        ClearFields(); loginPasswordFocused = true;
    }
    if (UIComponents::Button(Row(panel, 295.0f), "Sign in", true, Color{38, 156, 118, 255})) {
        try {
            const int id = db.login(loginName, loginPassword);
            if (id > 0) {
                userId = id;
                username = loginName;
                screen = Screen::Dashboard;
                SetMessage("", false);
                ClearFields();
            } else {
                SetMessage("Sign-in failed. Check your username and password.", false);
                loginPassword.clear();
            }
        } catch (const std::exception& e) {
            SetMessage(std::string("Sign-in failed: ") + e.what(), false);
        }
    }
    if (UIComponents::Button(Row(panel, 359.0f), "Create a new account", true, Color{53, 80, 87, 255})) {
        screen = Screen::Register;
        SetMessage("", false);
        ClearFields();
    }
    if (UIComponents::Button(Row(panel, 423.0f), "Back to phone home", true, Color{53, 80, 87, 255})) {
        screen = Screen::Home;
        ClearFields();
    }
}

// Validates and submits fictional customer registration.
void BankUI::DrawRegistration(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 72.0f * s, "Create a fictional training account", 20);
    if (UIComponents::TextField(Row(panel, 132.0f), "FULL NAME", fullName, fullNameFocused)) {
        ClearFields(); fullNameFocused = true;
    }
    if (UIComponents::TextField(Row(panel, 210.0f), "USERNAME", newUsername, newUsernameFocused)) {
        ClearFields(); newUsernameFocused = true;
    }
    if (UIComponents::TextField(Row(panel, 288.0f), "PASSWORD (4+ CHARACTERS)", newPassword, newPasswordFocused, true)) {
        ClearFields(); newPasswordFocused = true;
    }
    if (UIComponents::Button(Row(panel, 367.0f), "Register", true, Color{38, 156, 118, 255})) {
        if (fullName.find_first_not_of(" \t") == std::string::npos ||
            newUsername.find_first_not_of(" \t") == std::string::npos || newPassword.size() < 4) {
            SetMessage("Enter a name, username, and password of 4+ characters.", false);
        } else {
            try {
                if (db.registerUser(fullName, newUsername, newPassword)) {
                    loginName = newUsername;
                    loginPassword.clear();
                    screen = Screen::Login;
                    SetMessage("Account created. Sign in to continue.", true);
                    ClearFields();
                } else {
                    SetMessage("Registration failed. Username may already exist.", false);
                }
            } catch (const std::exception& e) {
                SetMessage(std::string("Registration failed: ") + e.what(), false);
            }
        }
    }
    if (UIComponents::Button(Row(panel, 431.0f), "Back to sign in", true, Color{53, 80, 87, 255})) {
        screen = Screen::Login;
        ClearFields();
    }
}

// Lists accounts and routes dashboard actions.
void BankUI::DrawDashboard(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        // Load the signed-in customer and draw their scrollable account list.
        const auto user = db.query("SELECT name,username FROM users WHERE id=?", {std::to_string(userId)});
        const auto accounts = db.accounts(userId);
        if (user.empty()) throw std::runtime_error("Registered customer data is unavailable.");
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 74.0f * s,
                                "Welcome, " + user[0][0], 22);
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 106.0f * s,
                                "@" + user[0][1] + "   |   FICTIONAL LIVE ACCOUNTS", 14,
                                Color{122, 198, 171, 255});

        const Rectangle listBounds{panel.x + 21.0f * s, panel.y + 128.0f * s,
                                   panel.width - 42.0f * s, 248.0f * s};
        const float rowStep = 61.0f * s;
        const int visibleRows = std::max(1, static_cast<int>(listBounds.height / rowStep));
        const int maxScroll = std::max(0, static_cast<int>(accounts.size()) - visibleRows);
        dashboardScroll = std::clamp(dashboardScroll, 0, maxScroll);
        if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                dashboardScroll = std::max(0, dashboardScroll - 2);
            else if (UIComponents::Wheel() < 0.0f)
                dashboardScroll = std::min(maxScroll, dashboardScroll + 2);
        }
        if (accounts.empty()) {
            UIComponents::DrawLabel(listBounds.x + 10.0f * s, listBounds.y + 15.0f * s,
                                    "No accounts are attached to this profile.", 14,
                                    Color{174, 193, 191, 255});
        } else {
            BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                             static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
            const int end = std::min(static_cast<int>(accounts.size()),
                                     dashboardScroll + visibleRows);
            for (int index = dashboardScroll; index < end; ++index) {
                const Account& account = accounts[static_cast<size_t>(index)];
                const Rectangle row{listBounds.x,
                                    listBounds.y + (index - dashboardScroll) * rowStep,
                                    listBounds.width, rowStep - 4.0f * s};
                if (UIComponents::Button(row, "", true,
                        selectedAccountId == account.id ? Color{34, 91, 77, 255} :
                                                         Color{25, 39, 44, 255})) {
                    selectedAccountId = account.id;
                    screen = Screen::AccountDetails;
                    ClearFields();
                }
                const std::string status = account.category == "credit" ?
                    (account.cardStatus.empty() ? account.status : account.cardStatus) : account.status;
                const std::string balanceLabel = account.category == "credit" ?
                    "Outstanding " + Money(account.cents) :
                    "Balance " + Money(account.cents);
                UIComponents::DrawLabel(row.x + 11.0f * s, row.y + 5.0f * s,
                                        CategoryLabel(account.category) + "  |  " +
                                            account.nickname + "  (" + account.type + ")",
                                        12, Color{173, 220, 199, 255});
                UIComponents::DrawLabel(row.x + 11.0f * s, row.y + 27.0f * s,
                                        "#" + account.number + "  |  " + balanceLabel +
                                            "  |  " + status,
                                        12, RAYWHITE);
                if (account.category == "credit") {
                    UIComponents::DrawLabel(row.x + 11.0f * s, row.y + 44.0f * s,
                                            "Available " +
                                                Money(std::max(0LL, account.creditLimitCents - account.cents)),
                                            10, Color{131, 203, 172, 255});
                }
            }
            EndScissorMode();
        }

        // Route each dashboard button to the matching banking workflow.
        const char* labels[] = {
            "My Accounts", "Open New Account", "Transfer Money", "Manage Recipients",
            "Pay Credit Card", "Transaction Activity", "Account Settings", "Logout"
        };
        const Color colors[] = {
            Color{40, 100, 91, 255}, Color{34, 135, 101, 255},
            Color{37, 143, 111, 255}, Color{44, 103, 113, 255},
            Color{44, 103, 113, 255}, Color{48, 84, 94, 255},
            Color{50, 93, 99, 255}, Color{74, 62, 60, 255}
        };
        const float gap = 6.0f * s;
        const float buttonWidth = (panel.width - 48.0f * s - gap) / 2.0f;
        const float buttonHeight = 38.0f * s;
        const float firstY = panel.y + 392.0f * s;
        for (int index = 0; index < 8; ++index) {
            const int column = index % 2;
            const int row = index / 2;
            const Rectangle button{panel.x + 24.0f * s + column * (buttonWidth + gap),
                                   firstY + row * 44.0f * s, buttonWidth, buttonHeight};
            if (!UIComponents::Button(button, labels[index], true, colors[index]))
                continue;
            ClearFields();
            switch (index) {
            case 0:
                dashboardScroll = 0;
                break;
            case 1:
                selectedProductCode.clear();
                productScroll = 0;
                screen = Screen::OpenAccount;
                break;
            case 2:
                screen = Screen::TransferMenu;
                break;
            case 3:
                selectedRecipientId = 0;
                recipientScroll = 0;
                screen = Screen::ManageRecipients;
                break;
            case 4:
                selectedCardAccountId = 0;
                sourceAccountId = 0;
                screen = Screen::PayCard;
                break;
            case 5:
                historyOffset = 0;
                historyAccountId = 0;
                screen = Screen::History;
                break;
            case 6:
                selectedAccountId = 0;
                screen = Screen::AccountSettings;
                break;
            case 7:
                userId = 0;
                username.clear();
                selectedAccountId = 0;
                screen = Screen::Login;
                SetMessage("You have been securely logged out.", true);
                break;
            }
            break;
        }
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
}

// Displays details and recent activity for one account.
void BankUI::DrawAccountDetails(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const Account account = db.account(selectedAccountId);
        if (account.user != userId)
            throw std::runtime_error("The selected account does not belong to this customer.");
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 75.0f * s,
                                account.type + "  /  " + account.nickname, 20);
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 108.0f * s,
                                CategoryLabel(account.category) + "  |  #" + account.number +
                                    "  |  " + account.status,
                                13, Color{160, 205, 184, 255});
        // Show card terms or deposit-account terms, depending on the product.
        if (account.category == "credit") {
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 150.0f * s,
                                    "FICTIONAL TRAINING CARD  " + account.maskedCardNumber, 15,
                                    Color{141, 222, 185, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 181.0f * s,
                                    "Cardholder: " + account.cardholderName, 14);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 209.0f * s,
                                    "Expiry: " + account.expiryDate + "  |  Card status: " +
                                        account.cardStatus, 13, Color{190, 208, 204, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 246.0f * s,
                                    "Credit limit: " + Money(account.creditLimitCents), 15);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 275.0f * s,
                                    "Available credit: " +
                                        Money(std::max(0LL, account.creditLimitCents - account.cents)),
                                    15, Color{134, 231, 173, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 304.0f * s,
                                    "Outstanding: " + Money(account.cents) +
                                        "  |  Statement: " + Money(account.statementBalanceCents),
                                    14);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 332.0f * s,
                                    "Minimum payment: " + Money(account.minimumPaymentCents) +
                                        "  |  Due: " + account.paymentDueDate,
                                    13, Color{191, 206, 204, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 360.0f * s,
                                    "Simulated APR: " + Rate(account.annualInterestBps), 13,
                                    Color{191, 206, 204, 255});
        } else {
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 152.0f * s,
                                    "Current balance: " + Money(account.cents), 22);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 191.0f * s,
                                    "Daily transfer limit: " +
                                        (account.dailyTransferLimitCents > 0 ?
                                            Money(account.dailyTransferLimitCents) : "Not configured"),
                                    14, Color{190, 208, 204, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 220.0f * s,
                                    "Simulated annual interest: " +
                                        Rate(account.annualInterestBps) +
                                        "  |  Monthly fee: " + Money(account.monthlyFeeCents),
                                    13, Color{190, 208, 204, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 249.0f * s,
                                    "Opened: " + account.openedAt, 12,
                                    Color{158, 177, 181, 255});
            if (account.category == "fixed_deposit")
                UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 276.0f * s,
                                        std::to_string(account.termMonths) +
                                            " month term  |  Matures: " + account.maturesAt,
                                        12, Color{158, 177, 181, 255});
        }

        // Restrict the recent activity preview to transactions involving this account.
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 407.0f * s,
                                "Recent activity on this account", 15,
                                Color{166, 215, 191, 255});
        const auto activity = db.transactions(userId, 20, 0);
        int shown = 0;
        for (const auto& item : activity) {
            if (item.fromAccountNumber != account.number &&
                item.toAccountNumber != account.number)
                continue;
            UIComponents::DrawLabel(panel.x + 27.0f * s,
                                    panel.y + (439.0f + shown * 27.0f) * s,
                                    item.kind + "  " + Money(item.amountCents) + "  " +
                                        (item.message.empty() ? item.timestamp : item.message),
                                    11, Color{190, 208, 204, 255});
            if (++shown == 3)
                break;
        }
        if (shown == 0)
            UIComponents::DrawLabel(panel.x + 27.0f * s, panel.y + 439.0f * s,
                                    "No activity recorded for this account.", 12,
                                    Color{151, 171, 175, 255});

        if (UIComponents::Button(Row(panel, 515.0f, 32.0f),
                                 "View full account activity", true,
                                 Color{47, 86, 93, 255})) {
            historyOffset = 0;
            historyAccountId = account.id;
            screen = Screen::History;
        }
        const float buttonY = panel.y + 553.0f * s;
        const float halfWidth = (panel.width - 52.0f * s) / 2.0f;
        if (UIComponents::Button({panel.x + 24.0f * s, buttonY, halfWidth, 38.0f * s},
                                 "Account settings", true, Color{50, 93, 99, 255})) {
            accountNickname = account.nickname;
            screen = Screen::AccountSettings;
            ClearFields();
        }
        if (UIComponents::Button({panel.x + 28.0f * s + halfWidth, buttonY, halfWidth, 38.0f * s},
                                 "My Accounts", true, Color{50, 93, 99, 255})) {
            selectedAccountId = 0;
            screen = Screen::Dashboard;
        }
        if (account.category == "credit") {
            const float actionY = buttonY + 43.0f * s;
            if (UIComponents::Button({panel.x + 24.0f * s, actionY, halfWidth, 38.0f * s},
                                     "Fictional purchase", account.cardStatus == "Active",
                                     Color{38, 133, 91, 255})) {
                selectedAccountId = account.id;
                amount = "";
                merchant = "Fictional purchase";
                screen = Screen::CardPurchase;
                ClearFields();
            }
            if (UIComponents::Button({panel.x + 28.0f * s + halfWidth, actionY, halfWidth, 38.0f * s},
                                     "Pay credit card", true, Color{43, 102, 116, 255})) {
                selectedCardAccountId = account.id;
                sourceAccountId = 0;
                screen = Screen::PayCard;
                ClearFields();
            }
        }
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
        screen = Screen::Dashboard;
    }
}

// Lists configurable account products.
void BankUI::DrawOpenAccount(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 76.0f * s,
                            "OPEN A NEW FICTIONAL ACCOUNT", 17,
                            Color{140, 255, 170, 255});
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 105.0f * s,
                            "Products, limits, fees and rates are simulated.", 12,
                            Color{165, 187, 176, 255});
    try {
        const auto products = db.accountProducts();
        const float top = panel.y + 130.0f * s;
        const float bottom = panel.y + panel.height - 104.0f * s;
        const Rectangle listBounds{panel.x + 20.0f * s, top,
                                   panel.width - 40.0f * s,
                                   std::max(1.0f, bottom - top)};
        const float rowStep = 92.0f * s;
        const int visibleRows = std::max(1, static_cast<int>(listBounds.height / rowStep));
        const int maxScroll = std::max(0, static_cast<int>(products.size()) - visibleRows);
        productScroll = std::clamp(productScroll, 0, maxScroll);
        if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                productScroll = std::max(0, productScroll - 1);
            else if (UIComponents::Wheel() < 0.0f)
                productScroll = std::min(maxScroll, productScroll + 1);
        }
        if (products.empty()) {
            UIComponents::DrawLabel(listBounds.x + 12.0f * s, listBounds.y + 14.0f * s,
                                    "No account products are currently available.", 13,
                                    Color{236, 178, 147, 255});
        } else {
            BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                             static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
            const int end = std::min(static_cast<int>(products.size()),
                                     productScroll + visibleRows);
            for (int index = productScroll; index < end; ++index) {
                const AccountProduct& product = products[static_cast<size_t>(index)];
                const Rectangle row{listBounds.x,
                                    listBounds.y + (index - productScroll) * rowStep,
                                    listBounds.width, rowStep - 5.0f * s};
                if (UIComponents::Button(row, "", true,
                        product.code == selectedProductCode ? Color{32, 87, 72, 255} :
                                                              Color{24, 39, 44, 255})) {
                    selectedProductCode = product.code;
                    accountNickname = product.name;
                    selectedTermMonths = 3;
                    termsAccepted = false;
                    screen = Screen::AccountReview;
                    ClearFields();
                }
                UIComponents::DrawLabel(row.x + 10.0f * s, row.y + 5.0f * s,
                                        product.name + "  |  " + CategoryLabel(product.category),
                                        13, Color{153, 230, 187, 255});
                UIComponents::DrawLabel(row.x + 10.0f * s, row.y + 28.0f * s,
                                        product.benefits, 11, RAYWHITE);
                std::string terms = product.terms;
                if (product.dailyTransferLimitCents > 0)
                    terms += "  Daily limit: " + Money(product.dailyTransferLimitCents) + ".";
                if (product.annualInterestBps > 0)
                    terms += "  Simulated APR: " + Rate(product.annualInterestBps) + ".";
                if (product.monthlyFeeCents > 0)
                    terms += "  Monthly fee: " + Money(product.monthlyFeeCents) + ".";
                if (product.creditLimitCents > 0)
                    terms += "  Credit limit: " + Money(product.creditLimitCents) + ".";
                UIComponents::DrawLabel(row.x + 10.0f * s, row.y + 52.0f * s,
                                        terms, 10, Color{171, 193, 188, 255});
            }
            EndScissorMode();
        }
    } catch (const std::exception& e) {
        SetMessage(std::string("Unable to load account products: ") + e.what(), false);
    }
    if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                             "Back to My Accounts", true, Color{59, 70, 75, 255}))
        screen = Screen::Dashboard;
}

// Reviews and confirms a new account opening.
void BankUI::DrawAccountReview(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto products = db.accountProducts();
        const auto selected = std::find_if(products.begin(), products.end(),
            [&](const AccountProduct& product) { return product.code == selectedProductCode; });
        if (selected == products.end()) {
            screen = Screen::OpenAccount;
            return;
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 76.0f * s,
                                "REVIEW FICTIONAL ACCOUNT", 17,
                                Color{140, 255, 170, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 108.0f * s,
                                selected->name, 20, RAYWHITE);
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 142.0f * s,
                                selected->benefits, 13, Color{177, 203, 195, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 169.0f * s,
                                selected->terms, 12, Color{177, 203, 195, 255});
        if (selected->creditLimitCents > 0)
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 199.0f * s,
                                    "Credit limit: " + Money(selected->creditLimitCents), 13);
        if (selected->dailyTransferLimitCents > 0)
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 225.0f * s,
                                    "Daily transfer limit: " +
                                        Money(selected->dailyTransferLimitCents), 13);
        if (selected->annualInterestBps > 0)
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 251.0f * s,
                                    "Simulated annual interest: " +
                                        Rate(selected->annualInterestBps), 13);
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 277.0f * s,
                                "Monthly fee: " + Money(selected->monthlyFeeCents), 13);

        if (UIComponents::TextField(Row(panel, 325.0f), "ACCOUNT NICKNAME",
                                    accountNickname, accountNicknameFocused)) {
            ClearFields();
            accountNicknameFocused = true;
        }
        if (selected->requiresTerm) {
            UIComponents::DrawLabel(panel.x + 25.0f * s, panel.y + 384.0f * s,
                                    "FIXED DEPOSIT TERM", 12, Color{174, 194, 187, 255});
            const float half = (panel.width - 54.0f * s) / 3.0f;
            for (int index = 0; index < 3; ++index) {
                const int months = (index + 1) * 3;
                const Rectangle termButton{panel.x + 24.0f * s + index * (half + 3.0f * s),
                                           panel.y + 408.0f * s, half, 38.0f * s};
                if (UIComponents::Button(termButton, std::to_string(months) + " months",
                                         true, selectedTermMonths == months ?
                                             Color{34, 127, 91, 255} : Color{45, 70, 75, 255}))
                    selectedTermMonths = months;
            }
        }
        const float acceptY = selected->requiresTerm ? 465.0f : 400.0f;
        if (UIComponents::Button(Row(panel, acceptY), termsAccepted ?
                                 "Terms accepted (click to review)" : "I have read and accept the terms",
                                 true, termsAccepted ? Color{37, 120, 85, 255} :
                                                       Color{49, 80, 85, 255}))
            termsAccepted = !termsAccepted;
        UIComponents::DrawLabel(panel.x + 27.0f * s, panel.y + (acceptY + 48.0f) * s,
                                "New accounts open with $0.00. Fund them only by transfer.",
                                11, Color{171, 198, 190, 255});
        const float confirmY = selected->requiresTerm ? 536.0f : 471.0f;
        if (UIComponents::Button(Row(panel, confirmY),
                                 "Confirm Open Account", termsAccepted &&
                                     accountNickname.find_first_not_of(" \t\r\n") != std::string::npos,
                                 Color{34, 135, 91, 255})) {
            const Account created = db.createAccount(userId, selected->code,
                                                      accountNickname,
                                                      selected->requiresTerm ? selectedTermMonths : 0);
            selectedAccountId = created.id;
            screen = Screen::Dashboard;
            termsAccepted = false;
            ClearFields();
            SetMessage(created.type + " opened with zero balance.", true);
        }
        if (UIComponents::Button(Row(panel, confirmY + 55.0f), "Cancel", true,
                                 Color{59, 70, 75, 255})) {
            screen = Screen::OpenAccount;
            termsAccepted = false;
        }
    } catch (const std::exception& e) {
        SetMessage(std::string("Account creation failed: ") + e.what(), false);
    }
}

// Routes to internal, recipient, card, and history screens.
void BankUI::DrawTransferMenu(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 78.0f * s,
                            "TRANSFER MONEY", 20, Color{140, 255, 170, 255});
    UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 110.0f * s,
                            "Choose an authorized fictional banking action.", 13,
                            Color{165, 187, 176, 255});
    const char* options[] = {
        "Transfer Between My Accounts", "Transfer to Saved Recipient",
        "Add New Recipient", "Pay Credit Card", "View Transfer History",
        "Back to dashboard"
    };
    for (int index = 0; index < 6; ++index) {
        if (!UIComponents::Button(Row(panel, 144.0f + index * 58.0f, 48.0f),
                                  options[index], true,
                                  index == 5 ? Color{59, 70, 75, 255} :
                                               Color{39, 119, 106, 255}))
            continue;
        ClearFields();
        if (index == 0) {
            sourceAccountId = destinationAccountId = 0;
            selectingDestination = false;
            amount.clear();
            transferMessage.clear();
            accountChoiceScroll = 0;
            screen = Screen::InternalTransfer;
        } else if (index == 1) {
            selectedRecipientId = selectedRecipientAccountId = sourceAccountId = 0;
            amount.clear();
            transferMessage.clear();
            recipientScroll = accountChoiceScroll = 0;
            screen = Screen::RecipientTransfer;
        } else if (index == 2) {
            recipient.clear();
            recipientNickname.clear();
            recipientCandidatesLoaded = false;
            selectedRecipientCandidateId = 0;
            screen = Screen::AddRecipient;
        } else if (index == 3) {
            selectedCardAccountId = sourceAccountId = 0;
            amount.clear();
            transferMessage.clear();
            screen = Screen::PayCard;
        } else if (index == 4) {
            historyOffset = 0;
            screen = Screen::History;
        } else {
            screen = Screen::Dashboard;
        }
        break;
    }
}

// Selects owned source/destination accounts for a transfer.
void BankUI::DrawInternalTransfer(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto accounts = db.accounts(userId);
        UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 76.0f * s,
                                "TRANSFER BETWEEN MY ACCOUNTS", 16,
                                Color{140, 255, 170, 255});
        const float halfWidth = (panel.width - 51.0f * s) / 2.0f;
        if (UIComponents::Button({panel.x + 23.0f * s, panel.y + 112.0f * s,
                                  halfWidth, 40.0f * s},
                                 sourceAccountId == 0 ? "Choose source account" :
                                     "From #" + (sourceAccountId > 0 ?
                                         db.account(sourceAccountId).number : ""),
                                 !selectingDestination, Color{43, 112, 99, 255}))
            selectingDestination = false;
        if (UIComponents::Button({panel.x + 27.0f * s + halfWidth, panel.y + 112.0f * s,
                                  halfWidth, 40.0f * s},
                                 destinationAccountId == 0 ? "Choose destination" :
                                     "To #" + (destinationAccountId > 0 ?
                                         db.account(destinationAccountId).number : ""),
                                 selectingDestination, Color{43, 112, 99, 255}))
            selectingDestination = true;
        if (UIComponents::TextField(Row(panel, 166.0f), "AMOUNT IN DOLLARS",
                                    amount, amountFocused)) {
            ClearFields(); amountFocused = true;
        }
        if (UIComponents::TextField(Row(panel, 224.0f), "OPTIONAL TRANSFER MESSAGE",
                                    transferMessage, transferMessageFocused)) {
            ClearFields(); transferMessageFocused = true;
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 283.0f * s,
                                selectingDestination ? "SELECT DESTINATION" :
                                                       "SELECT SOURCE ACCOUNT",
                                12, Color{164, 196, 184, 255});
        const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 306.0f * s,
                                   panel.width - 40.0f * s, 202.0f * s};
        // Offer only active deposit accounts that fit the current transfer choice.
        std::vector<Account> choices;
        for (const auto& account : accounts)
            if (IsDeposit(account) && account.status == "Active" &&
                (!selectingDestination || account.id != sourceAccountId))
                choices.push_back(account);
        const float rowStep = 48.0f * s;
        const int visibleRows = std::max(1, static_cast<int>(listBounds.height / rowStep));
        const int maxScroll = std::max(0, static_cast<int>(choices.size()) - visibleRows);
        accountChoiceScroll = std::clamp(accountChoiceScroll, 0, maxScroll);
        if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                accountChoiceScroll = std::max(0, accountChoiceScroll - 1);
            else if (UIComponents::Wheel() < 0.0f)
                accountChoiceScroll = std::min(maxScroll, accountChoiceScroll + 1);
        }
        BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                         static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
        const int end = std::min(static_cast<int>(choices.size()),
                                 accountChoiceScroll + visibleRows);
        for (int index = accountChoiceScroll; index < end; ++index) {
            const Account& account = choices[static_cast<size_t>(index)];
            const Rectangle row{listBounds.x, listBounds.y +
                                (index - accountChoiceScroll) * rowStep,
                                listBounds.width, rowStep - 3.0f * s};
            if (UIComponents::Button(row, "", true, Color{28, 46, 49, 255})) {
                if (selectingDestination)
                    destinationAccountId = account.id;
                else {
                    sourceAccountId = account.id;
                    if (destinationAccountId == account.id)
                        destinationAccountId = 0;
                }
            }
            UIComponents::DrawLabel(row.x + 9.0f * s, row.y + 4.0f * s,
                                    account.nickname + "  #" + account.number, 12, RAYWHITE);
            UIComponents::DrawLabel(row.x + 9.0f * s, row.y + 23.0f * s,
                                    account.type + "  |  " + Money(account.cents), 11,
                                    Color{164, 203, 188, 255});
        }
        EndScissorMode();
        // Parse and save the transfer details before opening the confirmation screen.
        const float actionY = panel.height / s - 150.0f;
        if (UIComponents::Button(Row(panel, actionY), "Review Transfer",
                                 sourceAccountId > 0 && destinationAccountId > 0 &&
                                     sourceAccountId != destinationAccountId,
                                 Color{37, 145, 105, 255})) {
            pendingCents = 0;
            if (!ParseCents(amount, pendingCents)) {
                SetMessage("Enter a valid positive dollar amount with up to two decimals.", false);
            } else {
                pendingAction = PendingAction::Transfer;
                pendingSourceAccountId = sourceAccountId;
                pendingDestinationAccountId = destinationAccountId;
                pendingMessage = transferMessage;
                confirmationReturnScreen = Screen::InternalTransfer;
                screen = Screen::TransferConfirm;
            }
        }
        if (UIComponents::Button(Row(panel, actionY + 50.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::TransferMenu;
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
}

// Selects a saved recipient and owned source account.
void BankUI::DrawRecipientTransfer(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto recipients = db.recipients(userId);
        const auto accounts = db.accounts(userId);
        UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 76.0f * s,
                                "TRANSFER TO SAVED RECIPIENT", 16,
                                Color{140, 255, 170, 255});
        const Rectangle recipientBounds{panel.x + 20.0f * s, panel.y + 112.0f * s,
                                        panel.width - 40.0f * s, 143.0f * s};
        if (recipients.empty()) {
            UIComponents::DrawLabel(recipientBounds.x + 9.0f * s, recipientBounds.y + 8.0f * s,
                                    "No saved recipients. Add a verified customer first.", 12,
                                    Color{213, 182, 149, 255});
        } else {
            const float step = 43.0f * s;
            const int visible = std::max(1, static_cast<int>(recipientBounds.height / step));
            const int maxScroll = std::max(0, static_cast<int>(recipients.size()) - visible);
            recipientScroll = std::clamp(recipientScroll, 0, maxScroll);
            if (CheckCollisionPointRec(UIComponents::Pointer(), recipientBounds)) {
                if (UIComponents::Wheel() > 0.0f)
                    recipientScroll = std::max(0, recipientScroll - 1);
                else if (UIComponents::Wheel() < 0.0f)
                    recipientScroll = std::min(maxScroll, recipientScroll + 1);
            }
            BeginScissorMode(static_cast<int>(recipientBounds.x),
                             static_cast<int>(recipientBounds.y),
                             static_cast<int>(recipientBounds.width),
                             static_cast<int>(recipientBounds.height));
            const int end = std::min(static_cast<int>(recipients.size()), recipientScroll + visible);
            for (int index = recipientScroll; index < end; ++index) {
                const auto& item = recipients[static_cast<size_t>(index)];
                const Rectangle row{recipientBounds.x,
                                    recipientBounds.y + (index - recipientScroll) * step,
                                    recipientBounds.width, step - 3.0f * s};
                if (UIComponents::Button(row, "", true,
                        selectedRecipientId == item.id ? Color{35, 101, 81, 255} :
                                                         Color{27, 44, 48, 255})) {
                    selectedRecipientId = item.id;
                    selectedRecipientAccountId = item.accountId;
                }
                UIComponents::DrawLabel(row.x + 8.0f * s, row.y + 3.0f * s,
                                        item.nickname + "  @" + item.username, 11, RAYWHITE);
                UIComponents::DrawLabel(row.x + 8.0f * s, row.y + 21.0f * s,
                                        item.accountName + "  #" + item.accountNumber +
                                            "  " + item.accountStatus,
                                        10, Color{159, 203, 187, 255});
            }
            EndScissorMode();
        }
        const Rectangle sourceBounds{panel.x + 20.0f * s, panel.y + 264.0f * s,
                                     panel.width - 40.0f * s, 105.0f * s};
        UIComponents::DrawLabel(sourceBounds.x + 2.0f * s, sourceBounds.y,
                                sourceAccountId == 0 ? "Choose a source account:" :
                                    "Source account #" + db.account(sourceAccountId).number,
                                11, Color{164, 196, 184, 255});
        std::vector<Account> sources;
        for (const auto& account : accounts)
            if (IsDeposit(account) && account.status == "Active")
                sources.push_back(account);
        const float sourceStep = 39.0f * s;
        const int sourceVisible = std::max(1, static_cast<int>(sourceBounds.height / sourceStep));
        const int sourceMaxScroll = std::max(0, static_cast<int>(sources.size()) - sourceVisible);
        accountChoiceScroll = std::clamp(accountChoiceScroll, 0, sourceMaxScroll);
        if (CheckCollisionPointRec(UIComponents::Pointer(), sourceBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                accountChoiceScroll = std::max(0, accountChoiceScroll - 1);
            else if (UIComponents::Wheel() < 0.0f)
                accountChoiceScroll = std::min(sourceMaxScroll, accountChoiceScroll + 1);
        }
        BeginScissorMode(static_cast<int>(sourceBounds.x), static_cast<int>(sourceBounds.y),
                         static_cast<int>(sourceBounds.width), static_cast<int>(sourceBounds.height));
        const int sourceEnd = std::min(static_cast<int>(sources.size()),
                                       accountChoiceScroll + sourceVisible);
        for (int index = accountChoiceScroll; index < sourceEnd; ++index) {
            const Account& account = sources[static_cast<size_t>(index)];
            const Rectangle row{sourceBounds.x, sourceBounds.y + 17.0f * s +
                                (index - accountChoiceScroll) * sourceStep,
                                sourceBounds.width, sourceStep - 2.0f * s};
            if (UIComponents::Button(row, account.nickname + "  #" + account.number +
                                     "  " + Money(account.cents), true,
                                     sourceAccountId == account.id ? Color{34, 111, 87, 255} :
                                                                     Color{31, 48, 51, 255}))
                sourceAccountId = account.id;
        }
        EndScissorMode();
        if (UIComponents::TextField(Row(panel, 380.0f), "AMOUNT IN DOLLARS",
                                    amount, amountFocused)) {
            ClearFields(); amountFocused = true;
        }
        if (UIComponents::TextField(Row(panel, 436.0f), "OPTIONAL MESSAGE",
                                    transferMessage, transferMessageFocused)) {
            ClearFields(); transferMessageFocused = true;
        }
        const float actionY = panel.height / s - 150.0f;
        if (UIComponents::Button(Row(panel, actionY), "Review Recipient Transfer",
                                 selectedRecipientId > 0 && selectedRecipientAccountId > 0 &&
                                     sourceAccountId > 0,
                                 Color{37, 145, 105, 255})) {
            pendingCents = 0;
            if (!ParseCents(amount, pendingCents)) {
                SetMessage("Enter a valid positive dollar amount with up to two decimals.", false);
            } else {
                pendingAction = PendingAction::Transfer;
                pendingSourceAccountId = sourceAccountId;
                pendingDestinationAccountId = selectedRecipientAccountId;
                pendingMessage = transferMessage;
                confirmationReturnScreen = Screen::RecipientTransfer;
                screen = Screen::TransferConfirm;
            }
        }
        if (UIComponents::Button(Row(panel, actionY + 50.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::TransferMenu;
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
}

// Lists saved recipients and edit/remove actions.
void BankUI::DrawManageRecipients(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto recipients = db.recipients(userId);
        UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                                "MANAGE SAVED RECIPIENTS", 17,
                                Color{140, 255, 170, 255});
        const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 120.0f * s,
                                   panel.width - 40.0f * s, 330.0f * s};
        if (recipients.empty()) {
            UIComponents::DrawLabel(listBounds.x + 10.0f * s, listBounds.y + 12.0f * s,
                                    "No recipients have been saved.", 13,
                                    Color{176, 193, 190, 255});
        } else {
            const float step = 57.0f * s;
            const int visible = std::max(1, static_cast<int>(listBounds.height / step));
            const int maxScroll = std::max(0, static_cast<int>(recipients.size()) - visible);
            recipientScroll = std::clamp(recipientScroll, 0, maxScroll);
            if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
                if (UIComponents::Wheel() > 0.0f)
                    recipientScroll = std::max(0, recipientScroll - 1);
                else if (UIComponents::Wheel() < 0.0f)
                    recipientScroll = std::min(maxScroll, recipientScroll + 1);
            }
            BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                             static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
            const int end = std::min(static_cast<int>(recipients.size()), recipientScroll + visible);
            for (int index = recipientScroll; index < end; ++index) {
                const auto& item = recipients[static_cast<size_t>(index)];
                const Rectangle row{listBounds.x,
                                    listBounds.y + (index - recipientScroll) * step,
                                    listBounds.width, step - 3.0f * s};
                if (UIComponents::Button(row, "", true,
                        selectedRecipientId == item.id ? Color{35, 101, 81, 255} :
                                                         Color{27, 44, 48, 255}))
                    selectedRecipientId = item.id;
                UIComponents::DrawLabel(row.x + 9.0f * s, row.y + 5.0f * s,
                                        item.nickname + "  |  " + item.customerName +
                                            "  @" + item.username, 11, RAYWHITE);
                UIComponents::DrawLabel(row.x + 9.0f * s, row.y + 27.0f * s,
                                        item.accountName + "  #" + item.accountNumber +
                                            "  |  " + item.accountStatus,
                                        10, Color{159, 203, 187, 255});
            }
            EndScissorMode();
        }
        const float gap = 5.0f * s;
        const float half = (panel.width - 48.0f * s - gap) / 2.0f;
        const float y = panel.y + 472.0f * s;
        if (UIComponents::Button({panel.x + 24.0f * s, y, half, 39.0f * s},
                                 "Add Recipient", true, Color{37, 132, 98, 255})) {
            recipient.clear();
            recipientNickname.clear();
            selectedRecipientCandidateId = 0;
            recipientCandidatesLoaded = false;
            screen = Screen::AddRecipient;
            ClearFields();
        }
        if (UIComponents::Button({panel.x + 28.0f * s + half, y, half, 39.0f * s},
                                 "Edit Nickname", selectedRecipientId > 0,
                                 Color{48, 94, 105, 255})) {
            const auto selected = std::find_if(recipients.begin(), recipients.end(),
                [&](const SavedRecipient& item) { return item.id == selectedRecipientId; });
            if (selected != recipients.end()) {
                recipientNickname = selected->nickname;
                screen = Screen::EditRecipient;
                ClearFields();
            }
        }
        const float y2 = y + 45.0f * s;
        if (UIComponents::Button({panel.x + 24.0f * s, y2, half, 39.0f * s},
                                 "Remove Recipient", selectedRecipientId > 0,
                                 Color{139, 73, 62, 255}))
            screen = Screen::RemoveRecipientConfirm;
        if (UIComponents::Button({panel.x + 28.0f * s + half, y2, half, 39.0f * s},
                                 "Transfer to Selected", selectedRecipientId > 0,
                                 Color{39, 120, 105, 255})) {
            const auto selected = std::find_if(recipients.begin(), recipients.end(),
                [&](const SavedRecipient& item) { return item.id == selectedRecipientId; });
            if (selected != recipients.end()) {
                selectedRecipientAccountId = selected->accountId;
                sourceAccountId = 0;
                amount.clear();
                transferMessage.clear();
                accountChoiceScroll = 0;
                screen = Screen::RecipientTransfer;
                ClearFields();
            }
        }
        if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                                 "Back to dashboard", true, Color{59, 70, 75, 255}))
            screen = Screen::Dashboard;
    } catch (const std::exception& e) {
        SetMessage(std::string("Unable to load saved recipients: ") + e.what(), false);
    }
}

// Searches for and adds an external recipient.
void BankUI::DrawAddRecipient(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                            "ADD A REGISTERED RECIPIENT", 17,
                            Color{140, 255, 170, 255});
    if (UIComponents::TextField(Row(panel, 116.0f), "REGISTERED USERNAME OR ACCOUNT NUMBER",
                                recipient, recipientFocused)) {
        ClearFields(); recipientFocused = true;
    }
    if (UIComponents::Button(Row(panel, 170.0f), "Search registered customers", true,
                             Color{42, 107, 111, 255})) {
        recipientCandidatesLoaded = true;
        selectedRecipientCandidateId = 0;
        recipientNickname.clear();
    }
    std::vector<RecipientAccount> candidates;
    try {
        if (recipientCandidatesLoaded)
            candidates = db.recipientCandidates(userId, recipient);
    } catch (const std::exception& e) {
        SetMessage(std::string("Recipient search failed: ") + e.what(), false);
    }
    const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 228.0f * s,
                               panel.width - 40.0f * s, 220.0f * s};
    if (recipientCandidatesLoaded && candidates.empty()) {
        UIComponents::DrawLabel(listBounds.x + 8.0f * s, listBounds.y + 9.0f * s,
                                "No eligible registered deposit account found.", 12,
                                Color{221, 175, 146, 255});
    } else if (!candidates.empty()) {
        const float step = 54.0f * s;
        const int visible = std::max(1, static_cast<int>(listBounds.height / step));
        const int maxScroll = std::max(0, static_cast<int>(candidates.size()) - visible);
        recipientScroll = std::clamp(recipientScroll, 0, maxScroll);
        if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                recipientScroll = std::max(0, recipientScroll - 1);
            else if (UIComponents::Wheel() < 0.0f)
                recipientScroll = std::min(maxScroll, recipientScroll + 1);
        }
        BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                         static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
        const int end = std::min(static_cast<int>(candidates.size()), recipientScroll + visible);
        for (int index = recipientScroll; index < end; ++index) {
            const auto& candidate = candidates[static_cast<size_t>(index)];
            const Rectangle row{listBounds.x,
                                listBounds.y + (index - recipientScroll) * step,
                                listBounds.width, step - 3.0f * s};
            if (UIComponents::Button(row, "", true,
                    selectedRecipientCandidateId == candidate.account.id ?
                        Color{35, 101, 81, 255} : Color{27, 44, 48, 255})) {
                selectedRecipientCandidateId = candidate.account.id;
                recipientNickname = candidate.customerName;
            }
            UIComponents::DrawLabel(row.x + 8.0f * s, row.y + 4.0f * s,
                                    candidate.customerName + "  @" + candidate.username, 11, RAYWHITE);
            UIComponents::DrawLabel(row.x + 8.0f * s, row.y + 25.0f * s,
                                    candidate.account.type + "  #" + candidate.account.number +
                                        "  |  " + candidate.account.status,
                                    10, Color{158, 205, 187, 255});
        }
        EndScissorMode();
    }
    if (UIComponents::TextField(Row(panel, 466.0f), "RECIPIENT NICKNAME",
                                recipientNickname, recipientNicknameFocused)) {
        ClearFields(); recipientNicknameFocused = true;
    }
    if (UIComponents::Button(Row(panel, 526.0f), "Save Verified Recipient",
                             selectedRecipientCandidateId > 0 &&
                                 !recipientNickname.empty(),
                             Color{37, 132, 98, 255})) {
        try {
            db.addRecipient(userId, selectedRecipientCandidateId, recipientNickname);
            selectedRecipientId = 0;
            screen = Screen::ManageRecipients;
            SetMessage("Verified registered recipient saved.", true);
            ClearFields();
        } catch (const std::exception& e) {
            SetMessage(std::string("Unable to save recipient: ") + e.what(), false);
        }
    }
    if (UIComponents::Button(Row(panel, 580.0f), "Cancel", true,
                             Color{59, 70, 75, 255}))
        screen = Screen::ManageRecipients;
}

// Edits a saved recipient nickname.
void BankUI::DrawEditRecipient(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto saved = db.recipients(userId);
        const auto selected = std::find_if(saved.begin(), saved.end(),
            [&](const SavedRecipient& item) { return item.id == selectedRecipientId; });
        if (selected == saved.end()) {
            SetMessage("Select a saved recipient first.", false);
            screen = Screen::ManageRecipients;
            return;
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 78.0f * s,
                                "EDIT RECIPIENT NICKNAME", 17,
                                Color{140, 255, 170, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 112.0f * s,
                                selected->customerName + "  @" + selected->username +
                                    "  #" + selected->accountNumber, 12,
                                Color{169, 200, 187, 255});
        if (UIComponents::TextField(Row(panel, 164.0f), "RECIPIENT NICKNAME",
                                    recipientNickname, recipientNicknameFocused)) {
            ClearFields(); recipientNicknameFocused = true;
        }
        if (UIComponents::Button(Row(panel, 222.0f), "Save Nickname", true,
                                 Color{37, 132, 98, 255})) {
            db.updateRecipientNickname(userId, selectedRecipientId, recipientNickname);
            screen = Screen::ManageRecipients;
            SetMessage("Recipient nickname updated.", true);
            ClearFields();
        }
        if (UIComponents::Button(Row(panel, 284.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::ManageRecipients;
    } catch (const std::exception& e) {
        SetMessage(std::string("Unable to update recipient: ") + e.what(), false);
    }
}

// Confirms removal of a saved recipient.
void BankUI::DrawRemoveRecipientConfirm(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto saved = db.recipients(userId);
        const auto selected = std::find_if(saved.begin(), saved.end(),
            [&](const SavedRecipient& item) { return item.id == selectedRecipientId; });
        if (selected == saved.end()) {
            SetMessage("Select a saved recipient first.", false);
            screen = Screen::ManageRecipients;
            return;
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 90.0f * s,
                                "REMOVE SAVED RECIPIENT?", 18,
                                Color{255, 166, 142, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 136.0f * s,
                                selected->nickname + "  |  " + selected->customerName +
                                    "  @" + selected->username, 14);
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 168.0f * s,
                                "Only this saved-recipient entry will be removed.", 12,
                                Color{167, 188, 184, 255});
        if (UIComponents::Button(Row(panel, 225.0f), "Confirm Remove Recipient", true,
                                 Color{145, 68, 57, 255})) {
            db.removeRecipient(userId, selectedRecipientId);
            selectedRecipientId = 0;
            screen = Screen::ManageRecipients;
            SetMessage("Saved recipient removed.", true);
        }
        if (UIComponents::Button(Row(panel, 285.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::ManageRecipients;
    } catch (const std::exception& e) {
        SetMessage(std::string("Unable to remove recipient: ") + e.what(), false);
    }
}

// Selects deposit source and card for a payment.
void BankUI::DrawPayCard(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto accounts = db.accounts(userId);
        std::vector<Account> cards;
        std::vector<Account> deposits;
        for (const auto& account : accounts) {
            if (account.category == "credit")
                cards.push_back(account);
            else if (account.status == "Active")
                deposits.push_back(account);
        }
        UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 76.0f * s,
                                "PAY A FICTIONAL CREDIT CARD", 16,
                                Color{140, 255, 170, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 106.0f * s,
                                "Choose a card:", 12, Color{164, 196, 184, 255});
        const Rectangle cardBounds{panel.x + 20.0f * s, panel.y + 128.0f * s,
                                   panel.width - 40.0f * s, 130.0f * s};
        if (cards.empty()) {
            UIComponents::DrawLabel(cardBounds.x + 8.0f * s, cardBounds.y + 8.0f * s,
                                    "No credit cards are open.", 12,
                                    Color{218, 180, 151, 255});
        } else {
            const float step = 42.0f * s;
            const int visible = std::max(1, static_cast<int>(cardBounds.height / step));
            const int maxScroll = std::max(0, static_cast<int>(cards.size()) - visible);
            recipientScroll = std::clamp(recipientScroll, 0, maxScroll);
            if (CheckCollisionPointRec(UIComponents::Pointer(), cardBounds)) {
                if (UIComponents::Wheel() > 0.0f)
                    recipientScroll = std::max(0, recipientScroll - 1);
                else if (UIComponents::Wheel() < 0.0f)
                    recipientScroll = std::min(maxScroll, recipientScroll + 1);
            }
            BeginScissorMode(static_cast<int>(cardBounds.x), static_cast<int>(cardBounds.y),
                             static_cast<int>(cardBounds.width), static_cast<int>(cardBounds.height));
            const int end = std::min(static_cast<int>(cards.size()), recipientScroll + visible);
            for (int index = recipientScroll; index < end; ++index) {
                const Account& card = cards[static_cast<size_t>(index)];
                const Rectangle row{cardBounds.x, cardBounds.y + (index - recipientScroll) * step,
                                    cardBounds.width, step - 2.0f * s};
                if (UIComponents::Button(row, card.nickname + "  " + card.maskedCardNumber +
                                         "  Outstanding " + Money(card.cents), true,
                                         selectedCardAccountId == card.id ?
                                             Color{35, 101, 81, 255} : Color{27, 44, 48, 255}))
                    selectedCardAccountId = card.id;
            }
            EndScissorMode();
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 272.0f * s,
                                "Pay from:", 12, Color{164, 196, 184, 255});
        const Rectangle sourceBounds{panel.x + 20.0f * s, panel.y + 294.0f * s,
                                     panel.width - 40.0f * s, 120.0f * s};
        if (deposits.empty()) {
            UIComponents::DrawLabel(sourceBounds.x + 8.0f * s, sourceBounds.y + 8.0f * s,
                                    "No eligible deposit accounts.", 12,
                                    Color{218, 180, 151, 255});
        } else {
            const float step = 40.0f * s;
            const int visible = std::max(1, static_cast<int>(sourceBounds.height / step));
            const int maxScroll = std::max(0, static_cast<int>(deposits.size()) - visible);
            accountChoiceScroll = std::clamp(accountChoiceScroll, 0, maxScroll);
            if (CheckCollisionPointRec(UIComponents::Pointer(), sourceBounds)) {
                if (UIComponents::Wheel() > 0.0f)
                    accountChoiceScroll = std::max(0, accountChoiceScroll - 1);
                else if (UIComponents::Wheel() < 0.0f)
                    accountChoiceScroll = std::min(maxScroll, accountChoiceScroll + 1);
            }
            BeginScissorMode(static_cast<int>(sourceBounds.x), static_cast<int>(sourceBounds.y),
                             static_cast<int>(sourceBounds.width), static_cast<int>(sourceBounds.height));
            const int end = std::min(static_cast<int>(deposits.size()), accountChoiceScroll + visible);
            for (int index = accountChoiceScroll; index < end; ++index) {
                const Account& account = deposits[static_cast<size_t>(index)];
                const Rectangle row{sourceBounds.x, sourceBounds.y + (index - accountChoiceScroll) * step,
                                    sourceBounds.width, step - 2.0f * s};
                if (UIComponents::Button(row, account.nickname + "  #" + account.number +
                                         "  " + Money(account.cents), true,
                                         sourceAccountId == account.id ?
                                             Color{35, 101, 81, 255} : Color{27, 44, 48, 255}))
                    sourceAccountId = account.id;
            }
            EndScissorMode();
        }
        if (UIComponents::TextField(Row(panel, 428.0f), "PAYMENT AMOUNT IN DOLLARS",
                                    amount, amountFocused)) {
            ClearFields(); amountFocused = true;
        }
        if (UIComponents::Button(Row(panel, 486.0f), "Review Card Payment",
                                 selectedCardAccountId > 0 && sourceAccountId > 0,
                                 Color{37, 132, 98, 255})) {
            pendingCents = 0;
            if (!ParseCents(amount, pendingCents)) {
                SetMessage("Enter a valid positive payment amount.", false);
            } else {
                pendingAction = PendingAction::CardPayment;
                pendingSourceAccountId = sourceAccountId;
                pendingCardAccountId = selectedCardAccountId;
                pendingMessage = transferMessage;
                confirmationReturnScreen = Screen::PayCard;
                screen = Screen::TransferConfirm;
            }
        }
        if (UIComponents::Button(Row(panel, 542.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::TransferMenu;
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
}

// Collects merchant and amount details for a card purchase.
void BankUI::DrawCardPurchase(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const Account card = db.account(selectedAccountId);
        if (card.user != userId || card.category != "credit")
            throw std::runtime_error("Select a credit card belonging to this customer.");
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 78.0f * s,
                                "SIMULATED FICTIONAL PURCHASE", 17,
                                Color{140, 255, 170, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 112.0f * s,
                                card.nickname + "  " + card.maskedCardNumber, 13,
                                Color{173, 203, 193, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 142.0f * s,
                                "Available credit: " +
                                    Money(std::max(0LL, card.creditLimitCents - card.cents)),
                                14);
        if (UIComponents::TextField(Row(panel, 196.0f), "PURCHASE AMOUNT IN DOLLARS",
                                    amount, amountFocused)) {
            ClearFields(); amountFocused = true;
        }
        if (UIComponents::TextField(Row(panel, 255.0f), "FICTIONAL MERCHANT",
                                    merchant, merchantFocused)) {
            ClearFields(); merchantFocused = true;
        }
        long long cents = 0;
        const bool validAmount = ParseCents(amount, cents) &&
                                 cents <= std::max(0LL, card.creditLimitCents - card.cents) &&
                                 card.cardStatus == "Active";
        UIComponents::DrawLabel(panel.x + 26.0f * s, panel.y + 319.0f * s,
                                validAmount ? "This operation affects only fictional training data." :
                                              "Check the amount, available credit, and card status.",
                                12, validAmount ? Color{145, 215, 179, 255} :
                                                  Color{230, 171, 142, 255});
        if (UIComponents::Button(Row(panel, 365.0f), "Review Fictional Purchase",
                                 validAmount && !merchant.empty(),
                                 Color{37, 132, 98, 255})) {
            pendingAction = PendingAction::CardPurchase;
            pendingCardAccountId = card.id;
            pendingCents = cents;
            pendingMessage = merchant;
            confirmationReturnScreen = Screen::CardPurchase;
            screen = Screen::TransferConfirm;
        }
        if (UIComponents::Button(Row(panel, 425.0f), "Cancel", true,
                                 Color{59, 70, 75, 255}))
            screen = Screen::AccountDetails;
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
        screen = Screen::Dashboard;
    }
}

// Confirms the pending transfer or card payment.
void BankUI::DrawTransferConfirm(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        // Show the accounts and purpose for the pending action before it is committed.
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 79.0f * s,
                                "CONFIRM FICTIONAL TRANSACTION", 17,
                                Color{140, 255, 170, 255});
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 116.0f * s,
                                "Amount: " + Money(pendingCents), 20);
        if (pendingAction == PendingAction::Transfer) {
            const Account source = db.account(pendingSourceAccountId);
            const Account destination = db.account(pendingDestinationAccountId);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 157.0f * s,
                                    "From: " + source.nickname + "  #" + source.number, 13);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 185.0f * s,
                                    "To: " + destination.nickname + "  #" + destination.number, 13);
        } else if (pendingAction == PendingAction::CardPayment) {
            const Account source = db.account(pendingSourceAccountId);
            const Account card = db.account(pendingCardAccountId);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 157.0f * s,
                                    "Pay from: " + source.nickname + "  #" + source.number, 13);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 185.0f * s,
                                    "Card: " + card.nickname + "  " + card.maskedCardNumber, 13);
        } else if (pendingAction == PendingAction::CardPurchase) {
            const Account card = db.account(pendingCardAccountId);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 157.0f * s,
                                    "Card: " + card.nickname + "  " + card.maskedCardNumber, 13);
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 185.0f * s,
                                    "Fictional merchant: " + pendingMessage, 13);
        } else {
            screen = Screen::Dashboard;
            return;
        }
        UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 223.0f * s,
                                "Confirming updates the shared SQLite-backed account state once.",
                                12, Color{172, 197, 188, 255});
        if (UIComponents::Button(Row(panel, 278.0f), "Confirm Transaction", true,
                                 Color{37, 132, 98, 255})) {
            if (pendingAction == PendingAction::Transfer)
                db.transfer(userId, pendingSourceAccountId, pendingDestinationAccountId,
                            pendingCents, pendingMessage);
            else if (pendingAction == PendingAction::CardPayment)
                db.payCreditCard(userId, pendingSourceAccountId, pendingCardAccountId,
                                 pendingCents, pendingMessage);
            else
                db.purchaseWithCard(userId, pendingCardAccountId, pendingCents, pendingMessage);
            pendingAction = PendingAction::None;
            pendingSourceAccountId = pendingDestinationAccountId = pendingCardAccountId = 0;
            screen = Screen::Dashboard;
            SetMessage("Transaction completed and balances refreshed from SQLite.", true);
            ClearFields();
        }
        if (UIComponents::Button(Row(panel, 338.0f), "Cancel", true,
                                 Color{59, 70, 75, 255})) {
            pendingAction = PendingAction::None;
            screen = confirmationReturnScreen;
        }
    } catch (const std::exception& e) {
        SetMessage(std::string("Transaction was not completed: ") + e.what(), false);
    }
}

// Changes an account nickname or card lock state.
void BankUI::DrawAccountSettings(Rectangle panel) {
    const float s = ScaleFor(panel);
    try {
        const auto accounts = db.accounts(userId);
        // First choose an account; afterward show only its editable settings.
        if (selectedAccountId == 0) {
            UIComponents::DrawLabel(panel.x + 23.0f * s, panel.y + 77.0f * s,
                                    "SELECT AN ACCOUNT TO MANAGE", 16,
                                    Color{140, 255, 170, 255});
            const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 118.0f * s,
                                       panel.width - 40.0f * s, 390.0f * s};
            const float step = 54.0f * s;
            const int visible = std::max(1, static_cast<int>(listBounds.height / step));
            const int maxScroll = std::max(0, static_cast<int>(accounts.size()) - visible);
            accountChoiceScroll = std::clamp(accountChoiceScroll, 0, maxScroll);
            if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
                if (UIComponents::Wheel() > 0.0f)
                    accountChoiceScroll = std::max(0, accountChoiceScroll - 1);
                else if (UIComponents::Wheel() < 0.0f)
                    accountChoiceScroll = std::min(maxScroll, accountChoiceScroll + 1);
            }
            BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                             static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
            const int end = std::min(static_cast<int>(accounts.size()), accountChoiceScroll + visible);
            for (int index = accountChoiceScroll; index < end; ++index) {
                const Account& account = accounts[static_cast<size_t>(index)];
                const Rectangle row{listBounds.x, listBounds.y +
                                    (index - accountChoiceScroll) * step,
                                    listBounds.width, step - 3.0f * s};
                if (UIComponents::Button(row, account.nickname + "  " + account.type +
                                         "  #" + account.number, true, Color{28, 46, 49, 255})) {
                    selectedAccountId = account.id;
                    accountNickname = account.nickname;
                }
            }
            EndScissorMode();
        } else {
            const Account account = db.account(selectedAccountId);
            if (account.user != userId)
                throw std::runtime_error("The selected account does not belong to this customer.");
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 78.0f * s,
                                    "ACCOUNT SETTINGS", 18,
                                    Color{140, 255, 170, 255});
            UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 112.0f * s,
                                    account.type + "  #" + account.number, 13,
                                    Color{170, 203, 191, 255});
            if (UIComponents::TextField(Row(panel, 160.0f), "ACCOUNT NICKNAME",
                                        accountNickname, accountNicknameFocused)) {
                ClearFields(); accountNicknameFocused = true;
            }
            if (UIComponents::Button(Row(panel, 218.0f), "Save Account Nickname", true,
                                     Color{38, 130, 96, 255})) {
                db.updateAccountNickname(userId, account.id, accountNickname);
                SetMessage("Account nickname updated.", true);
                ClearFields();
            }
            if (account.category == "credit") {
                const bool locked = account.cardStatus == "Locked";
                if (UIComponents::Button(Row(panel, 280.0f),
                                         locked ? "Unlock Fictional Card" : "Lock Fictional Card",
                                         true, locked ? Color{36, 130, 88, 255} :
                                                        Color{144, 71, 58, 255})) {
                    db.setCardLocked(userId, account.id, !locked);
                    SetMessage(locked ? "Fictional card unlocked." : "Fictional card locked.", true);
                }
            }
            if (UIComponents::Button(Row(panel, 342.0f), "Choose Another Account", true,
                                     Color{48, 84, 94, 255})) {
                selectedAccountId = 0;
                accountChoiceScroll = 0;
            }
        }
        if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                                 "Back to dashboard", true, Color{59, 70, 75, 255})) {
            selectedAccountId = 0;
            screen = Screen::Dashboard;
        }
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
}

// Displays filtered paginated transaction history.
void BankUI::DrawHistory(Rectangle panel) {
    const float s = ScaleFor(panel);
    UIComponents::DrawLabel(panel.x + 24.0f * s, panel.y + 76.0f * s,
                            historyAccountId > 0 ? "ACCOUNT TRANSACTION ACTIVITY" :
                                                   "TRANSACTION ACTIVITY",
                            18, Color{140, 255, 170, 255});
    try {
        const Rectangle listBounds{panel.x + 20.0f * s, panel.y + 117.0f * s,
                                   panel.width - 40.0f * s, 450.0f * s};
        if (CheckCollisionPointRec(UIComponents::Pointer(), listBounds)) {
            if (UIComponents::Wheel() > 0.0f)
                historyOffset = std::max(0, historyOffset - 3);
            else if (UIComponents::Wheel() < 0.0f)
                historyOffset += 3;
        }
        const auto rows = db.transactions(userId, 8, historyOffset, historyAccountId);
        if (rows.empty()) {
            UIComponents::DrawLabel(listBounds.x + 10.0f * s, listBounds.y + 10.0f * s,
                                    "No transaction activity recorded.", 14,
                                    Color{158, 176, 183, 255});
        } else {
            BeginScissorMode(static_cast<int>(listBounds.x), static_cast<int>(listBounds.y),
                             static_cast<int>(listBounds.width), static_cast<int>(listBounds.height));
            for (size_t index = 0; index < rows.size(); ++index) {
                const auto& item = rows[index];
                const float y = listBounds.y + index * 54.0f * s;
                const std::string flow = item.kind == "CARD_PURCHASE" ? "CARD PURCHASE" :
                    item.kind == "CARD_PAYMENT" ? "CARD PAYMENT" : "TRANSFER";
                const std::string parties =
                    (item.fromAccountNumber.empty() ? "Fictional merchant" :
                        "#" + item.fromAccountNumber) + " -> " +
                    (item.toAccountNumber.empty() ? item.message :
                        "#" + item.toAccountNumber);
                UIComponents::DrawLabel(listBounds.x + 8.0f * s, y + 4.0f * s,
                                        flow + "  " + Money(item.amountCents), 13,
                                        item.kind == "CARD_PURCHASE" ?
                                            Color{233, 182, 129, 255} :
                                            Color{134, 223, 177, 255});
                UIComponents::DrawLabel(listBounds.x + 8.0f * s, y + 24.0f * s,
                                        parties, 10, Color{173, 193, 190, 255});
                UIComponents::DrawLabel(listBounds.x + 8.0f * s, y + 40.0f * s,
                                        item.timestamp, 9, Color{142, 164, 170, 255});
            }
            EndScissorMode();
        }
    } catch (const std::exception& e) {
        SetMessage(e.what(), false);
    }
    if (UIComponents::Button(Row(panel, panel.height / s - 98.0f, 36.0f),
                             "Back to dashboard", true, Color{50, 93, 99, 255}))
        screen = Screen::Dashboard;
}
