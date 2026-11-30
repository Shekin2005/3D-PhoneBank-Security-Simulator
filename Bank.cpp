// Implements the console banking menus and customer session actions.
#include "Bank.h"
#include "Input.h"

#include <exception>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

// Filters the account list to active, non-credit destinations.
std::vector<Account> SelectableDepositAccounts(const std::vector<Account>& accounts) {
    std::vector<Account> selectable;
    for (const Account& account : accounts) {
        if (account.category != "credit" && account.status == "Active")
            selectable.push_back(account);
    }
    return selectable;
}

// Prompts for a one-based account selection and returns its database ID.
int SelectAccount(const std::vector<Account>& accounts, const std::string& prompt) {
    if (accounts.empty())
        throw std::runtime_error("No eligible accounts are available.");
    const long long selection = number(ask(prompt));
    if (selection < 1 || static_cast<size_t>(selection) > accounts.size())
        throw std::runtime_error("Select a valid account number from the list.");
    return accounts[static_cast<size_t>(selection - 1)].id;
}

}

// Runs console registration and login before opening a customer session.
void Bank::run() {
    while (true) {
        const auto choice = ask(
            "\n=== BANK APP ===\n1 Create account\n2 Login\n3 Back\nSelect: ");
        if (choice == "3")
            return;
        if (choice == "1") {
            const auto name = ask("Fictional full name: ");
            const auto username = ask("Username: ");
            const auto password = ask("Fictional password (4+ characters): ");
            try {
                if (db.registerUser(name, username, password))
                    std::cout << "Account created.\n";
                else
                    std::cout << "Registration failed (invalid or duplicate).\n";
            } catch (const std::exception& e) {
                std::cout << "Registration failed: " << e.what() << '\n';
            }
        } else if (choice == "2") {
            const auto username = ask("Username: ");
            const auto password = ask("Password: ");
            const int userId = db.login(username, password);
            if (userId)
                session(userId);
            else
                std::cout << "Login failed.\n";
        }
    }
}

// Runs a logged-in customer's transfer and activity menu.
void Bank::session(int userId) {
    while (true) {
        const auto allAccounts = db.accounts(userId);
        const auto depositAccounts = SelectableDepositAccounts(allAccounts);

        std::cout << "\n=== CYBER BANK ===\n";
        for (const Account& account : allAccounts) {
            std::cout << account.type << " #" << account.number << " ("
                      << account.nickname << ") " << money(account.cents)
                      << " [" << account.status << "]";
            if (account.category == "credit") {
                std::cout << " | Available "
                          << money(account.creditLimitCents - account.cents)
                          << " | Due " << money(account.statementBalanceCents);
            }
            std::cout << '\n';
        }
        const auto choice = ask(
            "1 Transfer between my accounts\n"
            "2 Transfer to saved recipient\n"
            "3 Activity\n"
            "4 Logout\nSelect: ");
        if (choice == "4")
            return;

        try {
            if (choice == "1") {
                for (size_t i = 0; i < depositAccounts.size(); ++i)
                    std::cout << i + 1 << ") " << depositAccounts[i].type << " #"
                              << depositAccounts[i].number << " "
                              << money(depositAccounts[i].cents) << '\n';
                const int source = SelectAccount(depositAccounts, "Source account: ");
                const int destination = SelectAccount(depositAccounts, "Destination account: ");
                const long long cents = number(ask("Amount in cents (50000 = $500): "));
                db.transfer(userId, source, destination, cents);
                std::cout << "Transfer successful.\n";
            } else if (choice == "2") {
                const auto savedRecipients = db.recipients(userId);
                if (savedRecipients.empty()) {
                    std::cout << "No saved recipients. Add one in the Bank App first.\n";
                    continue;
                }
                for (size_t i = 0; i < savedRecipients.size(); ++i) {
                    std::cout << i + 1 << ") " << savedRecipients[i].nickname << " | "
                              << savedRecipients[i].customerName << " (@"
                              << savedRecipients[i].username << ") | "
                              << savedRecipients[i].accountName << " #"
                              << savedRecipients[i].accountNumber << '\n';
                }
                const long long selection = number(ask("Recipient: "));
                if (selection < 1 || static_cast<size_t>(selection) > savedRecipients.size())
                    throw std::runtime_error("Select a valid saved recipient.");
                for (size_t i = 0; i < depositAccounts.size(); ++i)
                    std::cout << i + 1 << ") " << depositAccounts[i].type << " #"
                              << depositAccounts[i].number << " "
                              << money(depositAccounts[i].cents) << '\n';
                const int source = SelectAccount(depositAccounts, "Source account: ");
                const long long cents = number(ask("Amount in cents (50000 = $500): "));
                const SavedRecipient& recipient =
                    savedRecipients[static_cast<size_t>(selection - 1)];
                db.transfer(userId, source, recipient.accountId, cents);
                std::cout << "Transfer successful.\n";
            } else if (choice == "3") {
                const auto activity = db.transactions(userId, 100);
                if (activity.empty()) {
                    std::cout << "No activity yet.\n";
                    continue;
                }
                for (const TransactionActivity& item : activity) {
                    std::cout << item.timestamp << " | " << item.kind << " | #"
                              << item.fromAccountNumber << " -> #"
                              << item.toAccountNumber << " | "
                              << money(item.amountCents);
                    if (!item.message.empty())
                        std::cout << " | " << item.message;
                    std::cout << '\n';
                }
            }
        } catch (const std::exception& e) {
            std::cout << e.what() << '\n';
        }
    }
}
