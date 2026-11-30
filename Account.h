// Defines the records used to display accounts, products, recipients, and activity.
#pragma once
#include <string>

// Persisted account state plus product and card presentation fields.
struct Account {
    int id = 0;
    int user = 0;
    std::string number;
    std::string type;
    std::string category;
    std::string nickname;
    std::string status;
    std::string openedAt;
    std::string maturesAt;
    std::string cardholderName;
    std::string maskedCardNumber;
    std::string expiryDate;
    std::string cardStatus;
    std::string paymentDueDate;
    long long cents = 0;
    long long dailyTransferLimitCents = 0;
    long long annualInterestBps = 0;
    long long monthlyFeeCents = 0;
    long long creditLimitCents = 0;
    long long statementBalanceCents = 0;
    long long minimumPaymentCents = 0;
    int termMonths = 0;
};

// Describes an account product and its rates, limits, and terms.
struct AccountProduct {
    std::string code;
    std::string name;
    std::string category;
    std::string benefits;
    std::string terms;
    long long dailyTransferLimitCents = 0;
    long long annualInterestBps = 0;
    long long monthlyFeeCents = 0;
    long long creditLimitCents = 0;
    bool requiresTerm = false;
};

// Combines a recipient account with its customer identity.
struct RecipientAccount {
    Account account;
    std::string customerName;
    std::string username;
};

// Stores a customer's saved external recipient and account details.
struct SavedRecipient {
    int id = 0;
    int accountId = 0;
    std::string nickname;
    std::string customerName;
    std::string username;
    std::string accountNumber;
    std::string accountName;
    std::string accountStatus;
};

// Represents one banking activity item for account history.
struct TransactionActivity {
    int id = 0;
    std::string timestamp;
    std::string kind;
    std::string message;
    std::string fromAccountNumber;
    std::string toAccountNumber;
    std::string fromName;
    std::string toName;
    long long amountCents = 0;
};

// Records a reversible fictional balance adjustment.
struct TrainingChange {
    int id = 0;
    int userId = 0;
    int accountId = 0;
    std::string accountNumber;
    std::string username;
    std::string customerName;
    std::string accountType;
    std::string modificationType;
    std::string timestamp;
    long long amountCents = 0;
    long long oldBalanceCents = 0;
    long long newBalanceCents = 0;
};
