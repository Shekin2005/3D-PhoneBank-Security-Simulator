// Declares the phone banking screens and their state.
#pragma once

#include "Database.h"
#include "raylib.h"
#include <string>

// Manages phone banking screens and the user input needed by each screen.
class BankUI {
public:
    // Initializes the bank UI state with a database connection.
    explicit BankUI(Database& database);
    // Dispatches the current screen and draws it inside a panel.
    void Draw(Rectangle panel);
    // Returns the UI to the phone home screen.
    void GoHome();

private:
    // Lists the phone banking screens.
    enum class Screen {
        Lock, Pin, Home, Login, Register, Dashboard, AccountDetails, OpenAccount,
        AccountReview, TransferMenu, InternalTransfer, RecipientTransfer,
        ManageRecipients, AddRecipient, EditRecipient, RemoveRecipientConfirm,
        PayCard, CardPurchase, TransferConfirm, AccountSettings, History
    };
    // Identifies the action awaiting confirmation.
    enum class PendingAction { None, Transfer, CardPayment, CardPurchase };

    // Draws the phone lock state.
    void DrawLock(Rectangle panel);
    // Draws PIN entry and unlock progress.
    void DrawPin(Rectangle panel);
    // Draws the phone home state.
    void DrawHome(Rectangle panel);
    // Draws customer sign-in controls.
    void DrawLogin(Rectangle panel);
    // Draws fictional customer registration.
    void DrawRegistration(Rectangle panel);
    // Draws accounts and the main dashboard actions.
    void DrawDashboard(Rectangle panel);
    // Draws details and recent activity for one account.
    void DrawAccountDetails(Rectangle panel);
    // Draws available account products.
    void DrawOpenAccount(Rectangle panel);
    // Reviews and confirms an account opening.
    void DrawAccountReview(Rectangle panel);
    // Draws the transfer action menu.
    void DrawTransferMenu(Rectangle panel);
    // Draws a transfer between owned accounts.
    void DrawInternalTransfer(Rectangle panel);
    // Draws a transfer to a saved recipient.
    void DrawRecipientTransfer(Rectangle panel);
    // Lists and manages saved recipients.
    void DrawManageRecipients(Rectangle panel);
    // Searches for and adds a recipient.
    void DrawAddRecipient(Rectangle panel);
    // Edits a saved recipient nickname.
    void DrawEditRecipient(Rectangle panel);
    // Confirms recipient removal.
    void DrawRemoveRecipientConfirm(Rectangle panel);
    // Draws the credit-card payment form.
    void DrawPayCard(Rectangle panel);
    // Draws the fictional card-purchase form.
    void DrawCardPurchase(Rectangle panel);
    // Reviews and confirms a pending transfer or payment.
    void DrawTransferConfirm(Rectangle panel);
    // Edits account nicknames or card lock state.
    void DrawAccountSettings(Rectangle panel);
    // Draws paginated transaction history.
    void DrawHistory(Rectangle panel);
    // Stores a status message and success indicator.
    void SetMessage(const std::string& text, bool success);
    // Clears transient field-focus state.
    void ClearFields();
    // Starts the short phone-unlock animation.
    void BeginUnlock();

    Database& db;
    Screen screen = Screen::Lock;
    int userId = 0;
    std::string username;
    std::string pin;
    std::string loginName;
    std::string loginPassword;
    std::string fullName;
    std::string newUsername;
    std::string newPassword;
    std::string recipient;
    std::string recipientNickname;
    std::string amount = "25.00";
    std::string accountNickname;
    std::string selectedProductCode;
    std::string transferMessage;
    std::string merchant = "Fictional purchase";
    std::string pendingMessage;
    bool pinFocused = false;
    bool loginNameFocused = false;
    bool loginPasswordFocused = false;
    bool fullNameFocused = false;
    bool newUsernameFocused = false;
    bool newPasswordFocused = false;
    bool recipientFocused = false;
    bool recipientNicknameFocused = false;
    bool amountFocused = false;
    bool accountNicknameFocused = false;
    bool transferMessageFocused = false;
    bool merchantFocused = false;
    int selectedAccountId = 0;
    int selectedProductIndex = -1;
    int selectedTermMonths = 3;
    int selectedRecipientId = 0;
    int selectedRecipientAccountId = 0;
    int selectedRecipientCandidateId = 0;
    int sourceAccountId = 0;
    int destinationAccountId = 0;
    int selectedCardAccountId = 0;
    int dashboardScroll = 0;
    int productScroll = 0;
    int accountChoiceScroll = 0;
    int recipientScroll = 0;
    int historyOffset = 0;
    int historyAccountId = 0;
    int pendingSourceAccountId = 0;
    int pendingDestinationAccountId = 0;
    int pendingCardAccountId = 0;
    long long pendingCents = 0;
    PendingAction pendingAction = PendingAction::None;
    Screen confirmationReturnScreen = Screen::Dashboard;
    bool termsAccepted = false;
    bool recipientCandidatesLoaded = false;
    bool selectingDestination = false;
    bool unlocking = false;
    double unlockStartedAt = 0.0;
    float transitionFade = 0.0f;
    Screen lastRenderedScreen = Screen::Lock;
    std::string message;
    bool messageSuccess = false;
};
