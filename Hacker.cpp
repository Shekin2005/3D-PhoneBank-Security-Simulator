// Implements the console training menu and its guided data views.
#include "Hacker.h"
#include "Input.h"

#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// Parses a dollar string into positive cents with two-decimal precision.
long long ParseDollars(const std::string& value) {
    if (value.empty())
        throw std::runtime_error("Enter an amount in dollars.");
    const size_t dot = value.find('.');
    if (dot != std::string::npos && value.find('.', dot + 1) != std::string::npos)
        throw std::runtime_error("Use one decimal point at most.");
    const std::string wholeText = dot == std::string::npos ? value : value.substr(0, dot);
    const std::string fraction = dot == std::string::npos ? "" : value.substr(dot + 1);
    if (wholeText.empty() || fraction.size() > 2 ||
        (dot != std::string::npos && fraction.empty()))
        throw std::runtime_error("Enter a positive dollar amount with up to two decimals.");
    for (char ch : wholeText)
        if (ch < '0' || ch > '9')
            throw std::runtime_error("Amount must be numeric.");
    for (char ch : fraction)
        if (ch < '0' || ch > '9')
            throw std::runtime_error("Amount must be numeric.");
    const long long dollars = number(wholeText);
    const long long cents = fraction.empty() ? 0 :
        number(fraction) * (fraction.size() == 1 ? 10 : 1);
    if (dollars > (1000000000LL - cents) / 100)
        throw std::runtime_error("Amount must not exceed $10,000,000.00.");
    const long long amount = dollars * 100 + cents;
    if (amount <= 0)
        throw std::runtime_error("Amount must be greater than zero.");
    return amount;
}

// Prints selected customer accounts and credit-card availability.
void PrintAccounts(Database& database, int userId) {
    const auto accounts = database.accounts(userId);
    if (accounts.empty()) {
        std::cout << "No accounts are registered for this customer.\n";
        return;
    }
    for (const Account& account : accounts) {
        std::cout << account.type << " #" << account.number << " | "
                  << account.nickname << " | " << money(account.cents)
                  << " | " << account.status;
        if (account.category == "credit")
            std::cout << " | Available "
                      << money(std::max(0LL, account.creditLimitCents - account.cents))
                      << " | Statement " << money(account.statementBalanceCents);
        std::cout << '\n';
    }
}

// Prints the before/after details of a training modification.
void PrintChange(const TrainingChange& change) {
    std::cout << "Customer: " << change.customerName << " (ID " << change.userId
              << ", @" << change.username << ")\n"
              << "Account: " << change.accountType << " #" << change.accountNumber << '\n'
              << "Modification: " << change.modificationType << '\n'
              << "Original balance: " << money(change.oldBalanceCents) << '\n'
              << "Amount: " << money(change.amountCents) << '\n'
              << "Updated balance: " << money(change.newBalanceCents) << '\n'
              << "Date and time: " << change.timestamp << " UTC\n"
              << "Result: SUCCESS\n";
}

}

// Runs the authorized console customer and balance-training workflow.
void Hacker::run() {
    if (ask("Fictional accounts only. Type TRAINING to authorize this local exercise: ") !=
        "TRAINING")
        return;

    while (true) {
        const Rows customers = db.query("SELECT id,name,username FROM users ORDER BY id");
        if (customers.empty()) {
            std::cout << "No registered fictional customers. Register in the Bank App first.\n";
            return;
        }
        std::cout << "\n=== REGISTERED FICTIONAL CUSTOMERS ===\n";
        for (const auto& customer : customers)
            std::cout << "ID " << customer[0] << " | " << customer[1]
                      << " | @" << customer[2] << '\n';
        const std::string selection = ask("Select customer ID (0 to exit training): ");
        int selectedUserId = 0;
        try {
            selectedUserId = static_cast<int>(number(selection));
        } catch (const std::exception& e) {
            std::cout << e.what() << '\n';
            continue;
        }
        if (selectedUserId == 0)
            return;
        const auto selected = db.query(
            "SELECT id,name,username FROM users WHERE id=?",
            {std::to_string(selectedUserId)});
        if (selected.empty()) {
            std::cout << "Choose a registered customer ID from the list.\n";
            continue;
        }
        const std::string customerName = selected[0][1];
        const std::string username = selected[0][2];

        while (true) {
            std::cout << "\n=== CUSTOMER TRAINING OPTIONS ===\n"
                      << customerName << " (ID " << selectedUserId
                      << ", @" << username << ")\n"
                      << "1 Account numbers and balances\n"
                      << "2 Credential security\n"
                      << "3 Add fictional money\n"
                      << "4 Remove fictional money\n"
                      << "5 Transaction history\n"
                      << "6 Security logs\n"
                      << "7 Restore last modification\n"
                      << "8 Select another customer\n"
                      << "9 Back\n";
            const std::string choice = ask("Select: ");
            if (choice == "9")
                return;
            if (choice == "8")
                break;

            try {
                if (choice == "1") {
                    PrintAccounts(db, selectedUserId);
                } else if (choice == "2") {
                    std::cout << "Customer ID: " << selectedUserId << '\n'
                              << "Full name: " << customerName << '\n'
                              << "Username: @" << username << '\n'
                              << "Password protection: PBKDF2-HMAC-SHA256 with a unique salt.\n"
                              << "Plaintext passwords are not stored or displayed.\n";
                } else if (choice == "3" || choice == "4") {
                    const auto allAccounts = db.accounts(selectedUserId);
                    std::vector<Account> eligible;
                    for (const Account& account : allAccounts) {
                        if ((account.category == "chequing" || account.category == "savings") &&
                            account.status == "Active")
                            eligible.push_back(account);
                    }
                    if (eligible.empty())
                        throw std::runtime_error("No active chequing or savings accounts are available.");
                    for (size_t i = 0; i < eligible.size(); ++i)
                        std::cout << i + 1 << ") " << eligible[i].type << " #"
                                  << eligible[i].number << " | "
                                  << money(eligible[i].cents) << '\n';
                    const long long accountSelection = number(ask("Account: "));
                    if (accountSelection < 1 ||
                        static_cast<size_t>(accountSelection) > eligible.size())
                        throw std::runtime_error("Select a valid account.");
                    const Account& account = eligible[static_cast<size_t>(accountSelection - 1)];
                    std::cout << "Customer: " << customerName << " (@" << username << ")\n"
                              << "Account: " << account.type << " #" << account.number << '\n'
                              << "Current balance: " << money(account.cents) << '\n';
                    const long long amount = ParseDollars(ask("Amount in dollars: "));
                    const bool add = choice == "3";
                    if (add && account.cents >
                                   std::numeric_limits<long long>::max() - amount)
                        throw std::runtime_error("Balance limit reached.");
                    const long long updated = add ? account.cents + amount :
                                                      account.cents - amount;
                    if (updated < 0)
                        throw std::runtime_error("Amount exceeds the current balance.");
                    std::cout << "Preview: " << money(account.cents) << " -> "
                              << money(updated) << '\n';
                    if (ask("Type CONFIRM to apply this authorized training change: ") !=
                        "CONFIRM") {
                        std::cout << "Modification cancelled.\n";
                        continue;
                    }
                    PrintChange(db.applyTrainingBalanceChange(
                        selectedUserId, account.id, amount, add));
                } else if (choice == "5") {
                    const auto activity = db.transactions(selectedUserId, 500);
                    if (activity.empty())
                        std::cout << "No transaction history is recorded.\n";
                    for (const TransactionActivity& item : activity)
                        std::cout << item.timestamp << " | " << item.kind << " | #"
                                  << item.fromAccountNumber << " -> #"
                                  << item.toAccountNumber << " | "
                                  << money(item.amountCents)
                                  << (item.message.empty() ? "" : " | " + item.message)
                                  << '\n';
                } else if (choice == "6") {
                    const auto logs = db.query(
                        "SELECT stamp,action FROM security_logs WHERE user_id=? "
                        "ORDER BY id DESC", {std::to_string(selectedUserId)});
                    if (logs.empty())
                        std::cout << "No security logs are recorded for this customer.\n";
                    for (const auto& log : logs)
                        std::cout << log[0] << " UTC | " << log[1] << '\n';
                } else if (choice == "7") {
                    PrintChange(db.restoreLastTrainingChange(selectedUserId));
                } else {
                    std::cout << "Invalid option.\n";
                }
            } catch (const std::exception& e) {
                std::cout << "Operation failed: " << e.what() << '\n';
            }
        }
    }
}
