# 3D PhoneBank Security Simulator

A C++17 desktop application that combines a fictional banking simulator with a 3D desk, an interactive smartphone, a workstation, and a local cybersecurity training lab. The phone and workstation each have a separate interactive control panel, while their 3D device screens mirror the same application state.

> **Training project only.** Customer names, accounts, cards, money, purchases, transfers, and security exercises are fictional. The application does not connect to real banks, payment networks, or external pentest targets. Do not put real customer information or credentials in the simulator.

## What the application does

- Renders a raylib 3D desk with a smartphone and computer workstation.
- Shows the 3D environment on the left and a larger, interactive Phone or Workstation panel on the right.
- Supports overview, phone-focus, and workstation-focus camera modes, plus orbit, zoom, and fullscreen controls.
- Provides a phone unlock screen, customer registration and login, and a banking dashboard.
- Supports multiple fictional chequing, savings, fixed-deposit, and credit-card accounts for one customer.
- Saves accounts, recipients, transactions, security events, and training changes in SQLite.
- Offers internal transfers, saved-recipient transfers, fictional card purchases and payments, transaction history, and account settings.
- Provides an authorized training workstation with customer selection, account inspection, security logs, and explicitly confirmed balance exercises.
- Includes a guided security-testing interface, terminal output, and text security reports.
- Can also run a text-based banking interface with `--console`.

## Technology

| Component | Purpose |
| --- | --- |
| C++17 | Application, UI, database, and training logic |
| raylib | Window, input, 2D controls, textures, and 3D rendering |
| SQLite | Local persistent customer and banking data |
| OpenSSL Crypto | Salted PBKDF2-SHA256 password hashing and secure random values |
| CMake | Build configuration and test registration |
| CTest | Runs the database integration test executable |

## Build and run on Windows

The following instructions use the **MSYS2 UCRT64** environment. Install MSYS2, open its **UCRT64** terminal, then install the compiler and libraries:

```sh
pacman -S --needed \
  mingw-w64-ucrt-x86_64-toolchain \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-raylib \
  mingw-w64-ucrt-x86_64-sqlite3 \
  mingw-w64-ucrt-x86_64-openssl
```

In that terminal, change to the project directory and configure/build:

```sh
cd "/c/Users/<your-user>/OneDrive/Documents/<path-to-project>/PhoneBankSimulator"
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64
cmake --build build --parallel
```

Run the graphical application:

```sh
./build/PhoneBank.exe
```

Run the console banking interface instead:

```sh
./build/PhoneBank.exe --console
```

The project requires CMake 3.16 or later, a C++17 compiler, raylib with its CMake package, SQLite, and OpenSSL Crypto. CMake locates SQLite and OpenSSL and links the platform libraries required by raylib.

### Run the database tests

Build the test executable and run the registered database flow test:

```sh
cmake --build build --target PhoneBankDatabaseTests --parallel
ctest --test-dir build -R phonebank_database_flows --output-on-failure
```

The database tests create isolated temporary databases; they are not intended to modify the normal customer database.

## Local database setup and safety

The app uses one SQLite file named `bank.db` in its configured data directory. By default, CMake sets `PHONEBANK_DATA_DIR` to the project source directory, so launching `build/PhoneBank.exe` still uses the project-root database rather than creating another database inside `build`.

At startup the application:

1. Resolves and prints the absolute `bank.db` path.
2. Requires both `bank.db` and `schema.sql` to exist in the data directory.
3. Opens the database in read/write mode and applies the schema and any required migration.
4. Creates and integrity-checks a backup before migrating a database with an older schema version.

### Using an existing database

Copy your existing `bank.db` into the project root (or into the configured data directory) before the first launch. Keep a separate backup before testing. The database is deliberately excluded from Git and must not be uploaded to a public repository.

### Starting with a new, empty training database

If you do not have an existing database to preserve, create a blank SQLite file in the project root. With the SQLite command-line tool installed:

```sh
sqlite3 bank.db "PRAGMA user_version=0;"
```

Keep the project's `schema.sql` beside it, then launch the app. Startup creates the schema and configured fictional banking products. Register a fictional customer through the Phone app. **Do not run this step over an existing database**; use the existing file instead.

### Choosing another data directory

To select a different data directory, configure CMake with `-DPHONEBANK_DATA_DIR=<absolute-path>` and build again. That directory must contain the intended `bank.db` and a copy of `schema.sql`. Avoid switching directories unintentionally: separate paths mean separate customer data.

The project `.gitignore` excludes databases, database backups, build output, executables, and environment files. Keep those exclusions in place when publishing changes.

## How the code is organized

### Startup and application modes

- `main.cpp` creates the shared `Database`, then starts either the raylib `Renderer` or the console `Phone` interface.
- `Phone.cpp` and `Bank.cpp` provide the console banking entry point and menus.
- The graphical app and console app both pass the same database interface to their UI and business-logic components.

### Rendering and input

- `Renderer.cpp` owns the window loop, draws the 3D scene, splits the window into the 60% scene and 40% control panel, and routes mouse and keyboard input to the selected surface.
- `Renderer.h` defines the active screen, camera mode, and input surface state.
- `Smartphone3D.cpp` builds and draws the 3D desk, phone, workstation, and related scene objects.
- `CameraController.cpp` handles the overview and device-focus cameras, orbiting, and zoom.
- `UIComponents.cpp` contains reusable drawing, sizing, text-input, and control helpers.
- `Input.h` contains shared input-related declarations.

### Banking and account management

- `BankUI.cpp` and `BankUI.h` implement the phone banking screens: lock/PIN, login, registration, dashboard, account details, product selection, transfers, recipients, card operations, settings, and history.
- `Account.h` defines the account and product data used by the UI and database layer.
- `Transaction.h` defines transaction activity data passed between the database and interfaces.
- `Bank.cpp` implements the retained console banking menus.

### Workstation and local security training

- `HackerUI.cpp` and `HackerUI.h` implement the graphical workstation, guided training, registered-customer selection, balance exercises, audit evidence, and manual terminal workflow.
- `Hacker.cpp` provides the console training workflow.
- `PentestTerminal.cpp` and `PentestTerminal.h` implement terminal input, command history, output, and the supported training commands.
- `CommandRunner.cpp` and `CommandRunner.h` restrict and run the documented local test commands.
- `SecurityTester.cpp` performs the supported application security checks.
- `SecurityReport.cpp` formats and writes security-test reports.
- These tools are limited to the fictional local application and its loopback API; the terminal is not a general operating-system shell.

### Data and local API

- `Database.cpp` and `Database.h` own the SQLite connection, schema migration, parameterized queries, transactions, password verification, and banking operations.
- `schema.sql` defines the tables, constraints, indexes, and fictional account products.
- `ApiServer.cpp` and `ApiServer.h` implement the authenticated local HTTP API, bound to `127.0.0.1:48731`.
- `tests/DatabaseTests.cpp` exercises registration, login, account products, transfers, recipients, card flows, training changes, migration, and persistence against isolated databases.

## Database design and banking rules

The schema separates customer identity from accounts so a customer can hold multiple products under one login. Important tables include:

| Table | Contents |
| --- | --- |
| `users` | Customer name, unique username, salt, and password hash |
| `account_products` | Product names, categories, benefits, terms, and configured rates/fees/limits |
| `transfer_limits` | Product-level daily transfer limits |
| `accounts` | Customer-owned accounts, unique account numbers, nicknames, balances, status, and product settings |
| `credit_card_details` | Fictional cardholder, masked-number source digits, expiry, limit, status, statement, and payment details |
| `saved_recipients` | Customer-owned recipient links and nicknames |
| `transactions` | Transfer, purchase, and payment activity |
| `security_logs` | Authentication, security-test, and training events |
| `training_changes` | Before/after balances and restoration state for confirmed training exercises |

Important implementation choices:

- Passwords are stored as salted PBKDF2-SHA256 hashes, never as plain text.
- Usernames are checked case-insensitively during sign-in, and registration rejects case-only duplicates.
- Monetary amounts are stored as integer cents to avoid floating-point balance arithmetic.
- Registration and balance/transfer operations use SQLite transactions so partial changes are rolled back on failure.
- Transfers validate account ownership, active status, available balance, and configured limits before updating balances and recording activity.
- Credit purchases increase card debt and reduce available credit; card payments move funds from an owned deposit account and reduce the debt. Credit limits are not counted as deposit balances.
- New deposit accounts start at zero. Funding them requires a separate transfer or deposit operation.
- Training balance changes require an explicit confirmation, are recorded with audit evidence, and are not automatically restored.

The seeded product configuration includes Everyday Chequing, Regular Savings, High-Interest Savings, Student Chequing, Mastercard Standard, Mastercard Gold, Mastercard Platinum, and Fixed Deposit. Product settings are stored in the database rather than duplicated across UI screens. Fixed deposits support 3-, 6-, and 12-month terms.

## Using the application

### Phone and banking

1. Select **Phone** in the top navigation.
2. Unlock the fictional phone using the local training PIN `1234`.
3. Register a fictional customer or sign in with an existing customer.
4. Use the dashboard to open accounts, view account details and history, manage saved recipients, make transfers, or use fictional credit-card features.
5. Account state is loaded from the shared SQLite database; the 3D phone screen mirrors the separate panel.

### Workstation

1. Select **Workstation** in the top navigation.
2. Explicitly authorize the fictional local training lab.
3. Choose Guided or Manual mode.
4. Guided mode loads registered customers and their current accounts directly from SQLite.
5. Review balances, credential-security status, transactions, and security logs, or perform a confirmed fictional balance exercise.
6. Use **Restore Last Modification** only when you intentionally want to restore the most recent eligible training change.

### Camera and window controls

- **Overview** frames the full desk.
- **Phone** focuses the smartphone in the 3D viewport.
- **Workstation** focuses the computer in the 3D viewport.
- Right-drag inside the 3D viewport to orbit; use the mouse wheel to zoom.
- Press **F11** to toggle fullscreen and **Escape** to return to the overview.
- Resize the window; the scene and panel layout are recalculated from the current window size.

## Local HTTP API

The graphical application starts a small HTTP server on loopback port `48731`; it is stopped when the application closes. It is not intended to be exposed to a network.

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/` or `/health` | Local health check |
| `POST` | `/api/login` | Verify credentials and return an in-memory bearer token |
| `POST` | `/api/logout` | Revoke the authenticated session token |
| `GET` | `/api/customers` | Return registered fictional customer identities |
| `GET` | `/api/accounts` | Return the authenticated customer's accounts and product/card details |
| `GET` | `/api/transactions` | Return the authenticated customer's recent transaction activity |
| `GET` | `/api/security/logs` | Return recent security-log events |
| `POST` | `/api/transfers` | Validate and process an authenticated account transfer |

Except for the health check and login endpoint, API routes require a valid session token. The listener binds to `127.0.0.1`; do not change this to a public interface without a separate security review.

## Notes and limitations

- All balances, interest, fees, card details, and transactions are simulated. No real money is moved.
- The workstation's security checks target the application's own local API. They are not for scanning external systems.
- Database files are local user data, not source code. Back them up privately and never commit or upload them.
- This README describes the current implementation; it is not a statement that every feature has been visually tested on every screen size or device.
