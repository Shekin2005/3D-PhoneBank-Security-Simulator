// Implements writing reports from local security-check evidence.
#include "SecurityReport.h"
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
// Builds a UTC filename timestamp so repeated reports do not share names.
std::string SafeFilenameTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    std::ostringstream name;
    name << std::put_time(&utc, "%Y%m%d-%H%M%S");
    return name.str();
}
}

// Stores the database used to timestamp and log the report.
SecurityReport::SecurityReport(Database& database) : db(database) {}

// Writes all actual checks and tool runs to a local assessment report.
bool SecurityReport::Write(const std::vector<SecurityCheckResult>& checks,
                           const std::vector<CommandResult>& commands,
                           std::string& outputPath, std::string& error) const {
    try {
        const std::filesystem::path folder("security-reports");
        std::filesystem::create_directories(folder);
        const std::filesystem::path report = folder / ("assessment-" + SafeFilenameTimestamp() + ".txt");
        std::ofstream file(report, std::ios::out | std::ios::binary);
        if (!file) {
            error = "Could not create the security report file.";
            return false;
        }
        const auto stamp = db.query("SELECT CURRENT_TIMESTAMP");
        file << "PhoneBankSimulator local security assessment\n"
             << "Scope: owned API on 127.0.0.1:" << ApiServer::DefaultPort << "\n"
             << "Generated (UTC): " << (stamp.empty() ? "unknown" : stamp[0][0]) << "\n\n"
             << "ACTUAL LOCAL SECURITY CHECKS\n";
        for (const auto& check : checks) {
            file << '[' << check.status << "] " << check.name << " ("
                 << check.durationMs << " ms)\n  " << check.details << "\n";
        }
        file << "\nFIXED-TARGET TOOL RUNS\n";
        if (commands.empty()) file << "No fixed-target tools were executed in this assessment.\n";
        for (const auto& command : commands) {
            file << '[' << (command.executed ? "EXECUTED" : "NOT RUN") << "] "
                 << command.tool << "\n"
                 << "Command: " << (command.command.empty() ? "(not available)" : command.command) << "\n"
                 << "Exit status: " << command.exitCode << "\n"
                 << "Duration: " << command.durationMs << " ms\n";
            if (!command.error.empty()) file << "Error: " << command.error << "\n";
            if (!command.output.empty()) file << "Output:\n" << command.output << "\n";
        }
        file.flush();
        if (!file) {
            error = "Could not finish writing the security report.";
            return false;
        }
        outputPath = report.string();
        db.query("INSERT INTO security_logs(action) VALUES(?)",
                 {"Security assessment report generated: " + outputPath});
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}
