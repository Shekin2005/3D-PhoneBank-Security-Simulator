// Declares the local security assessment report writer.
#pragma once

#include "CommandRunner.h"
#include "Database.h"
#include "SecurityTester.h"
#include <string>
#include <vector>

// Writes local security-check results and tool output to a report file.
class SecurityReport {
public:
    // Stores the database used for report metadata and logging.
    explicit SecurityReport(Database& database);
    // Writes a UTC-timestamped text report and records its path.
    bool Write(const std::vector<SecurityCheckResult>& checks,
               const std::vector<CommandResult>& commands,
               std::string& outputPath, std::string& error) const;

private:
    Database& db;
};
