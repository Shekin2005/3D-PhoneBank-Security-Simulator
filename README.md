# 3D PhoneBank Security Simulator

A C++17 desktop simulator with a raylib 3D desk, an interactive smartphone, a workstation, fictional banking screens, and an authorized local security-training lab. It is an educational application only: it does not connect to real banks, move real money, or test external systems.

## Windows setup (MSYS2 UCRT64)

Install MSYS2, open the **UCRT64** terminal, and install the compiler and libraries:

```sh
pacman -S --needed \
  mingw-w64-ucrt-x86_64-toolchain \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-raylib \
  mingw-w64-ucrt-x86_64-sqlite3 \
  mingw-w64-ucrt-x86_64-openssl
```

In the same terminal, change to the project directory and build:

```sh
cd "/c/Users/<your-user>/path/to/PhoneBankSimulator"
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64
cmake --build build --parallel
```

Run the graphical simulator:

```sh
./build/PhoneBank.exe
```

Run the text-based banking interface:

```sh
./build/PhoneBank.exe --console
```

Requirements: CMake 3.16+, a C++17 compiler, raylib, SQLite, and OpenSSL Crypto. CMake configuration finds the installed dependencies and builds the application and database tests.

## Download and run the Windows release

1. Open the repository's **Releases** page and download `PhoneBankSimulator-Windows-x64.zip`.
2. Extract the entire ZIP into a writable folder, such as a folder under Documents. Keep `PhoneBank.exe`, `schema.sql`, and all included DLL and license files together.
3. Run `PhoneBank.exe`. The portable release loads `schema.sql` and creates or opens `bank.db` beside the executable; no compiler or MSYS2 installation is needed.
4. On first run, register a fictional customer. The local database keeps registrations and transactions when you close and reopen the application.

The database is specific to the extracted folder and is not included in the release ZIP. Copy the whole extracted folder to move the application and its saved data together. Back up `bank.db` privately; do not upload it because it contains customer data and password hashes.

## Database and customer persistence

The database contains customer records and must stay local to each user. For privacy, this repository intentionally does **not** contain the working `bank.db`; do not commit a database containing real names, usernames, password hashes, balances, or transaction history.

On the first launch, the application creates a local `bank.db` in the configured data directory, applies `schema.sql`, and loads the fictional account-product configuration. New registrations, accounts, transfers, and activity are then saved there and remain available after restarting the application.

In development builds, the data directory defaults to the project root, even when the executable is run from `build`; `PHONEBANK_DATA_DIR` can override it. The portable Windows release instead resolves its directory from the running executable, so it does not depend on the source checkout or the build computer's directory structure. The application prints the full database path at startup. Existing databases are opened without being replaced; older schemas are migrated with a verified pre-migration backup. Keep private backups of any existing database.

To use another data directory, configure CMake with `-DPHONEBANK_DATA_DIR=<absolute-path>`. Keep `schema.sql` in that directory. Different data directories contain different customer records.

`bank.db`, backups, build output, and executables are excluded by `.gitignore`. Keep customer data private when publishing or sharing the project.

## Main features

- 60/40 interactive dual view: 3D scene on the left and separate control panel on the right.
- Phone, workstation, and overview camera modes; orbit, zoom, resize, and fullscreen controls.
- Fictional customer registration and login with salted PBKDF2-SHA256 password hashes.
- Multiple customer-owned chequing, savings, fixed-deposit, and fictional credit-card accounts.
- Saved recipients, account transfers, card purchases/payments, and transaction history.
- Guided training with registered-customer selection, explicitly confirmed balance changes, security logs, and manual terminal commands.
- A loopback-only HTTP API at `127.0.0.1:48731`; it is not intended for public network access.

## Code map

| Files | Role |
| --- | --- |
| `main.cpp`, `Phone.cpp`, `Bank.cpp` | Start the graphical or console application and provide console menus |
| `Renderer.*`, `Smartphone3D.*`, `CameraController.*`, `UIComponents.*` | Window loop, 3D scene, responsive layout, cameras, and shared UI controls |
| `BankUI.*`, `Account.h`, `Transaction.h` | Phone banking screens and shared account/activity data |
| `HackerUI.*`, `Hacker.*`, `PentestTerminal.*` | Authorized guided and manual workstation training |
| `CommandRunner.*`, `SecurityTester.*`, `SecurityReport.*` | Restricted local test commands, security checks, and text reports |
| `Database.*`, `schema.sql` | SQLite persistence, migrations, password checks, and banking operations |
| `ApiServer.*` | Authenticated local HTTP API |
| `tests/DatabaseTests.cpp` | Isolated database integration and persistence tests |
| `CMakeLists.txt` | Build targets, dependencies, data-directory configuration, and CTest setup |

Money is stored as integer cents. Registration and financial operations use SQLite transactions. Account products and their simulated limits, fees, rates, and terms are defined in the database schema. New deposit accounts start at zero. Training modifications are audited and are restored only when explicitly selected.

## Tests

```sh
cmake --build build --target PhoneBankDatabaseTests --parallel
ctest --test-dir build -R phonebank_database_flows --output-on-failure
```

The database test uses an isolated temporary database and verifies fresh-install initialization, registration and login persistence, legacy migration, account products, transfers, recipients, cards, and training changes.
