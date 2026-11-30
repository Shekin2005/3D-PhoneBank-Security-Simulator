PRAGMA foreign_keys=ON;
CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    username TEXT UNIQUE NOT NULL,
    salt TEXT NOT NULL,
    password_hash TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS account_products (
    id INTEGER PRIMARY KEY,
    code TEXT NOT NULL UNIQUE,
    name TEXT NOT NULL,
    category TEXT NOT NULL CHECK(category IN ('chequing','savings','credit','fixed_deposit')),
    benefits TEXT NOT NULL,
    terms TEXT NOT NULL,
    annual_interest_bps INTEGER NOT NULL DEFAULT 0 CHECK(annual_interest_bps >= 0),
    monthly_fee_cents INTEGER NOT NULL DEFAULT 0 CHECK(monthly_fee_cents >= 0),
    credit_limit_cents INTEGER NOT NULL DEFAULT 0 CHECK(credit_limit_cents >= 0),
    requires_term INTEGER NOT NULL DEFAULT 0 CHECK(requires_term IN (0,1))
);
CREATE TABLE IF NOT EXISTS transfer_limits (
    product_id INTEGER PRIMARY KEY REFERENCES account_products(id),
    daily_limit_cents INTEGER NOT NULL CHECK(daily_limit_cents >= 0)
);
CREATE TABLE IF NOT EXISTS accounts (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id INTEGER NOT NULL REFERENCES users(id),
    product_id INTEGER NOT NULL REFERENCES account_products(id),
    account_number TEXT NOT NULL UNIQUE,
    nickname TEXT NOT NULL,
    balance INTEGER NOT NULL DEFAULT 0 CHECK(balance >= 0),
    daily_transfer_limit_cents INTEGER NOT NULL DEFAULT 0 CHECK(daily_transfer_limit_cents >= 0),
    annual_interest_bps INTEGER NOT NULL DEFAULT 0 CHECK(annual_interest_bps >= 0),
    monthly_fee_cents INTEGER NOT NULL DEFAULT 0 CHECK(monthly_fee_cents >= 0),
    credit_limit_cents INTEGER NOT NULL DEFAULT 0 CHECK(credit_limit_cents >= 0),
    status TEXT NOT NULL DEFAULT 'Active' CHECK(status IN ('Active','Closed')),
    opened_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    term_months INTEGER NOT NULL DEFAULT 0 CHECK(term_months IN (0,3,6,12)),
    matures_at TEXT
);
CREATE TABLE IF NOT EXISTS credit_card_details (
    account_id INTEGER PRIMARY KEY REFERENCES accounts(id),
    cardholder_name TEXT NOT NULL,
    last_four TEXT NOT NULL CHECK(length(last_four) = 4),
    expiry_date TEXT NOT NULL,
    credit_limit_cents INTEGER NOT NULL CHECK(credit_limit_cents > 0),
    annual_interest_bps INTEGER NOT NULL CHECK(annual_interest_bps >= 0),
    status TEXT NOT NULL DEFAULT 'Active' CHECK(status IN ('Active','Locked')),
    statement_balance_cents INTEGER NOT NULL DEFAULT 0 CHECK(statement_balance_cents >= 0),
    minimum_payment_cents INTEGER NOT NULL DEFAULT 0 CHECK(minimum_payment_cents >= 0),
    payment_due_date TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS saved_recipients (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    owner_user_id INTEGER NOT NULL REFERENCES users(id),
    destination_account_id INTEGER NOT NULL REFERENCES accounts(id),
    nickname TEXT NOT NULL,
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE(owner_user_id,destination_account_id)
);
CREATE TABLE IF NOT EXISTS transactions (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    sender INTEGER REFERENCES accounts(id),
    receiver INTEGER REFERENCES accounts(id),
    amount INTEGER NOT NULL CHECK(amount > 0),
    stamp TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    kind TEXT NOT NULL DEFAULT 'TRANSFER',
    message TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS security_logs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id INTEGER REFERENCES users(id),
    account_id INTEGER REFERENCES accounts(id),
    event_type TEXT NOT NULL DEFAULT 'SECURITY',
    action TEXT NOT NULL,
    stamp TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
CREATE TABLE IF NOT EXISTS training_changes (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    user_id INTEGER REFERENCES users(id),
    account_id INTEGER NOT NULL REFERENCES accounts(id),
    modification_type TEXT NOT NULL DEFAULT 'ADJUSTMENT',
    amount INTEGER NOT NULL DEFAULT 0 CHECK(amount >= 0),
    old_balance INTEGER NOT NULL,
    new_balance INTEGER NOT NULL,
    restored INTEGER NOT NULL DEFAULT 0 CHECK(restored IN (0,1)),
    stamp TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
INSERT OR IGNORE INTO account_products
    (code,name,category,benefits,terms,annual_interest_bps,monthly_fee_cents,credit_limit_cents,requires_term)
VALUES
    ('everyday_chequing','Everyday Chequing','chequing','Everyday deposits and transfers','Fictional account with a $5,000 daily transfer limit.',0,0,0,0),
    ('regular_savings','Regular Savings','savings','Flexible savings with simulated annual interest','Fictional account; 1.5% simulated annual interest.',150,0,0,0),
    ('high_interest_savings','High-Interest Savings','savings','Higher simulated savings rate','Fictional account; 3.5% simulated annual interest.',350,0,0,0),
    ('student_chequing','Student Chequing','chequing','No monthly fee for student training accounts','Fictional account with a $2,000 daily transfer limit and no monthly fee.',0,0,0,0),
    ('mastercard_standard','Mastercard Standard','credit','Entry-level fictional training credit card','Fictional card; no real payment network or credential.',1999,0,200000,0),
    ('mastercard_gold','Mastercard Gold','credit','Higher fictional training credit limit','Fictional card; no real payment network or credential.',1899,0,500000,0),
    ('mastercard_platinum','Mastercard Platinum','credit','Highest fictional training credit limit','Fictional card; no real payment network or credential.',1799,0,1000000,0),
    ('fixed_deposit','Fixed Deposit Account','fixed_deposit','Simulated fixed-term savings','Fictional account with selectable 3, 6, or 12 month terms.',400,0,0,1);
INSERT OR IGNORE INTO transfer_limits(product_id,daily_limit_cents)
SELECT id, CASE code
    WHEN 'everyday_chequing' THEN 500000
    WHEN 'student_chequing' THEN 200000
    WHEN 'regular_savings' THEN 1000000
    WHEN 'high_interest_savings' THEN 1000000
    WHEN 'fixed_deposit' THEN 1000000
    ELSE 0
END
FROM account_products
WHERE code IN ('everyday_chequing','student_chequing','regular_savings','high_interest_savings','fixed_deposit');
