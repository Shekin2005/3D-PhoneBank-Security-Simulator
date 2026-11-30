// Declares the local security tool runner and its result records.
#pragma once

#include <chrono>
#include <string>

// Lists the fixed local tools supported by the training interface.
enum class SecurityTool {
    Nmap,
    Curl,
    Nikto
};

// Stores a tool's command, output, status, and timing.
struct CommandResult {
    std::string tool;
    std::string command;
    std::string output;
    std::string error;
    long long durationMs = 0;
    int exitCode = -1;
    bool executed = false;
    bool timedOut = false;
};

// Runs the supported local security tools and captures bounded results.
class CommandRunner {
public:
    // Configures the fixed loopback port used by local tools.
    explicit CommandRunner(unsigned short localPort);
    // Starts one allowlisted tool against the local application port.
    CommandResult RunLocalTool(SecurityTool tool) const;

private:
    unsigned short port;
};
