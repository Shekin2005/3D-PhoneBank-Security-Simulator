// Defines the transaction record used by the database layer.
#pragma once
#include <string>
// Internal account-transfer data used by database operations.
struct Transaction { int sender,receiver; long long cents; std::string kind; };
