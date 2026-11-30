// Declares the SQLite database interface and banking operations.
#pragma once
#include <sqlite3.h>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include "Account.h"
#include "Transaction.h"
// Stores query results as rows of text values.
using Rows=std::vector<std::vector<std::string>>;
// Owns the SQLite connection and provides the application's data operations.
class Database {
    sqlite3* db = nullptr;
    mutable std::recursive_mutex dbMutex;
    std::filesystem::path databasePath;

    // Inserts a product-specific account and creates credit-card details when required.
    int insertAccount(int userId, const std::string& productCode,
                      const std::string& nickname, int termMonths,
                      long long openingBalanceCents);
    // Upgrades an older on-disk schema to the current multi-account layout.
    void migrate();
public:
    // Opens the database in the configured application data directory.
    Database();
    // Opens and initializes the database under a caller-selected directory.
    explicit Database(const std::filesystem::path& dataDirectory);
    // Releases the SQLite connection.
    ~Database();
    Database(const Database&) = delete;
    // Runs a parameterized read query and returns text rows.
    Rows query(const std::string&, const std::vector<std::string>& = {});
    // Executes SQLite SQL that does not return rows.
    void exec(const std::string&);
    // Serializes an operation with the database mutex.
    void synchronize(const std::function<void()>& operation);
    // Runs an operation in an immediate SQLite transaction with rollback on failure.
    void transaction(const std::function<void()>& operation);
    // Registers a fictional customer and creates their default accounts.
    bool registerUser(std::string, std::string, std::string);
    // Verifies credentials and returns the matching user ID, or zero.
    int login(std::string, std::string);
    // Lists all accounts owned by a customer.
    std::vector<Account> accounts(int);
    // Loads one account with product and credit-card details.
    Account account(int accountId);
    // Lists configured account products.
    std::vector<AccountProduct> accountProducts();
    // Opens an account of the requested product for a customer.
    Account createAccount(int userId, const std::string& productCode,
                          const std::string& nickname, int termMonths = 0);
    // Changes an owned account's nickname.
    void updateAccountNickname(int userId, int accountId, const std::string& nickname);
    // Finds other active deposit accounts matching an account number or username.
    std::vector<RecipientAccount> recipientCandidates(int ownerUserId,
                                                       const std::string& search);
    // Lists a customer's saved recipient contacts.
    std::vector<SavedRecipient> recipients(int ownerUserId);
    // Saves an external deposit account as a recipient.
    int addRecipient(int ownerUserId, int destinationAccountId,
                     const std::string& nickname);
    // Renames an owned saved recipient.
    void updateRecipientNickname(int ownerUserId, int recipientId,
                                 const std::string& nickname);
    // Removes an owned saved recipient.
    void removeRecipient(int ownerUserId, int recipientId);
    // Retrieves paginated activity, optionally restricted to one account.
    std::vector<TransactionActivity> transactions(int userId, int limit = 100,
                                                   int offset = 0,
                                                   int accountId = 0);
    // Applies and records an authorized deposit-account balance adjustment.
    TrainingChange applyTrainingBalanceChange(int userId, int accountId,
                                             long long amountCents, bool add);
    // Restores the latest un-restored training adjustment for one customer or globally.
    TrainingChange restoreLastTrainingChange(int userId = 0);
    // Transfers funds without a transaction message.
    void transfer(int, int, int, long long);
    // Transfers funds between authorized deposit accounts and records an optional message.
    void transfer(int user, int from, int to, long long cents,
                  const std::string& message);
    // Records a fictional card purchase and updates its balance and statement.
    void purchaseWithCard(int userId, int cardAccountId, long long cents,
                          const std::string& merchant);
    // Pays an owned credit card from an owned deposit account.
    void payCreditCard(int userId, int sourceAccountId, int cardAccountId,
                       long long cents, const std::string& message = {});
    // Locks or unlocks an owned fictional credit card.
    void setCardLocked(int userId, int cardAccountId, bool locked);
    // Derives a fixed-length password hash using a salt.
    static std::string hash(const std::string&, const std::string&);
};
