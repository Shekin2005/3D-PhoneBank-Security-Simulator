// Declares the console banking interface.
#pragma once
#include "Database.h"
// Provides a text-based menu for customer banking actions.
class Bank {
    Database& db;
    // Runs a logged-in customer menu and all of its banking actions.
    void session(int);
public:
    // Stores the database used by the console bank interface.
    explicit Bank(Database& d):db(d){}
    // Runs the console registration, login, and logout loop.
    void run();
};
