// Implements SQLite storage, schema migration, and banking operations.
#include "Database.h"

#ifdef __EMSCRIPTEN__
#include "web/BrowserCrypto.h"
#define RAND_bytes BrowserRandom
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

#ifdef PHONEBANK_PORTABLE_RUNTIME
// Finds the directory containing the running Windows executable.
std::filesystem::path ExecutableDirectory() {
    std::wstring executablePath(32768, L'\0');
    const DWORD pathLength = GetModuleFileNameW(
        nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()));
    if (pathLength == 0 ||
        pathLength >= static_cast<DWORD>(executablePath.size()))
        throw std::runtime_error("Unable to resolve the executable directory.");
    executablePath.resize(pathLength);
    return std::filesystem::path(executablePath).parent_path();
}
#endif

// Checks whether an existing SQLite table contains a named column.
bool HasColumn(sqlite3* db, const std::string& table, const std::string& column) {
    sqlite3_stmt* statement = nullptr;
    const std::string sql = "PRAGMA table_info(" + table + ")";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(db));
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> guard(statement, sqlite3_finalize);
    while (sqlite3_step(statement) == SQLITE_ROW) {
        const auto* name = sqlite3_column_text(statement, 1);
        if (name && column == reinterpret_cast<const char*>(name))
            return true;
    }
    return false;
}

// Builds the shared SQL projection used to load complete account records.
std::string ProductAccountSelect() {
    return
        "SELECT a.id,a.user_id,a.account_number,p.name,p.category,a.nickname,a.balance,"
        "a.status,a.opened_at,COALESCE(a.matures_at,''),a.term_months,"
        "a.daily_transfer_limit_cents,a.annual_interest_bps,a.monthly_fee_cents,"
        "COALESCE(cc.credit_limit_cents,a.credit_limit_cents),"
        "COALESCE(cc.last_four,''),COALESCE(cc.expiry_date,''),COALESCE(cc.status,''),"
        "COALESCE(cc.statement_balance_cents,0),COALESCE(cc.minimum_payment_cents,0),"
        "COALESCE(cc.payment_due_date,''),u.name,u.username "
        "FROM accounts a JOIN account_products p ON p.id=a.product_id "
        "JOIN users u ON u.id=a.user_id "
        "LEFT JOIN transfer_limits tl ON tl.product_id=p.id "
        "LEFT JOIN credit_card_details cc ON cc.account_id=a.id";
}

// Converts stored text to an integer, treating an empty value as zero.
long long Number(const std::string& value) {
    return value.empty() ? 0 : std::stoll(value);
}

// Converts one database row into the account data used by the application.
Account ParseAccount(const std::vector<std::string>& row) {
    Account account;
    account.id = std::stoi(row.at(0));
    account.user = std::stoi(row.at(1));
    account.number = row.at(2);
    account.type = row.at(3);
    account.category = row.at(4);
    account.nickname = row.at(5);
    account.cents = Number(row.at(6));
    account.status = row.at(7);
    account.openedAt = row.at(8);
    account.maturesAt = row.at(9);
    account.termMonths = std::stoi(row.at(10));
    account.dailyTransferLimitCents = Number(row.at(11));
    account.annualInterestBps = Number(row.at(12));
    account.monthlyFeeCents = Number(row.at(13));
    account.creditLimitCents = Number(row.at(14));
    account.maskedCardNumber = row.at(15).empty() ? "" : "TRAINING **** " + row.at(15);
    account.expiryDate = row.at(16);
    account.cardStatus = row.at(17);
    account.statementBalanceCents = Number(row.at(18));
    account.minimumPaymentCents = Number(row.at(19));
    account.paymentDueDate = row.at(20);
    account.cardholderName = row.at(21);
    return account;
}

// Generates a random fictional account number.
std::string RandomAccountNumber() {
    std::uint64_t randomValue = 0;
    if (RAND_bytes(reinterpret_cast<unsigned char*>(&randomValue), sizeof(randomValue)) != 1)
        throw std::runtime_error("Unable to generate a fictional account number.");
    constexpr std::uint64_t first = 1000000000000ULL;
    constexpr std::uint64_t range = 9000000000000ULL;
    return std::to_string(first + randomValue % range);
}

// Generates four random digits for a masked fictional card number.
std::string RandomLastFour() {
    unsigned char bytes[2]{};
    if (RAND_bytes(bytes, sizeof(bytes)) != 1)
        throw std::runtime_error("Unable to generate fictional card display data.");
    const unsigned int value = ((static_cast<unsigned int>(bytes[0]) << 8) | bytes[1]) % 10000;
    std::ostringstream result;
    result << std::setw(4) << std::setfill('0') << value;
    return result.str();
}

// Calculates the configured minimum payment for a card balance.
long long MinimumPayment(long long balance) {
    if (balance <= 0)
        return 0;
    return std::min(balance, std::max(2500LL, balance / 20));
}

// Makes a database copy and checks its integrity before schema migration.
void CreateVerifiedBackup(sqlite3* source, const std::filesystem::path& databasePath) {
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    sqlite3* backupDb = nullptr;
    std::filesystem::path backupPath;
    int openResult = SQLITE_CANTOPEN;
    for (int attempt = 0; attempt < 20; ++attempt) {
        backupPath = databasePath.parent_path() /
            (databasePath.filename().string() + ".pre-migration-" +
             std::to_string(now) + "-" + std::to_string(attempt) + ".bak");
        if (std::filesystem::exists(backupPath))
            continue;
        openResult = sqlite3_open_v2(backupPath.u8string().c_str(), &backupDb,
                                     SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                         SQLITE_OPEN_EXCLUSIVE,
                                     nullptr);
        if (openResult == SQLITE_OK)
            break;
        if (backupDb) {
            sqlite3_close(backupDb);
            backupDb = nullptr;
        }
        if (openResult != SQLITE_CANTOPEN)
            throw std::runtime_error("Unable to create pre-migration backup: " +
                                     std::string(sqlite3_errstr(openResult)));
    }
    if (!backupDb)
        throw std::runtime_error("Unable to reserve a unique pre-migration backup path.");

    sqlite3_backup* backup = sqlite3_backup_init(backupDb, "main", source, "main");
    if (!backup) {
        const std::string error = sqlite3_errmsg(backupDb);
        sqlite3_close(backupDb);
        throw std::runtime_error("Unable to initialize database backup: " + error);
    }
    const int stepResult = sqlite3_backup_step(backup, -1);
    const int finishResult = sqlite3_backup_finish(backup);
    if (stepResult != SQLITE_DONE || finishResult != SQLITE_OK) {
        const std::string error = sqlite3_errmsg(backupDb);
        sqlite3_close(backupDb);
        throw std::runtime_error("Pre-migration backup failed: " + error);
    }
    if (sqlite3_close(backupDb) != SQLITE_OK)
        throw std::runtime_error("Unable to close the pre-migration backup.");

    sqlite3* verificationDb = nullptr;
    if (sqlite3_open_v2(backupPath.u8string().c_str(), &verificationDb,
                        SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        const std::string error = verificationDb ? sqlite3_errmsg(verificationDb) :
                                                   "unknown SQLite error";
        if (verificationDb)
            sqlite3_close(verificationDb);
        throw std::runtime_error("Unable to verify pre-migration backup: " + error);
    }
    sqlite3_stmt* check = nullptr;
    if (sqlite3_prepare_v2(verificationDb, "PRAGMA integrity_check", -1, &check, nullptr) != SQLITE_OK) {
        const std::string error = sqlite3_errmsg(verificationDb);
        sqlite3_close(verificationDb);
        throw std::runtime_error("Unable to inspect pre-migration backup: " + error);
    }
    const int checkResult = sqlite3_step(check);
    const auto* integrityText = checkResult == SQLITE_ROW ? sqlite3_column_text(check, 0) : nullptr;
    const bool valid = integrityText &&
        std::string(reinterpret_cast<const char*>(integrityText)) == "ok";
    sqlite3_finalize(check);
    sqlite3_close(verificationDb);
    if (!valid)
        throw std::runtime_error("Pre-migration backup failed SQLite integrity_check.");
    std::cout << "Created pre-migration backup: " << backupPath.u8string() << std::endl;
}

} // namespace

#ifndef PHONEBANK_DATA_DIR
#define PHONEBANK_DATA_DIR "."
#endif

// Derives PBKDF2-HMAC-SHA256 from password and salt.
std::string Database::hash(const std::string& password, const std::string& salt) {
    unsigned char output[32]{};
#ifdef __EMSCRIPTEN__
    if (!BrowserHash(password.data(), password.size(), salt.data(), salt.size(), output))
#else
    if (!PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()),
                           reinterpret_cast<const unsigned char*>(salt.data()),
                           static_cast<int>(salt.size()), 210000, EVP_sha256(),
                           sizeof(output), output))
#endif
        throw std::runtime_error("Password hashing failed.");
    std::ostringstream encoded;
    for (unsigned char byte : output)
        encoded << std::hex << std::setw(2) << std::setfill('0')
                << static_cast<unsigned int>(byte);
    return encoded.str();
}

// Opens the local database using either the portable executable folder or configured dev path.
Database::Database()
#ifdef PHONEBANK_PORTABLE_RUNTIME
    : Database(ExecutableDirectory()) {}
#else
    : Database(std::filesystem::path(PHONEBANK_DATA_DIR)) {}
#endif

// Opens the local SQLite database, creates its schema on first run, and migrates old data.
Database::Database(const std::filesystem::path& dataDirectory) {
    std::error_code pathError;
    const auto absoluteDirectory =
        std::filesystem::absolute(dataDirectory, pathError).lexically_normal();
    if (pathError)
        throw std::runtime_error("Unable to resolve the database directory: " +
                                 pathError.message());
    databasePath = absoluteDirectory / "bank.db";
    const auto schemaPath = absoluteDirectory / "schema.sql";
    const bool databaseExisted = std::filesystem::exists(databasePath, pathError);
    if (pathError)
        throw std::runtime_error("Unable to check the SQLite database path: " +
                                 pathError.message());
    if (databaseExisted &&
        !std::filesystem::is_regular_file(databasePath, pathError))
        throw std::runtime_error("SQLite database path is not a regular file: " +
                                 databasePath.u8string());
    if (pathError)
        throw std::runtime_error("Unable to check the SQLite database file: " +
                                 pathError.message());
    if (!std::filesystem::is_regular_file(schemaPath, pathError) || pathError)
        throw std::runtime_error("Database schema not found: " + schemaPath.u8string());

    std::ifstream schemaFile(schemaPath);
    if (!schemaFile)
        throw std::runtime_error("Unable to read database schema: " + schemaPath.u8string());
    std::ostringstream schema;
    schema << schemaFile.rdbuf();

    std::cout << "Using SQLite database: " << databasePath.u8string() << std::endl;
    const int openResult = sqlite3_open_v2(databasePath.u8string().c_str(), &db,
                                           SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                               SQLITE_OPEN_FULLMUTEX,
                                           nullptr);
    if (openResult != SQLITE_OK) {
        const std::string error = db ? sqlite3_errmsg(db) : sqlite3_errstr(openResult);
        if (db)
            sqlite3_close(db);
        db = nullptr;
        throw std::runtime_error("Unable to open SQLite database " +
                                 databasePath.u8string() + ": " + error);
    }
#ifdef __EMSCRIPTEN__
    sqlite3_commit_hook(db, [](void*) {
        EM_ASM({ Module.dirty = true; });
        return 0;
    }, nullptr);
#endif
    sqlite3_busy_timeout(db, 5000);
    try {
        const auto version = query("PRAGMA user_version");
        if (version.empty())
            throw std::runtime_error("Unable to read SQLite schema version.");
        if (databaseExisted && std::stoi(version[0][0]) < 1)
            // Copies and integrity-checks the database before migration.
            CreateVerifiedBackup(db, databasePath);
        exec(schema.str());
        migrate();
    } catch (...) {
        sqlite3_close(db);
        db = nullptr;
        throw;
    }
}

// Closes the SQLite handle under the database mutex.
Database::~Database() {
    std::lock_guard<std::recursive_mutex> lock(dbMutex);
    if (db)
        sqlite3_close(db);
}

// Executes one SQLite statement without row output.
void Database::exec(const std::string& sql) {
    std::lock_guard<std::recursive_mutex> lock(dbMutex);
    char* error = nullptr;
    const int result = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &error);
    if (result != SQLITE_OK) {
        const std::string message = error ? error : sqlite3_errmsg(db);
        sqlite3_free(error);
        throw std::runtime_error(message);
    }
}

// Binds parameters, executes a read, and converts rows to strings.
Rows Database::query(const std::string& sql, const std::vector<std::string>& arguments) {
    std::lock_guard<std::recursive_mutex> lock(dbMutex);
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(db));
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(raw, sqlite3_finalize);
    for (size_t index = 0; index < arguments.size(); ++index) {
        if (sqlite3_bind_text(raw, static_cast<int>(index + 1), arguments[index].c_str(),
                              -1, SQLITE_TRANSIENT) != SQLITE_OK)
            throw std::runtime_error("Unable to bind SQLite query parameter.");
    }

    Rows rows;
    int result = SQLITE_OK;
    while ((result = sqlite3_step(raw)) == SQLITE_ROW) {
        std::vector<std::string> row;
        const int columns = sqlite3_column_count(raw);
        row.reserve(static_cast<size_t>(columns));
        for (int column = 0; column < columns; ++column) {
            const auto* text = sqlite3_column_text(raw, column);
            row.emplace_back(text ? reinterpret_cast<const char*>(text) : "");
        }
        rows.push_back(std::move(row));
    }
    if (result != SQLITE_DONE)
        throw std::runtime_error(sqlite3_errmsg(db));
    return rows;
}

// Serializes a callback with all database operations.
void Database::synchronize(const std::function<void()>& operation) {
    std::lock_guard<std::recursive_mutex> lock(dbMutex);
    operation();
}

// Wraps a callback in BEGIN/COMMIT with automatic rollback.
void Database::transaction(const std::function<void()>& operation) {
    std::lock_guard<std::recursive_mutex> lock(dbMutex);
    exec("BEGIN IMMEDIATE");
    try {
        operation();
        exec("COMMIT");
    } catch (...) {
        const auto failure = std::current_exception();
        try {
            exec("ROLLBACK");
        } catch (const std::exception& rollbackError) {
            throw std::runtime_error("Transaction failed and rollback also failed: " +
                                     std::string(rollbackError.what()));
        }
        std::rethrow_exception(failure);
    }
}

// Preserves legacy data while adding current schema columns.
void Database::migrate() {
    const auto version = query("PRAGMA user_version");
    if (version.empty() || std::stoi(version[0][0]) >= 1)
        return;

    exec("PRAGMA foreign_keys=OFF");
    transaction([&] {
            // Rebuild legacy accounts with product-based columns while preserving existing data.
            if (!HasColumn(db, "accounts", "product_id")) {
                exec(
                    "CREATE TABLE accounts_migration ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                    "user_id INTEGER NOT NULL REFERENCES users(id),"
                    "product_id INTEGER NOT NULL REFERENCES account_products(id),"
                    "account_number TEXT NOT NULL UNIQUE,"
                    "nickname TEXT NOT NULL,"
                    "balance INTEGER NOT NULL DEFAULT 0 CHECK(balance >= 0),"
                    "daily_transfer_limit_cents INTEGER NOT NULL DEFAULT 0 CHECK(daily_transfer_limit_cents >= 0),"
                    "annual_interest_bps INTEGER NOT NULL DEFAULT 0 CHECK(annual_interest_bps >= 0),"
                    "monthly_fee_cents INTEGER NOT NULL DEFAULT 0 CHECK(monthly_fee_cents >= 0),"
                    "credit_limit_cents INTEGER NOT NULL DEFAULT 0 CHECK(credit_limit_cents >= 0),"
                    "status TEXT NOT NULL DEFAULT 'Active' CHECK(status IN ('Active','Closed')),"
                    "opened_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,"
                    "term_months INTEGER NOT NULL DEFAULT 0 CHECK(term_months IN (0,3,6,12)),"
                    "matures_at TEXT)");
                exec(
                    "INSERT INTO accounts_migration "
                    "(id,user_id,product_id,account_number,nickname,balance,daily_transfer_limit_cents,"
                    "annual_interest_bps,monthly_fee_cents,credit_limit_cents,status,opened_at,term_months,matures_at) "
                    "SELECT a.id,a.user_id,p.id,CAST(100000+a.id AS TEXT),a.type,a.balance,"
                    "COALESCE(tl.daily_limit_cents,0),p.annual_interest_bps,p.monthly_fee_cents,"
                    "p.credit_limit_cents,'Active',CURRENT_TIMESTAMP,0,NULL "
                    "FROM accounts a JOIN account_products p ON p.code=CASE a.type "
                    "WHEN 'Chequing' THEN 'everyday_chequing' "
                    "WHEN 'Savings' THEN 'regular_savings' ELSE '' END "
                    "LEFT JOIN transfer_limits tl ON tl.product_id=p.id "
                    "ORDER BY a.id");
                const auto oldCount = query("SELECT COUNT(*) FROM accounts");
                const auto newCount = query("SELECT COUNT(*) FROM accounts_migration");
                if (oldCount.empty() || newCount.empty() ||
                    oldCount[0][0] != newCount[0][0])
                    throw std::runtime_error(
                        "Account migration could not map every existing account to a product.");
                exec("DROP TABLE accounts");
                exec("ALTER TABLE accounts_migration RENAME TO accounts");
            }

            // Add fields introduced after the legacy transaction and audit tables.
            if (!HasColumn(db, "transactions", "kind"))
                exec("ALTER TABLE transactions ADD COLUMN kind TEXT NOT NULL DEFAULT 'TRANSFER'");
            if (!HasColumn(db, "transactions", "message"))
                exec("ALTER TABLE transactions ADD COLUMN message TEXT NOT NULL DEFAULT ''");

            if (!HasColumn(db, "security_logs", "user_id"))
                exec("ALTER TABLE security_logs ADD COLUMN user_id INTEGER REFERENCES users(id)");
            if (!HasColumn(db, "security_logs", "account_id"))
                exec("ALTER TABLE security_logs ADD COLUMN account_id INTEGER REFERENCES accounts(id)");
            if (!HasColumn(db, "security_logs", "event_type"))
                exec("ALTER TABLE security_logs ADD COLUMN event_type TEXT NOT NULL DEFAULT 'SECURITY'");

            if (!HasColumn(db, "training_changes", "user_id"))
                exec("ALTER TABLE training_changes ADD COLUMN user_id INTEGER REFERENCES users(id)");
            if (!HasColumn(db, "training_changes", "modification_type"))
                exec("ALTER TABLE training_changes ADD COLUMN modification_type TEXT NOT NULL DEFAULT 'ADJUSTMENT'");
            if (!HasColumn(db, "training_changes", "amount"))
                exec("ALTER TABLE training_changes ADD COLUMN amount INTEGER NOT NULL DEFAULT 0");
            if (!HasColumn(db, "training_changes", "stamp"))
                exec("ALTER TABLE training_changes ADD COLUMN stamp TEXT NOT NULL DEFAULT ''");

            // Backfill new values, add indexes, and validate before marking migration complete.
            exec(
                "UPDATE training_changes SET "
                "user_id=(SELECT user_id FROM accounts WHERE accounts.id=training_changes.account_id),"
                "amount=ABS(new_balance-old_balance),"
                "modification_type=CASE WHEN new_balance>=old_balance THEN 'ADD' ELSE 'REMOVE' END,"
                "stamp=CASE WHEN stamp='' THEN CURRENT_TIMESTAMP ELSE stamp END");
            exec("CREATE INDEX IF NOT EXISTS idx_accounts_user ON accounts(user_id,product_id,id)");
            exec("CREATE INDEX IF NOT EXISTS idx_transactions_sender ON transactions(sender,id)");
            exec("CREATE INDEX IF NOT EXISTS idx_transactions_receiver ON transactions(receiver,id)");
            exec("CREATE INDEX IF NOT EXISTS idx_recipients_owner ON saved_recipients(owner_user_id,id)");
            exec("CREATE INDEX IF NOT EXISTS idx_security_logs_user ON security_logs(user_id,id)");
            exec("CREATE INDEX IF NOT EXISTS idx_training_changes_user ON training_changes(user_id,id)");

            if (!query("PRAGMA foreign_key_check").empty())
                throw std::runtime_error("Database migration found invalid foreign-key references.");
            exec("PRAGMA user_version=1");
        });
    exec("PRAGMA foreign_keys=ON");
}

// Creates a product account and any credit-card detail row.
int Database::insertAccount(int userId, const std::string& productCode,
                            const std::string& nickname, int termMonths,
                            long long openingBalanceCents) {
    const auto product = query(
        "SELECT p.id,p.name,p.category,p.requires_term,p.credit_limit_cents,"
        "p.annual_interest_bps,p.monthly_fee_cents,COALESCE(tl.daily_limit_cents,0) "
        "FROM account_products p LEFT JOIN transfer_limits tl ON tl.product_id=p.id "
        "WHERE p.code=?",
        {productCode});
    if (product.empty())
        throw std::runtime_error("Selected account product is not available.");
    const int productId = std::stoi(product[0][0]);
    const std::string productName = product[0][1];
    const std::string category = product[0][2];
    const bool requiresTerm = product[0][3] == "1";
    if ((requiresTerm && termMonths != 3 && termMonths != 6 && termMonths != 12) ||
        (!requiresTerm && termMonths != 0))
        throw std::runtime_error("Choose a supported term for this account product.");
    if (openingBalanceCents < 0 ||
        (category == "credit" && openingBalanceCents != 0))
        throw std::runtime_error("The opening balance is not valid for this product.");

    const std::string accountNickname = nickname.empty() ? productName : nickname;
    if (accountNickname.size() > 40)
        throw std::runtime_error("Account nicknames must be 40 characters or fewer.");
    for (int attempt = 0; attempt < 12; ++attempt) {
        const std::string number = RandomAccountNumber();
        try {
            query(
                "INSERT INTO accounts(user_id,product_id,account_number,nickname,balance,status,"
                "daily_transfer_limit_cents,annual_interest_bps,monthly_fee_cents,credit_limit_cents,"
                "term_months,matures_at) "
                "VALUES(?,?,?,?,?,'Active',?,?,?,?,?,CASE WHEN ?>0 THEN "
                "date('now','+'||?||' months') ELSE NULL END)",
                {std::to_string(userId), std::to_string(productId), number,
                 accountNickname, std::to_string(openingBalanceCents),
                 product[0][7], product[0][5], product[0][6], product[0][4],
                 std::to_string(termMonths), std::to_string(termMonths),
                 std::to_string(termMonths)});
            const int accountId = static_cast<int>(sqlite3_last_insert_rowid(db));
            if (category == "credit") {
                const auto user = query("SELECT name FROM users WHERE id=?", {std::to_string(userId)});
                if (user.empty())
                    throw std::runtime_error("Registered customer was not found.");
                query(
                    "INSERT INTO credit_card_details(account_id,cardholder_name,last_four,expiry_date,"
                    "credit_limit_cents,annual_interest_bps,status,statement_balance_cents,"
                    "minimum_payment_cents,payment_due_date) "
                    "VALUES(?,?,?,date('now','+3 years'),?,?, 'Active',0,0,date('now','+21 days'))",
                    {std::to_string(accountId), user[0][0], RandomLastFour(),
                     product[0][4], product[0][5]});
            }
            return accountId;
        } catch (const std::exception& error) {
            if (std::string(error.what()).find("accounts.account_number") != std::string::npos)
                continue;
            throw;
        }
    }
    throw std::runtime_error("Unable to generate a unique fictional account number.");
}

// Registers a customer and seeds chequing and savings accounts.
bool Database::registerUser(std::string name, std::string username, std::string password) {
    if (name.find_first_not_of(" \t\r\n") == std::string::npos ||
        username.find_first_not_of(" \t\r\n") == std::string::npos ||
        password.size() < 4)
        return false;
    if (name.size() > 120 || username.size() > 64 || password.size() > 1024)
        return false;

    unsigned char randomSalt[16]{};
    if (RAND_bytes(randomSalt, sizeof(randomSalt)) != 1)
        throw std::runtime_error("Unable to generate a password salt.");
    std::ostringstream saltStream;
    for (unsigned char byte : randomSalt)
        saltStream << std::hex << std::setw(2) << std::setfill('0')
                   << static_cast<unsigned int>(byte);
    const std::string salt = saltStream.str();

    bool registered = false;
    transaction([&] {
        if (!query("SELECT id FROM users WHERE username=? COLLATE NOCASE LIMIT 1",
                   {username}).empty())
            return;
        query("INSERT INTO users(name,username,salt,password_hash) VALUES(?,?,?,?)",
              {name, username, salt, hash(password, salt)});
        const int userId = static_cast<int>(sqlite3_last_insert_rowid(db));
        insertAccount(userId, "everyday_chequing", "Chequing", 0, 500000);
        insertAccount(userId, "regular_savings", "Savings", 0, 1000000);
        registered = true;
    });
    return registered;
}

// Matches usernames case-insensitively and verifies the password hash.
int Database::login(std::string username, std::string password) {
    const auto rows = query("SELECT id,salt,password_hash FROM users "
                            "WHERE username=? COLLATE NOCASE",
                            {username});
    return rows.size() == 1 && hash(password, rows[0][1]) == rows[0][2] ?
        std::stoi(rows[0][0]) : 0;
}

// Loads and sorts all owned accounts.
std::vector<Account> Database::accounts(int userId) {
    const auto rows = query(ProductAccountSelect() +
                            " WHERE a.user_id=? ORDER BY "
                            "CASE p.category WHEN 'chequing' THEN 0 WHEN 'savings' THEN 1 "
                            "WHEN 'credit' THEN 2 ELSE 3 END,a.id",
                            {std::to_string(userId)});
    std::vector<Account> result;
    result.reserve(rows.size());
    for (const auto& row : rows)
        result.push_back(ParseAccount(row));
    return result;
}

// Loads one account or rejects a missing ID.
Account Database::account(int accountId) {
    const auto rows = query(ProductAccountSelect() + " WHERE a.id=?",
                            {std::to_string(accountId)});
    if (rows.empty())
        throw std::runtime_error("Account was not found.");
    return ParseAccount(rows.front());
}

// Loads one account or rejects a missing ID.
std::vector<AccountProduct> Database::accountProducts() {
    const auto rows = query(
        "SELECT p.code,p.name,p.category,p.benefits,p.terms,COALESCE(tl.daily_limit_cents,0),"
        "p.annual_interest_bps,p.monthly_fee_cents,p.credit_limit_cents,p.requires_term "
        "FROM account_products p LEFT JOIN transfer_limits tl ON tl.product_id=p.id "
        "ORDER BY p.id");
    std::vector<AccountProduct> result;
    result.reserve(rows.size());
    for (const auto& row : rows) {
        AccountProduct product;
        product.code = row[0];
        product.name = row[1];
        product.category = row[2];
        product.benefits = row[3];
        product.terms = row[4];
        product.dailyTransferLimitCents = Number(row[5]);
        product.annualInterestBps = Number(row[6]);
        product.monthlyFeeCents = Number(row[7]);
        product.creditLimitCents = Number(row[8]);
        product.requiresTerm = row[9] == "1";
        result.push_back(std::move(product));
    }
    return result;
}

// Creates an owned account inside a transaction.
Account Database::createAccount(int userId, const std::string& productCode,
                                const std::string& nickname, int termMonths) {
    int accountId = 0;
    transaction([&] {
        if (query("SELECT id FROM users WHERE id=?", {std::to_string(userId)}).empty())
            throw std::runtime_error("Registered customer was not found.");
        accountId = insertAccount(userId, productCode, nickname, termMonths, 0);
    });
    return account(accountId);
}

// Changes a nickname only for an owned account.
void Database::updateAccountNickname(int userId, int accountId,
                                     const std::string& nickname) {
    if (nickname.find_first_not_of(" \t\r\n") == std::string::npos ||
        nickname.size() > 40)
        throw std::runtime_error("Enter an account nickname of 1 to 40 characters.");
    transaction([&] {
        query("UPDATE accounts SET nickname=? WHERE id=? AND user_id=?",
              {nickname, std::to_string(accountId), std::to_string(userId)});
        if (sqlite3_changes(db) != 1)
            throw std::runtime_error("The selected account does not belong to this customer.");
    });
}

// Searches active external accounts by username or number.
std::vector<RecipientAccount> Database::recipientCandidates(
    int ownerUserId, const std::string& search) {
    if (search.find_first_not_of(" \t\r\n") == std::string::npos)
        return {};
    const auto rows = query(
        ProductAccountSelect() +
        " WHERE u.id<>? AND (u.username=? OR a.account_number=?) "
        "AND p.category<>'credit' AND a.status='Active' ORDER BY u.id,a.id",
        {std::to_string(ownerUserId), search, search});
    std::vector<RecipientAccount> result;
    result.reserve(rows.size());
    for (const auto& row : rows) {
        RecipientAccount candidate;
        candidate.account = ParseAccount(row);
        candidate.customerName = row[21];
        candidate.username = row[22];
        result.push_back(std::move(candidate));
    }
    return result;
}

// Lists saved recipients with account and customer details.
std::vector<SavedRecipient> Database::recipients(int ownerUserId) {
    const auto rows = query(
        "SELECT r.id,a.id,r.nickname,u.name,u.username,a.account_number,p.name,a.status "
        "FROM saved_recipients r JOIN accounts a ON a.id=r.destination_account_id "
        "JOIN account_products p ON p.id=a.product_id JOIN users u ON u.id=a.user_id "
        "WHERE r.owner_user_id=? ORDER BY r.nickname,r.id",
        {std::to_string(ownerUserId)});
    std::vector<SavedRecipient> result;
    result.reserve(rows.size());
    for (const auto& row : rows) {
        result.push_back({std::stoi(row[0]), std::stoi(row[1]), row[2], row[3],
                          row[4], row[5], row[6], row[7]});
    }
    return result;
}

// Saves an active external deposit account once.
int Database::addRecipient(int ownerUserId, int destinationAccountId,
                           const std::string& nickname) {
    if (nickname.find_first_not_of(" \t\r\n") == std::string::npos ||
        nickname.size() > 40)
        throw std::runtime_error("Enter a recipient nickname of 1 to 40 characters.");
    int recipientId = 0;
    transaction([&] {
        const auto destination = query(
            "SELECT a.user_id,a.status,p.category FROM accounts a "
            "JOIN account_products p ON p.id=a.product_id WHERE a.id=?",
            {std::to_string(destinationAccountId)});
        if (destination.empty() || destination[0][1] != "Active" ||
            destination[0][2] == "credit" ||
            std::stoi(destination[0][0]) == ownerUserId)
            throw std::runtime_error("Choose an active deposit account owned by another registered customer.");
        query(
            "INSERT INTO saved_recipients(owner_user_id,destination_account_id,nickname) "
            "VALUES(?,?,?)",
            {std::to_string(ownerUserId), std::to_string(destinationAccountId), nickname});
        recipientId = static_cast<int>(sqlite3_last_insert_rowid(db));
    });
    return recipientId;
}

// Renames a saved recipient owned by the customer.
void Database::updateRecipientNickname(int ownerUserId, int recipientId,
                                       const std::string& nickname) {
    if (nickname.find_first_not_of(" \t\r\n") == std::string::npos ||
        nickname.size() > 40)
        throw std::runtime_error("Enter a recipient nickname of 1 to 40 characters.");
    transaction([&] {
        query("UPDATE saved_recipients SET nickname=? WHERE id=? AND owner_user_id=?",
              {nickname, std::to_string(recipientId), std::to_string(ownerUserId)});
        if (sqlite3_changes(db) != 1)
            throw std::runtime_error("Saved recipient was not found.");
    });
}

// Deletes an owned saved recipient.
void Database::removeRecipient(int ownerUserId, int recipientId) {
    transaction([&] {
        query("DELETE FROM saved_recipients WHERE id=? AND owner_user_id=?",
              {std::to_string(recipientId), std::to_string(ownerUserId)});
        if (sqlite3_changes(db) != 1)
            throw std::runtime_error("Saved recipient was not found.");
    });
}

// Wraps a callback in BEGIN/COMMIT with automatic rollback.
std::vector<TransactionActivity> Database::transactions(int userId, int limit,
                                                         int offset, int accountId) {
    limit = std::clamp(limit, 1, 500);
    offset = std::max(offset, 0);
    std::string sql =
        "SELECT t.id,t.stamp,t.kind,t.message,COALESCE(sa.account_number,''),"
        "COALESCE(ra.account_number,''),COALESCE(su.name,''),COALESCE(ru.name,''),t.amount "
        "FROM transactions t LEFT JOIN accounts sa ON sa.id=t.sender "
        "LEFT JOIN accounts ra ON ra.id=t.receiver "
        "LEFT JOIN users su ON su.id=sa.user_id LEFT JOIN users ru ON ru.id=ra.user_id "
        "WHERE (su.id=? OR ru.id=?)";
    std::vector<std::string> arguments{std::to_string(userId), std::to_string(userId)};
    if (accountId > 0) {
        sql += " AND (t.sender=? OR t.receiver=?)";
        arguments.push_back(std::to_string(accountId));
        arguments.push_back(std::to_string(accountId));
    }
    sql += " ORDER BY t.id DESC LIMIT ? OFFSET ?";
    arguments.push_back(std::to_string(limit));
    arguments.push_back(std::to_string(offset));
    const auto rows = query(sql, arguments);
    std::vector<TransactionActivity> result;
    result.reserve(rows.size());
    for (const auto& row : rows) {
        TransactionActivity item;
        item.id = std::stoi(row[0]);
        item.timestamp = row[1];
        item.kind = row[2];
        item.message = row[3];
        item.fromAccountNumber = row[4];
        item.toAccountNumber = row[5];
        item.fromName = row[6];
        item.toName = row[7];
        item.amountCents = Number(row[8]);
        result.push_back(std::move(item));
    }
    return result;
}

// Validates and records an authorized balance adjustment.
TrainingChange Database::applyTrainingBalanceChange(int userId, int accountId,
                                                     long long amountCents, bool add) {
    if (userId <= 0 || accountId <= 0 || amountCents <= 0 ||
        amountCents > 1000000000LL)
        throw std::runtime_error("Enter a valid authorized training adjustment.");
    TrainingChange change;
    transaction([&] {
        const auto accountRow = query(
            "SELECT a.user_id,a.account_number,p.name,p.category,a.status,a.balance,u.name,u.username "
            "FROM accounts a JOIN account_products p ON p.id=a.product_id "
            "JOIN users u ON u.id=a.user_id WHERE a.id=?",
            {std::to_string(accountId)});
        if (accountRow.empty() || std::stoi(accountRow[0][0]) != userId)
            throw std::runtime_error("The selected account does not belong to this customer.");
        if (accountRow[0][3] == "credit")
            throw std::runtime_error("Training balance adjustments are only available for deposit accounts.");
        if (accountRow[0][4] != "Active")
            throw std::runtime_error("Training adjustments require an active account.");
        const long long current = Number(accountRow[0][5]);
        if (add && current > std::numeric_limits<long long>::max() - amountCents)
            throw std::runtime_error("Balance limit reached; training adjustment refused.");
        const long long updated = add ? current + amountCents : current - amountCents;
        if (updated < 0)
            throw std::runtime_error("Insufficient balance for this training adjustment.");

        query("UPDATE accounts SET balance=? WHERE id=?",
              {std::to_string(updated), std::to_string(accountId)});
        query(
            "INSERT INTO training_changes(user_id,account_id,modification_type,amount,"
            "old_balance,new_balance) VALUES(?,?,?,?,?,?)",
            {std::to_string(userId), std::to_string(accountId),
             add ? "ADD" : "REMOVE", std::to_string(amountCents),
             std::to_string(current), std::to_string(updated)});
        change.id = static_cast<int>(sqlite3_last_insert_rowid(db));
        change.userId = userId;
        change.accountId = accountId;
        change.accountNumber = accountRow[0][1];
        change.username = accountRow[0][7];
        change.customerName = accountRow[0][6];
        change.accountType = accountRow[0][2];
        change.modificationType = add ? "ADD" : "REMOVE";
        change.amountCents = amountCents;
        change.oldBalanceCents = current;
        change.newBalanceCents = updated;
        const auto timestamp = query("SELECT stamp FROM training_changes WHERE id=?",
                                     {std::to_string(change.id)});
        if (!timestamp.empty())
            change.timestamp = timestamp[0][0];
        query(
            "INSERT INTO security_logs(user_id,account_id,event_type,action) "
            "VALUES(?,?,'TRAINING_MODIFICATION',?)",
            {std::to_string(userId), std::to_string(accountId),
             std::string("Authorized fictional balance ") + (add ? "increase" : "decrease") +
                 " recorded as training change #" + std::to_string(change.id)});
    });
    return change;
}

// Reverses the latest unrestored training change safely.
TrainingChange Database::restoreLastTrainingChange(int userId) {
    TrainingChange change;
    transaction([&] {
        std::string sql =
            "SELECT c.id,c.user_id,c.account_id,a.account_number,u.username,u.name,p.name,"
            "c.modification_type,c.stamp,c.amount,c.old_balance,c.new_balance,a.balance "
            "FROM training_changes c JOIN accounts a ON a.id=c.account_id "
            "JOIN users u ON u.id=c.user_id JOIN account_products p ON p.id=a.product_id "
            "WHERE c.restored=0";
        std::vector<std::string> arguments;
        if (userId > 0) {
            sql += " AND c.user_id=?";
            arguments.push_back(std::to_string(userId));
        }
        sql += " ORDER BY c.id DESC LIMIT 1";
        const auto rows = query(sql, arguments);
        if (rows.empty())
            throw std::runtime_error("No balance modification is available to restore.");
        const long long current = Number(rows[0][12]);
        const long long changeAmount = Number(rows[0][11]) - Number(rows[0][10]);
        const long long restored = current - changeAmount;
        if (restored < 0)
            throw std::runtime_error("Restore blocked: the adjusted funds have already been spent.");
        query("UPDATE accounts SET balance=? WHERE id=?",
              {std::to_string(restored), rows[0][2]});
        query("UPDATE training_changes SET restored=1 WHERE id=? AND restored=0",
              {rows[0][0]});
        if (sqlite3_changes(db) != 1)
            throw std::runtime_error("This training change has already been restored.");
        query(
            "INSERT INTO security_logs(user_id,account_id,event_type,action) "
            "VALUES(?,?,'TRAINING_RESTORE',?)",
            {rows[0][1], rows[0][2],
             "Explicitly restored authorized training change #" + rows[0][0]});
        change.id = std::stoi(rows[0][0]);
        change.userId = std::stoi(rows[0][1]);
        change.accountId = std::stoi(rows[0][2]);
        change.accountNumber = rows[0][3];
        change.username = rows[0][4];
        change.customerName = rows[0][5];
        change.accountType = rows[0][6];
        change.modificationType = "RESTORE";
        change.timestamp = rows[0][8];
        change.amountCents = std::llabs(changeAmount);
        change.oldBalanceCents = current;
        change.newBalanceCents = restored;
    });
    return change;
}

// Moves cents between allowed accounts and enforces limits.
void Database::transfer(int userId, int fromAccountId, int toAccountId,
                        long long cents) {
    transfer(userId, fromAccountId, toAccountId, cents, "");
}

// Moves cents between allowed accounts and enforces limits.
void Database::transfer(int userId, int fromAccountId, int toAccountId,
                        long long cents, const std::string& message) {
    if (fromAccountId == toAccountId || cents <= 0 || cents > 1000000000LL)
        throw std::runtime_error("Enter a valid transfer amount and different destination account.");
    if (message.size() > 120)
        throw std::runtime_error("Transfer messages must be 120 characters or fewer.");
    transaction([&] {
        // Check account ownership, status, and product restrictions before moving funds.
        const auto source = query(
            "SELECT a.user_id,a.balance,a.status,p.category,COALESCE(a.matures_at,''),"
            "a.daily_transfer_limit_cents FROM accounts a "
            "JOIN account_products p ON p.id=a.product_id WHERE a.id=?",
            {std::to_string(fromAccountId)});
        const auto destination = query(
            "SELECT a.user_id,a.balance,a.status,p.category FROM accounts a "
            "JOIN account_products p ON p.id=a.product_id WHERE a.id=?",
            {std::to_string(toAccountId)});
        if (source.empty() || std::stoi(source[0][0]) != userId)
            throw std::runtime_error("Source account does not belong to this customer.");
        if (destination.empty())
            throw std::runtime_error("Destination account was not found.");
        if (source[0][2] != "Active" || destination[0][2] != "Active")
            throw std::runtime_error("Transfers require active accounts.");
        if (source[0][3] == "credit" || destination[0][3] == "credit")
            throw std::runtime_error("Use the credit-card purchase or payment flow for credit accounts.");
        if (source[0][3] == "fixed_deposit") {
            const auto matured = query(
                "SELECT CASE WHEN matures_at IS NOT NULL AND date(matures_at)<=date('now') "
                "THEN 1 ELSE 0 END FROM accounts WHERE id=?",
                {std::to_string(fromAccountId)});
            if (matured.empty() || matured[0][0] != "1")
                throw std::runtime_error("This fixed deposit is locked until its maturity date.");
        }
        const int destinationOwner = std::stoi(destination[0][0]);
        if (destinationOwner != userId &&
            query("SELECT id FROM saved_recipients WHERE owner_user_id=? AND destination_account_id=?",
                  {std::to_string(userId), std::to_string(toAccountId)}).empty())
            throw std::runtime_error("Add this registered customer as a saved recipient first.");

        // Enforce available funds and daily limits before changing either balance.
        const long long currentBalance = Number(source[0][1]);
        if (currentBalance < cents)
            throw std::runtime_error("Insufficient funds.");
        const long long dailyLimit = Number(source[0][5]);
        const auto used = query(
            "SELECT COALESCE(SUM(amount),0) FROM transactions WHERE sender=? "
            "AND date(stamp)=date('now') AND kind IN ('TRANSFER','CARD_PAYMENT')",
            {std::to_string(fromAccountId)});
        if (dailyLimit > 0 && Number(used[0][0]) > dailyLimit - cents)
            throw std::runtime_error("This transfer exceeds the account's remaining daily limit.");

        // Update both accounts and record the transfer as one atomic operation.
        query("UPDATE accounts SET balance=balance-? WHERE id=?",
              {std::to_string(cents), std::to_string(fromAccountId)});
        query("UPDATE accounts SET balance=balance+? WHERE id=?",
              {std::to_string(cents), std::to_string(toAccountId)});
        query(
            "INSERT INTO transactions(sender,receiver,amount,kind,message) VALUES(?,?,?,'TRANSFER',?)",
            {std::to_string(fromAccountId), std::to_string(toAccountId),
             std::to_string(cents), message});
    });
}

// Adds card debt and records a fictional merchant purchase.
void Database::purchaseWithCard(int userId, int cardAccountId, long long cents,
                                const std::string& merchant) {
    if (cents <= 0 || cents > 1000000000LL)
        throw std::runtime_error("Enter a valid purchase amount.");
    if (merchant.empty() || merchant.size() > 80)
        throw std::runtime_error("Enter a fictional merchant name of 1 to 80 characters.");
    transaction([&] {
        const auto rows = query(
            "SELECT a.user_id,a.balance,a.status,cc.credit_limit_cents,cc.status,"
            "cc.statement_balance_cents FROM accounts a "
            "JOIN account_products p ON p.id=a.product_id "
            "JOIN credit_card_details cc ON cc.account_id=a.id WHERE a.id=? AND p.category='credit'",
            {std::to_string(cardAccountId)});
        if (rows.empty() || std::stoi(rows[0][0]) != userId)
            throw std::runtime_error("Credit card does not belong to this customer.");
        if (rows[0][2] != "Active" || rows[0][4] != "Active")
            throw std::runtime_error("Unlock the active credit card before making a purchase.");
        const long long outstanding = Number(rows[0][1]);
        const long long creditLimit = Number(rows[0][3]);
        if (cents > creditLimit - outstanding)
            throw std::runtime_error("Purchase exceeds the available fictional credit.");
        const long long newBalance = outstanding + cents;
        query("UPDATE accounts SET balance=? WHERE id=?",
              {std::to_string(newBalance), std::to_string(cardAccountId)});
        query(
            "UPDATE credit_card_details SET statement_balance_cents=?,minimum_payment_cents=? "
            "WHERE account_id=?",
            {std::to_string(Number(rows[0][5]) + cents),
             std::to_string(MinimumPayment(Number(rows[0][5]) + cents)),
             std::to_string(cardAccountId)});
        query(
            "INSERT INTO transactions(sender,receiver,amount,kind,message) "
            "VALUES(?,NULL,?,'CARD_PURCHASE',?)",
            {std::to_string(cardAccountId), std::to_string(cents), merchant});
    });
}

// Debits a deposit account and reduces card debt.
void Database::payCreditCard(int userId, int sourceAccountId, int cardAccountId,
                             long long cents, const std::string& message) {
    if (sourceAccountId == cardAccountId || cents <= 0 || cents > 1000000000LL)
        throw std::runtime_error("Enter a valid credit-card payment amount.");
    if (message.size() > 120)
        throw std::runtime_error("Payment messages must be 120 characters or fewer.");
    transaction([&] {
        const auto source = query(
            "SELECT a.user_id,a.balance,a.status,p.category,a.daily_transfer_limit_cents,"
            "COALESCE(a.matures_at,'') FROM accounts a "
            "JOIN account_products p ON p.id=a.product_id WHERE a.id=?",
            {std::to_string(sourceAccountId)});
        const auto card = query(
            "SELECT a.user_id,a.balance,a.status,cc.status,cc.statement_balance_cents "
            "FROM accounts a JOIN account_products p ON p.id=a.product_id "
            "JOIN credit_card_details cc ON cc.account_id=a.id "
            "WHERE a.id=? AND p.category='credit'",
            {std::to_string(cardAccountId)});
        if (source.empty() || std::stoi(source[0][0]) != userId ||
            source[0][3] == "credit" || source[0][2] != "Active")
            throw std::runtime_error("Select an active deposit account owned by this customer.");
        if (card.empty() || std::stoi(card[0][0]) != userId)
            throw std::runtime_error("Credit card does not belong to this customer.");
        if (card[0][2] != "Active")
            throw std::runtime_error("The credit card account is not active.");
        if (source[0][3] == "fixed_deposit") {
            const auto matured = query(
                "SELECT CASE WHEN matures_at IS NOT NULL AND date(matures_at)<=date('now') "
                "THEN 1 ELSE 0 END FROM accounts WHERE id=?",
                {std::to_string(sourceAccountId)});
            if (matured.empty() || matured[0][0] != "1")
                throw std::runtime_error("This fixed deposit is locked until maturity.");
        }
        const long long currentBalance = Number(source[0][1]);
        const long long outstanding = Number(card[0][1]);
        if (cents > currentBalance)
            throw std::runtime_error("Insufficient funds for the credit-card payment.");
        if (cents > outstanding)
            throw std::runtime_error("Payment cannot exceed the outstanding card balance.");
        const long long dailyLimit = Number(source[0][4]);
        const auto used = query(
            "SELECT COALESCE(SUM(amount),0) FROM transactions WHERE sender=? "
            "AND date(stamp)=date('now') AND kind IN ('TRANSFER','CARD_PAYMENT')",
            {std::to_string(sourceAccountId)});
        if (dailyLimit > 0 && Number(used[0][0]) > dailyLimit - cents)
            throw std::runtime_error("This payment exceeds the source account's remaining daily limit.");

        const long long newOutstanding = outstanding - cents;
        const long long newStatement = std::max(0LL, Number(card[0][4]) - cents);
        query("UPDATE accounts SET balance=balance-? WHERE id=?",
              {std::to_string(cents), std::to_string(sourceAccountId)});
        query("UPDATE accounts SET balance=? WHERE id=?",
              {std::to_string(newOutstanding), std::to_string(cardAccountId)});
        query(
            "UPDATE credit_card_details SET statement_balance_cents=?,minimum_payment_cents=? "
            "WHERE account_id=?",
            {std::to_string(newStatement), std::to_string(MinimumPayment(newStatement)),
             std::to_string(cardAccountId)});
        query(
            "INSERT INTO transactions(sender,receiver,amount,kind,message) "
            "VALUES(?,?,?,'CARD_PAYMENT',?)",
            {std::to_string(sourceAccountId), std::to_string(cardAccountId),
             std::to_string(cents), message});
    });
}

// Updates an owned card's Active or locked status.
void Database::setCardLocked(int userId, int cardAccountId, bool locked) {
    transaction([&] {
        query(
            "UPDATE credit_card_details SET status=? WHERE account_id=? AND EXISTS "
            "(SELECT 1 FROM accounts WHERE accounts.id=credit_card_details.account_id AND user_id=?)",
            {locked ? "Locked" : "Active", std::to_string(cardAccountId),
             std::to_string(userId)});
        if (sqlite3_changes(db) != 1)
            throw std::runtime_error("Credit card does not belong to this customer.");
        query(
            "INSERT INTO security_logs(user_id,account_id,event_type,action) "
            "VALUES(?,?,'CARD_STATUS',?)",
            {std::to_string(userId), std::to_string(cardAccountId),
             locked ? "Fictional training card locked" : "Fictional training card unlocked"});
    });
}
