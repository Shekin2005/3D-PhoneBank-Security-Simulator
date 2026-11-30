# PhoneBankSimulator

A C++17 banking and cybersecurity training simulator. It uses raylib for a 3D desk with synchronized phone and workstation screens plus separate interactive control panels; SQLite stores fictional local accounts; OpenSSL PBKDF2 protects passwords. The workstation can start a restricted HTTP API bound only to `127.0.0.1:48731`; it has no external-target or general shell execution.

## Windows / MSYS2 UCRT64 setup

Install raylib into the existing UCRT64 toolchain (the existing compiler is not replaced):

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-raylib mingw-w64-ucrt-x86_64-cmake
```

In the UCRT64 terminal, change to this project directory and build:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  main.cpp Phone.cpp Bank.cpp Database.cpp Hacker.cpp \
  ApiServer.cpp PentestTerminal.cpp SecurityTester.cpp SecurityReport.cpp \
  CommandRunner.cpp Renderer.cpp Smartphone3D.cpp BankUI.cpp HackerUI.cpp \
  CameraController.cpp UIComponents.cpp \
  -I/ucrt64/include -L/ucrt64/lib \
  -lraylib -lsqlite3 -lcrypto -lglfw3 -lopengl32 -lgdi32 -lwinmm -lshell32 -lws2_32 \
  -o PhoneBank.exe
./PhoneBank.exe
```

The same build with the full compiler path from Windows PowerShell:

```powershell
& 'C:\c++ complier\ucrt64\bin\g++.exe' -std=c++17 -O2 -Wall -Wextra -Wpedantic `
  main.cpp Phone.cpp Bank.cpp Database.cpp Hacker.cpp ApiServer.cpp `
  PentestTerminal.cpp SecurityTester.cpp SecurityReport.cpp CommandRunner.cpp `
  Renderer.cpp Smartphone3D.cpp BankUI.cpp HackerUI.cpp `
  CameraController.cpp UIComponents.cpp `
  -I'C:\c++ complier\ucrt64\include' -L'C:\c++ complier\ucrt64\lib' `
  -lraylib -lsqlite3 -lcrypto -lglfw3 -lopengl32 -lgdi32 -lwinmm -lshell32 -lws2_32 `
  -o PhoneBank.exe
.\PhoneBank.exe
```

Alternatively, with CMake available in UCRT64:

```sh
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64
cmake --build build
./build/PhoneBank.exe
```

Run the retained text interface with `PhoneBank.exe --console`. CMake configures the executable to use the project-root `bank.db` and `schema.sql`, even when the executable is started from the build directory. Configure `PHONEBANK_DATA_DIR` when generating a build to intentionally select another data directory; it must already contain the database and schema files.

## Using the simulator

- **Dual view:** The 3D desk occupies the left 60% of the window and the interactive Phone or Workstation control panel occupies the right 40%. Use the top buttons to choose the panel and focus the matching device; Overview or Escape shows the complete desk. Right-drag in the 3D view to orbit, use its wheel to zoom, and press F11 for fullscreen.
- **Phone:** Unlock with the local training PIN `1234`, then open Bank App. Register or sign in with fictional details. Account balances, account numbers, and activity are read from the existing database. Transfers are validated and persisted immediately.
- **Banking dashboard:** All customer accounts are loaded from SQLite and grouped into chequing, savings, credit cards, and fixed deposits. Select an account to see its details and activity. New deposit accounts start at $0; fund them only through an existing account.
- **Open New Account:** Select a configurable fictional product, review its benefits, limits, fees, simulated rates, and terms, enter a nickname, then confirm. Fixed deposits allow 3, 6, or 12-month terms.
- **Credit cards:** Fictional Mastercard products show the masked training number, limit, available credit, outstanding/statement balances, payment due date, and simulated rate. Purchases, card locking, and payments from an eligible deposit account are local simulations; no real card credentials or payment network are used.
- **Transfers and recipients:** Transfer between any eligible accounts you own, or add a verified registered customer/account as a saved recipient. Transfers show a confirmation step and enforce ownership, status, funds, and configured daily limits. Recipient changes and transfer activity are saved in SQLite.
- **Console banking:** The `--console` interface lists every account, supports internal transfers and transfers to saved recipients, and displays the customer's persisted activity.
- **Workstation:** Explicitly authorize the local fictional lab, then choose Guided or Manual mode. Guided customer selection reads live registered customers and their actual account numbers/balances from the shared SQLite database. Account information includes every account product and credit availability. Balance training accepts a selected active chequing or savings account, previews dollars/cents, and applies the modification only after confirmation. Every applied adjustment is audited; restoration happens only when explicitly selected.
- **Manual terminal:** Supported commands are `help`, `customers`, `accounts`, `security`, `select <username>`, `inspect`, `account <chequing|savings>`, `simulate <increase|decrease> <dollars>`, `transactions`, `logs`, `restore`, `test`, `scan <nmap|curl|nikto>`, and `report`. This is a command allowlist, not an operating-system shell. Scanner targets and arguments are fixed to this application's loopback API.
- **Security checks and reports:** Checks cover local API health, HTTP security headers, authentication rejection, malformed login input, SQL injection resistance, invalid transfer handling, account ownership authorization, password hashing, and SQLite integrity. Results, timestamps, tool output, execution time, exit status, and errors appear in the terminal and generated `security-reports` text files. Check results and report-generation events are recorded in SQLite `security_logs`.
- **Local API:** `POST /api/login` accepts URL-encoded credentials and returns a temporary bearer token. Authenticated `GET /api/accounts` includes product, status, nickname, balance, transfer-limit, interest, fee, fixed-term, and fictional card fields. `GET /api/transactions` includes transaction kind, message, account numbers, names, and cents. Other routes include `/api/customers`, `/api/security/logs`, `POST /api/transfers`, and `POST /api/logout`. Requests are served only from the loopback-bound listener.
- **Data safety:** Passwords remain PBKDF2-SHA256 hashes. Every simulated balance change is written to the training audit tables and security log. A change is not automatically undone; use Restore explicitly. The API binds exclusively to `127.0.0.1`, is started by the graphical application, and is stopped when it closes. It exposes authenticated local banking routes and does not permit arbitrary commands or external targets.

## Data safety

The original `bank.db` and source files were backed up before changes in the timestamped `backup-*` folder. The graphical app uses the same database and schema and does not seed demo customers. Keep a separate backup before experimenting with training modifications; those explicitly authorized exercises change the local training account balance until restored.
