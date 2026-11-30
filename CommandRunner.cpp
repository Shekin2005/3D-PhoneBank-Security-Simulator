// Implements bounded execution and output capture for local security tools.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "CommandRunner.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <sstream>
#include <vector>

namespace {
constexpr DWORD ProcessTimeoutMs = 35000;
constexpr size_t MaxOutputBytes = 65536;

// Finds an executable on the Windows search path.
std::wstring FindExecutable(const std::wstring& name) {
    std::vector<wchar_t> path(32768);
    const DWORD length = SearchPathW(nullptr, name.c_str(), nullptr,
                                     static_cast<DWORD>(path.size()), path.data(), nullptr);
    if (length == 0 || length >= path.size()) return {};
    return std::wstring(path.data(), length);
}

// Wraps a Windows command-line value in quotes and escapes embedded quotes.
std::wstring Quote(const std::wstring& value) {
    std::wstring quoted = L"\"";
    for (wchar_t ch : value) {
        if (ch == L'"') quoted += L'\\';
        quoted += ch;
    }
    quoted += L'"';
    return quoted;
}

// Converts Windows wide text into UTF-8 for display.
std::string Narrow(const std::wstring& value) {
    if (value.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(),
                                         static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                        result.data(), size, nullptr, nullptr);
    return result;
}

// Returns the display name for a supported security tool.
std::string ToolName(SecurityTool tool) {
    switch (tool) {
    case SecurityTool::Nmap: return "Nmap";
    case SecurityTool::Curl: return "curl";
    case SecurityTool::Nikto: return "Nikto";
    }
    return "unknown";
}

// Stores the executable and fixed arguments for one local tool.
// Holds a tool executable and its fixed command-line arguments.
struct Invocation {
    std::wstring executable;
    std::wstring arguments;
};

// Builds a fixed command that targets only the application's local API.
Invocation MakeInvocation(SecurityTool tool, unsigned short port) {
    const std::wstring portText = std::to_wstring(port);
    switch (tool) {
    case SecurityTool::Nmap:
        return {FindExecutable(L"nmap.exe"),
                L"-sT -Pn --open -p " + portText +
                L" --host-timeout 15s 127.0.0.1"};
    case SecurityTool::Curl:
        return {FindExecutable(L"curl.exe"),
                L"--silent --show-error --max-time 5 --include http://127.0.0.1:" +
                portText + L"/health"};
    case SecurityTool::Nikto: {
        const std::wstring exe = FindExecutable(L"nikto.exe");
        if (!exe.empty()) {
            return {exe, L"-host http://127.0.0.1:" + portText +
                         L" -maxtime 30s -nointeractive"};
        }
        const std::wstring script = FindExecutable(L"nikto.pl");
        const std::wstring perl = FindExecutable(L"perl.exe");
        if (!script.empty() && !perl.empty()) {
            return {perl, Quote(script) + L" -host http://127.0.0.1:" + portText +
                          L" -maxtime 30s -nointeractive"};
        }
        return {};
    }
    }
    return {};
}

// Appends output without exceeding the configured capture limit.
void AppendOutput(std::string& output, const char* data, size_t count, bool& truncated) {
    const size_t available = output.size() < MaxOutputBytes ? MaxOutputBytes - output.size() : 0;
    const size_t kept = std::min(available, count);
    output.append(data, kept);
    if (kept < count) truncated = true;
}
}

// Stores the fixed loopback port for tool commands.
CommandRunner::CommandRunner(unsigned short localPort) : port(localPort) {}

// Runs one allowlisted tool with timeout and output capture.
CommandResult CommandRunner::RunLocalTool(SecurityTool tool) const {
    CommandResult result;
    result.tool = ToolName(tool);
    const Invocation invocation = MakeInvocation(tool, port);
    if (invocation.executable.empty()) {
        result.error = result.tool + " was not found on PATH. No command was started.";
        return result;
    }
    result.command = Narrow(Quote(invocation.executable) + L" " + invocation.arguments);

    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &security, 0)) {
        result.error = "Could not create an output pipe (Windows error " +
                       std::to_string(GetLastError()) + ").";
        return result;
    }
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    SECURITY_ATTRIBUTES nullSecurity{};
    nullSecurity.nLength = sizeof(nullSecurity);
    nullSecurity.bInheritHandle = TRUE;
    HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &nullSecurity, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullInput == INVALID_HANDLE_VALUE) {
        result.error = "Could not prepare standard input for " + result.tool + ".";
        CloseHandle(writePipe);
        CloseHandle(readPipe);
        return result;
    }
    startup.hStdInput = nullInput;
    startup.hStdOutput = writePipe;
    startup.hStdError = writePipe;
    PROCESS_INFORMATION process{};
    std::wstring commandLine = Quote(invocation.executable) + L" " + invocation.arguments;
    const BOOL created = CreateProcessW(invocation.executable.c_str(), commandLine.data(),
                                        nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                        nullptr, nullptr, &startup, &process);
    CloseHandle(nullInput);
    CloseHandle(writePipe);
    if (!created) {
        result.error = "Could not start " + result.tool + " (Windows error " +
                       std::to_string(GetLastError()) + ").";
        CloseHandle(readPipe);
        return result;
    }

    result.executed = true;
    const auto started = std::chrono::steady_clock::now();
    bool truncated = false;
    std::array<char, 4096> buffer{};
    for (;;) {
        DWORD available = 0;
        if (PeekNamedPipe(readPipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
            DWORD read = 0;
            const DWORD request = std::min<DWORD>(available, static_cast<DWORD>(buffer.size()));
            if (ReadFile(readPipe, buffer.data(), request, &read, nullptr) && read > 0)
                AppendOutput(result.output, buffer.data(), read, truncated);
        }

        const DWORD wait = WaitForSingleObject(process.hProcess, 15);
        if (wait == WAIT_OBJECT_0) {
            DWORD availableAfterExit = 0;
            if (!PeekNamedPipe(readPipe, nullptr, 0, nullptr, &availableAfterExit, nullptr) ||
                availableAfterExit == 0) break;
        } else if (wait == WAIT_FAILED) {
            result.error = "Waiting for " + result.tool + " failed (Windows error " +
                           std::to_string(GetLastError()) + ").";
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            break;
        }

        const auto elapsed = std::chrono::steady_clock::now() - started;
        if (std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() >
            ProcessTimeoutMs) {
            result.timedOut = true;
            TerminateProcess(process.hProcess, 124);
            WaitForSingleObject(process.hProcess, 1000);
            result.error = result.tool + " exceeded the local scan time limit and was stopped.";
            break;
        }
    }
    if (result.timedOut || !result.error.empty()) {
        result.exitCode = result.timedOut ? 124 : -1;
    } else {
        DWORD exitCode = 0;
        if (GetExitCodeProcess(process.hProcess, &exitCode))
            result.exitCode = static_cast<int>(exitCode);
        else
            result.error = "Could not read the " + result.tool + " exit status.";
    }
    result.durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started).count();
    if (truncated) {
        result.output += "\n[Output capped at 64 KiB.]";
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CloseHandle(readPipe);
    return result;
}
