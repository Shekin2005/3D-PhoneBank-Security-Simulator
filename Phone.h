// Declares the console phone interface.
#pragma once
#include "Bank.h"
#include "Hacker.h"
// Provides the console phone lock screen and launches its applications.
class Phone {
    Bank bank;
    Hacker lab;
public:
    // Initializes the phone's bank and training applications.
    explicit Phone(Database& d):bank(d),lab(d){}
    // Runs the lock screen and launches the two console applications.
    void run();
};
