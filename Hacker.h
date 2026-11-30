// Declares the console training interface.
#pragma once
#include "Database.h"
// Provides the console training workflow for fictional customer records.
class Hacker {
    Database& db;
public:
    // Stores the database used by the console training interface.
    explicit Hacker(Database& d):db(d){}
    // Runs the authorized console training menu.
    void run();
};
