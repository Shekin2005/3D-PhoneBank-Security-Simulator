#pragma once
#include "../Database.h"
#include <utility>

class BrowserChecks {
    Database& db;
    std::vector<std::string> results, pending;
public:
    explicit BrowserChecks(Database& database) : db(database) {}
    bool IsBusy() const { return false; }
    std::string Status() const { return results.empty() ? "Ready" : "Checks completed"; }
    std::vector<std::string> DrainOutput() { return std::exchange(pending, {}); }
    bool RunChecks() {
        results.clear();
        const bool intact = db.query("PRAGMA integrity_check") == Rows{{"ok"}};
        const bool linked = db.query("PRAGMA foreign_key_check").empty();
        const bool positive = db.query("SELECT id FROM transactions WHERE amount IS NULL OR amount <= 0 LIMIT 1").empty();
        auto record = [&](const char* name, bool passed) {
            results.push_back(std::string(passed ? "PASS  " : "FAIL  ") + name);
        };
        record("SQLite file integrity", intact);
        record("Referenced account and customer records", linked);
        record("Positive recorded transaction amounts", positive);
        pending.insert(pending.end(), results.begin(), results.end());
        return true;
    }
    bool GenerateReport() {
        if (results.empty()) RunChecks();
        pending.push_back("Most recent database check results");
        pending.insert(pending.end(), results.begin(), results.end());
        return true;
    }
};
