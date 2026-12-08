// Declares training screens and the state they share.
#pragma once

#include "Database.h"
#ifdef __EMSCRIPTEN__
#include "web/BrowserChecks.h"
#else
#include "PentestTerminal.h"
#endif
#include "raylib.h"
#include <string>
#include <vector>

// Manages local training screens and their interaction with the terminal.
class HackerUI {
public:
    // Initializes the training UI and its pentest terminal.
#ifdef __EMSCRIPTEN__
    explicit HackerUI(Database& database);
#else
    HackerUI(Database& database, ApiServer& apiServer);
#endif
    // Dispatches authorization, guided, manual, and event views.
    void Draw(Rectangle panel);
    // Ends authorization and returns to the training chooser.
    void ResetAuthorization();

private:
    // Selects guided or manual training.
    enum class Mode { Choose, Guided, Manual };
    // Selects a guided training screen.
    enum class GuidedScreen { Customers, Options, Information, MoneyModification };
    // Selects the information shown in guided training.
    enum class GuidedInfo { AccountBalances, CredentialSecurity, Transactions, SecurityLogs };

    // Draws training authorization.
    void DrawAuthorization(Rectangle panel);
    // Dispatches guided or manual workspace views.
    void DrawWorkspace(Rectangle panel);
    // Dispatches the guided training sub-screens.
    void DrawGuided(Rectangle panel);
    // Lists fictional customers for guided selection.
    void DrawGuidedCustomers(Rectangle panel);
    // Lists guided operations for the selected customer.
    void DrawGuidedOptions(Rectangle panel);
    // Displays selected account, credential, or activity information.
    void DrawGuidedInformation(Rectangle panel);
    // Draws the add/remove fictional-money workflow.
    void DrawMoneyModification(Rectangle panel);
    // Shows evidence for a training modification or restore.
    void DrawEventDetails(Rectangle panel);
    // Draws fixed-target security tools and reports.
    void DrawPentestTools(Rectangle panel);
    // Executes a documented manual training command.
    void ExecuteCommand(const std::string& command);
    // Lists registered fictional customers.
    void DiscoverCustomers();
    // Displays one selected customer's records.
    void InspectCustomer();
    // Displays recent transaction activity.
    void ShowTransactions();
    // Displays recent security-log entries.
    void ShowSecurityLogs();
    // Applies a fictional balance change and captures evidence.
    void SimulateBalanceChange(bool increase);
    // Restores the latest training change, optionally for the selected customer.
    void RestoreLastSimulation(bool selectedCustomerOnly = false);
    // Adds timestamped terminal output with bounded history.
    void AddOutput(const std::string& text);
    // Persists and records a training event.
    void RecordEvent(const std::string& event);
    // Parses the entered dollar amount into cents.
    long long ReadAmount() const;

    Database& db;
#ifdef __EMSCRIPTEN__
    BrowserChecks terminal;
#else
    PentestTerminal terminal;
#endif
    bool authorized = false;
    Mode mode = Mode::Choose;
    GuidedScreen guidedScreen = GuidedScreen::Customers;
    GuidedInfo guidedInfo = GuidedInfo::AccountBalances;
    std::string selectedUsername;
    std::string accountType = "Chequing";
    int selectedCustomerId = 0;
    int selectedTrainingAccountId = 0;
    std::string amount = "50.00";
    std::string command;
    bool userFocused = false;
    bool amountFocused = false;
    bool commandFocused = false;
    int outputScroll = 0;
    bool scanning = false;
    bool showEventDetails = false;
    bool showPentestTools = false;
    bool moneyIncrease = true;
    int customerListScroll = 0;
    int trainingAccountScroll = 0;
    int guidedInfoScroll = 0;
    double scanStartedAt = 0.0;
    std::vector<std::string> output;
    std::vector<double> outputTimes;
    std::string message;
    bool messageSuccess = true;
    std::string lastEventAttack;
    std::string lastEventCustomer;
    std::string lastEventCustomerId;
    std::string lastEventUsername;
    std::string lastEventAccountNumber;
    std::string lastEventAccountType;
    std::string lastEventPrevious;
    std::string lastEventAmount;
    std::string lastEventModified;
    std::string lastEventResult;
    std::string lastEventTimestamp;
    std::string lastSecurityEvidence;
};
