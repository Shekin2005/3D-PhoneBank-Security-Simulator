// Declares local security checks and their result records.
#pragma once

#include "ApiServer.h"
#include "Database.h"
#include <string>
#include <vector>

// Stores the outcome and details of one local security check.
struct SecurityCheckResult {
    std::string name;
    std::string status;
    std::string details;
    long long durationMs = 0;
};

// Checks the application's local API and database safeguards.
class SecurityTester {
public:
    // Initializes the local database and API test dependencies.
    SecurityTester(Database& database, ApiServer& apiServer);
    // Runs loopback API and database safety checks.
    std::vector<SecurityCheckResult> Run();

private:
    Database& db;
    ApiServer& api;
};
