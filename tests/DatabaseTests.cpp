// Tests database migration, account operations, and persistence in isolation.
#include "Database.h"

#include <sqlite3.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

namespace {

// Throws when a focused database test precondition fails.
void Require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error(message);
}

// Throws unless the supplied operation raises an exception.
void ExpectFailure(const std::function<void()>& operation, const std::string& message) {
    bool failed = false;
    try {
        operation();
    } catch (const std::exception&) {
        failed = true;
    }
    Require(failed, message);
}

// Creates an isolated legacy database fixture for migration testing.
void CreateLegacyDatabase(const std::filesystem::path& path) {
    sqlite3* db = nullptr;
    if (sqlite3_open(path.string().c_str(), &db) != SQLITE_OK)
        throw std::runtime_error("Unable to create isolated legacy database.");
    const std::string passwordHash = Database::hash("legacy-pass", "test-salt");
    const std::string seed =
        "PRAGMA foreign_keys=ON;"
        "CREATE TABLE users(id INTEGER PRIMARY KEY,name TEXT NOT NULL,"
        "username TEXT UNIQUE NOT NULL,salt TEXT NOT NULL,password_hash TEXT NOT NULL);"
        "CREATE TABLE accounts(id INTEGER PRIMARY KEY,user_id INTEGER NOT NULL REFERENCES users(id),"
        "type TEXT NOT NULL CHECK(type IN ('Chequing','Savings')),"
        "balance INTEGER NOT NULL CHECK(balance>=0),UNIQUE(user_id,type));"
        "CREATE TABLE transactions(id INTEGER PRIMARY KEY,sender INTEGER REFERENCES accounts(id),"
        "receiver INTEGER REFERENCES accounts(id),amount INTEGER CHECK(amount>0),"
        "stamp TEXT DEFAULT CURRENT_TIMESTAMP);"
        "CREATE TABLE security_logs(id INTEGER PRIMARY KEY,action TEXT,"
        "stamp TEXT DEFAULT CURRENT_TIMESTAMP);"
        "CREATE TABLE training_changes(id INTEGER PRIMARY KEY,"
        "account_id INTEGER NOT NULL REFERENCES accounts(id),old_balance INTEGER NOT NULL,"
        "new_balance INTEGER NOT NULL,restored INTEGER NOT NULL DEFAULT 0);"
        "INSERT INTO users VALUES(1,'Legacy Customer','legacy','test-salt','" +
        passwordHash + "');"
        "INSERT INTO accounts VALUES(17,1,'Chequing',500100);"
        "INSERT INTO accounts VALUES(18,1,'Savings',1000000);"
        "INSERT INTO transactions VALUES(1,17,18,100,'2024-01-01 00:00:00');"
        "INSERT INTO security_logs VALUES(1,'legacy security record','2024-01-01 00:00:00');"
        "INSERT INTO training_changes VALUES(1,17,500000,500100,0);";
    char* error = nullptr;
    const int result = sqlite3_exec(db, seed.c_str(), nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string reason = error ? error : sqlite3_errmsg(db);
        sqlite3_free(error);
        sqlite3_close(db);
        throw std::runtime_error("Unable to seed isolated legacy database: " + reason);
    }
    sqlite3_close(db);
}

} // namespace

// Runs isolated migration, account, transfer, and persistence flows.
int main(int argc, char** argv) {
    std::filesystem::path testDirectory;
    try {
        // Build an isolated legacy database and let Database migrate it on open.
        Require(argc == 2, "Pass the source directory containing schema.sql.");
        const auto token = std::chrono::steady_clock::now().time_since_epoch().count();
        testDirectory = std::filesystem::temp_directory_path() /
                       ("phonebank-db-test-" + std::to_string(token));
        std::filesystem::create_directories(testDirectory);
        std::filesystem::copy_file(
            std::filesystem::path(argv[1]) / "schema.sql",
            testDirectory / "schema.sql");

        const auto freshDirectory = testDirectory / "fresh-install";
        std::filesystem::create_directories(freshDirectory);
        std::filesystem::copy_file(
            std::filesystem::path(argv[1]) / "schema.sql",
            freshDirectory / "schema.sql");
        {
            Database freshInstall(freshDirectory);
            Require(std::filesystem::is_regular_file(freshDirectory / "bank.db"),
                    "A fresh install did not create its local database.");
            Require(freshInstall.query("SELECT COUNT(*) FROM users")[0][0] == "0",
                    "A fresh install unexpectedly contains customer records.");
            Require(freshInstall.accountProducts().size() == 8,
                    "A fresh install did not load the configured account products.");
            Require(freshInstall.registerUser(
                        "Fresh Install Test", "fresh-install-test", "Secret#907"),
                    "A customer could not register in a fresh-install database.");
        }
        {
            Database reopenedFreshInstall(freshDirectory);
            const int freshUserId =
                reopenedFreshInstall.login("fresh-install-test", "Secret#907");
            Require(freshUserId > 0 &&
                    reopenedFreshInstall.accounts(freshUserId).size() == 2,
                    "Fresh-install customer data did not persist after reopening.");
        }

        CreateLegacyDatabase(testDirectory / "bank.db");

        int newUserId = 0;
        int regularSavingsId = 0;
        int recipientCardId = 0;
        std::string newUsername = "multi-account-test";
        {
            Database database(testDirectory);
            Require(database.login("legacy", "legacy-pass") == 1,
                    "Legacy customer login did not survive migration.");
            const auto legacyAccounts = database.accounts(1);
            Require(legacyAccounts.size() == 2,
                    "Migration did not preserve the legacy customer's two accounts.");
            Require(legacyAccounts[0].number == "100017" ||
                    legacyAccounts[1].number == "100017",
                    "Migration did not preserve the existing account number.");
            Require(legacyAccounts[0].cents == 500100 ||
                    legacyAccounts[1].cents == 500100,
                    "Migration did not preserve the existing account balance.");
            Require(database.query("SELECT COUNT(*) FROM transactions")[0][0] == "1",
                    "Migration did not preserve transaction history.");
            Require(database.query("SELECT COUNT(*) FROM security_logs")[0][0] == "1",
                    "Migration did not preserve security history.");
            Require(database.query("SELECT COUNT(*) FROM training_changes")[0][0] == "1",
                    "Migration did not preserve training history.");
            Require(database.query("SELECT amount FROM training_changes WHERE id=1")[0][0] == "100",
                    "Migration did not preserve the training adjustment amount.");
            Require(database.accountProducts().size() == 8,
                    "Expected the eight configured account products.");
            Require(database.registerUser("Multi Account Test", newUsername, "Secret#907"),
                    "New customer registration failed.");
            newUserId = database.login(newUsername, "Secret#907");
            Require(newUserId > 0, "New customer could not log in.");
            Require(database.login("MULTI-ACCOUNT-TEST", "Secret#907") == newUserId,
                    "Login should match registered usernames without case sensitivity.");
            Require(database.login("MULTI-ACCOUNT-TEST", "wrong-password") == 0,
                    "Case-insensitive username matching must still enforce password verification.");
            const auto defaultAccounts = database.accounts(newUserId);
            Require(defaultAccounts.size() == 2,
                    "New registration did not create its two original accounts.");
            Require(defaultAccounts[0].cents == 500000 ||
                    defaultAccounts[1].cents == 500000,
                    "The original chequing opening balance changed.");
            Require(!database.registerUser("Duplicate", "MULTI-ACCOUNT-TEST", "Another#907"),
                    "Case-insensitive duplicate username registration was accepted.");
            Require(database.query(
                        "SELECT COUNT(*) FROM users WHERE username=?", {newUsername})[0][0] == "1",
                    "Duplicate registration changed persisted users.");

            // Open every configured product and verify its account-specific terms.
            const Account highSavings = database.createAccount(
                newUserId, "high_interest_savings", "Rainy Day", 0);
            regularSavingsId = highSavings.id;
            const Account secondSavings = database.createAccount(
                newUserId, "regular_savings", "Travel Fund", 0);
            const Account studentChequing = database.createAccount(
                newUserId, "student_chequing", "Student", 0);
            const Account standardCard = database.createAccount(
                newUserId, "mastercard_standard", "Training Card", 0);
            const Account goldCard = database.createAccount(
                newUserId, "mastercard_gold", "Gold Training Card", 0);
            const Account platinumCard = database.createAccount(
                newUserId, "mastercard_platinum", "Platinum Training Card", 0);
            const Account fixedDeposit = database.createAccount(
                newUserId, "fixed_deposit", "Three Month Deposit", 3);
            Require(highSavings.cents == 0 && secondSavings.cents == 0 &&
                    studentChequing.cents == 0 && standardCard.cents == 0 &&
                    goldCard.cents == 0 && platinumCard.cents == 0 &&
                    fixedDeposit.cents == 0,
                    "Additional accounts must open without free funds or card debt.");
            Require(fixedDeposit.termMonths == 3 && !fixedDeposit.maturesAt.empty(),
                    "Fixed-deposit term or maturity was not stored.");
            Require(standardCard.creditLimitCents == 200000 &&
                    goldCard.creditLimitCents == 500000 &&
                    platinumCard.creditLimitCents == 1000000,
                    "Credit card products have incorrect configured limits.");
            Require(standardCard.maskedCardNumber.find("TRAINING **** ") == 0 &&
                    standardCard.maskedCardNumber.size() == 18,
                    "Credit card display information was not masked.");
            Require(standardCard.annualInterestBps == 1999,
                    "Credit card interest terms were not stored.");

            std::set<std::string> accountNumbers;
            for (const auto& account : database.accounts(newUserId)) {
                Require(account.user == newUserId,
                        "An opened account is attached to the wrong customer.");
                Require(accountNumbers.insert(account.number).second,
                        "Account-number generation produced a duplicate.");
            }
            Require(database.accounts(newUserId).size() == 9,
                    "Dashboard data did not include every account product.");

            // Find and save an external customer account before testing transfers.
            const auto candidates = database.recipientCandidates(newUserId, "legacy");
            Require(candidates.size() == 2,
                    "Username search did not return the registered customer's deposit accounts.");
            const auto accountCandidate = database.recipientCandidates(newUserId, "100017");
            Require(accountCandidate.size() == 1 &&
                    accountCandidate[0].customerName == "Legacy Customer",
                    "Account-number recipient search failed.");
            const int recipientId = database.addRecipient(
                newUserId, accountCandidate[0].account.id, "Old Customer");
            database.updateRecipientNickname(newUserId, recipientId, "Legacy Contact");
            Require(database.recipients(newUserId).size() == 1 &&
                    database.recipients(newUserId)[0].nickname == "Legacy Contact",
                    "Recipient save/edit failed.");
            ExpectFailure(
                [&] { database.addRecipient(newUserId, accountCandidate[0].account.id, "Duplicate"); },
                "Duplicate recipient was accepted.");

            const auto ownAccounts = database.accounts(newUserId);
            int chequingId = 0;
            for (const auto& account : ownAccounts) {
                if (account.category == "chequing" && account.nickname == "Chequing")
                    chequingId = account.id;
            }
            Require(chequingId != 0, "Original chequing account was not found.");
            database.transfer(newUserId, chequingId, highSavings.id, 10000, "Internal test transfer");
            database.transfer(newUserId, chequingId, accountCandidate[0].account.id, 5000,
                              "Saved recipient test");
            ExpectFailure(
                [&] { database.transfer(newUserId, chequingId, candidates[1].account.id, 1); },
                "Transfer to an unsaved external recipient was accepted.");
            const Account transferredSavings = database.account(highSavings.id);
            Require(transferredSavings.cents == 10000,
                    "Internal transfer did not update the destination account.");

            // Exercise card purchases, payments, limits, and locked-card behavior.
            database.purchaseWithCard(newUserId, standardCard.id, 19900, "Fictional Cafe");
            const Account purchasedCard = database.account(standardCard.id);
            Require(purchasedCard.cents == 19900 &&
                    purchasedCard.creditLimitCents - purchasedCard.cents == 180100 &&
                    purchasedCard.statementBalanceCents == 19900 &&
                    purchasedCard.minimumPaymentCents > 0,
                    "Credit purchase did not update outstanding and available credit.");
            ExpectFailure(
                [&] { database.purchaseWithCard(newUserId, standardCard.id, 999999, "Over Limit"); },
                "Credit purchase exceeding available credit was accepted.");
            database.setCardLocked(newUserId, standardCard.id, true);
            ExpectFailure(
                [&] { database.purchaseWithCard(newUserId, standardCard.id, 100, "Locked Card"); },
                "Locked card purchase was accepted.");
            database.setCardLocked(newUserId, standardCard.id, false);
            database.payCreditCard(newUserId, chequingId, standardCard.id, 10000,
                                   "Fictional card payment");
            Require(database.account(standardCard.id).cents == 9900,
                    "Credit card payment did not reduce outstanding debt.");

            database.transfer(newUserId, chequingId, studentChequing.id, 400000,
                              "Fund student account");
            ExpectFailure(
                [&] { database.transfer(newUserId, studentChequing.id, highSavings.id, 200001); },
                "Student daily transfer limit was not enforced.");
            ExpectFailure(
                [&] { database.transfer(newUserId, studentChequing.id, highSavings.id, 500000); },
                "Insufficient funds were not rejected.");
            database.transfer(newUserId, chequingId, fixedDeposit.id, 10000,
                              "Fund fixed deposit");
            ExpectFailure(
                [&] { database.transfer(newUserId, fixedDeposit.id, chequingId, 100); },
                "Unmatured fixed-deposit withdrawal was accepted.");

            const TrainingChange training = database.applyTrainingBalanceChange(
                newUserId, highSavings.id, 5000, true);
            Require(database.account(highSavings.id).cents == 15000,
                    "Training adjustment was not applied.");
            const TrainingChange restored = database.restoreLastTrainingChange(newUserId);
            Require(restored.modificationType == "RESTORE" &&
                    database.account(highSavings.id).cents == 10000,
                    "Explicit training restoration did not restore the prior balance.");
            ExpectFailure(
                [&] { database.restoreLastTrainingChange(newUserId); },
                "A training change was restored more than once.");
            Require(database.query(
                        "SELECT restored FROM training_changes WHERE id=?",
                        {std::to_string(training.id)})[0][0] == "1",
                    "Restoration state was not persisted.");

            const auto activities = database.transactions(newUserId);
            bool sawCardPurchase = false;
            bool sawCardPayment = false;
            bool sawTransfer = false;
            for (const auto& activity : activities) {
                sawCardPurchase = sawCardPurchase || activity.kind == "CARD_PURCHASE";
                sawCardPayment = sawCardPayment || activity.kind == "CARD_PAYMENT";
                sawTransfer = sawTransfer || activity.kind == "TRANSFER";
            }
            Require(sawCardPurchase && sawCardPayment && sawTransfer,
                    "Transaction activity omitted a banking operation.");
            const auto cardActivities = database.transactions(
                newUserId, 100, 0, standardCard.id);
            bool sawCardPurchaseOnCard = false;
            bool sawPaymentOnCard = false;
            bool sawUnrelatedTransferOnCard = false;
            for (const auto& activity : cardActivities) {
                sawCardPurchaseOnCard =
                    sawCardPurchaseOnCard || activity.kind == "CARD_PURCHASE";
                sawPaymentOnCard = sawPaymentOnCard || activity.kind == "CARD_PAYMENT";
                sawUnrelatedTransferOnCard =
                    sawUnrelatedTransferOnCard || activity.kind == "TRANSFER";
            }
            Require(sawCardPurchaseOnCard && sawPaymentOnCard &&
                    !sawUnrelatedTransferOnCard,
                    "Account-filtered activity returned incomplete or unrelated operations.");
            recipientCardId = recipientId;
        }

        {
            Database reopened(testDirectory);
            Require(reopened.login(newUsername, "Secret#907") == newUserId,
                    "New customer could not log in after database reopen.");
            Require(reopened.accounts(newUserId).size() == 9,
                    "Newly opened accounts did not persist across database reopen.");
            Require(reopened.recipients(newUserId).size() == 1 &&
                    reopened.recipients(newUserId)[0].id == recipientCardId,
                    "Saved recipient did not persist across database reopen.");
            // Confirm transaction history remains available after reconnecting.
            Require(!reopened.transactions(newUserId).empty(),
                    "Transaction history did not persist across database reopen.");
        }

        std::filesystem::remove_all(testDirectory);
        std::cout << "Database migration and multi-account flows passed." << std::endl;
        return 0;
    } catch (const std::exception& error) {
        if (!testDirectory.empty())
            std::filesystem::remove_all(testDirectory);
        std::cerr << "Database test failure: " << error.what() << std::endl;
        return 1;
    }
}
