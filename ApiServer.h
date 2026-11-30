// Declares the loopback HTTP server and its request-handling interface.
#pragma once

#include "Database.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

// Owns the loopback HTTP listener and routes requests to the banking database.
class ApiServer {
public:
    static constexpr unsigned short DefaultPort = 48731;

    // Initializes the loopback API around a database and port.
    explicit ApiServer(Database& database, unsigned short port = DefaultPort);
    // Stops the listener before the server object is destroyed.
    ~ApiServer();
    ApiServer(const ApiServer&) = delete;
    ApiServer& operator=(const ApiServer&) = delete;

    // Opens the listener and starts the accept loop.
    bool Start();
    // Stops the listener and joins the accept thread.
    void Stop();
    // Reports whether the listener is running.
    bool IsRunning() const;
    // Returns the configured loopback port.
    unsigned short Port() const;
    // Returns the latest server status text.
    std::string Status() const;

private:
    struct Request;
    struct Response;

    // Accepts and dispatches incoming loopback clients.
    void AcceptLoop();
    // Reads one HTTP request and sends its response.
    void HandleClient(std::uintptr_t socket);
    // Routes a parsed request to the matching API operation.
    Response Route(const Request& request);
    // Resolves a bearer token to its authenticated user ID.
    int SessionUser(const Request& request) const;
    // Atomically records a listener status message.
    void SetStatus(const std::string& status);

    Database& db;
    unsigned short port;
    std::atomic<bool> running{false};
    std::uintptr_t listener = static_cast<std::uintptr_t>(-1);
    std::thread serverThread;
    mutable std::mutex sessionsMutex;
    std::unordered_map<std::string, int> sessions;
    mutable std::mutex statusMutex;
    std::string status = "API server stopped";
    bool winsockStarted = false;
};
