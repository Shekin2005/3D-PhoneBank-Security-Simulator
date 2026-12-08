# 3D PhoneBank Security Simulator

## Project Overview

The **3D PhoneBank Security Simulator** is an interactive desktop application developed using C++17, raylib, SQLite, and OpenSSL. It combines 3D computer graphics, fictional digital banking, database management, and cybersecurity training in a single interactive environment.

The simulator features a virtual smartphone and computer workstation, allowing users to register customers, manage bank accounts, perform fictional financial transactions, and explore authorized security-testing activities.

This project is designed exclusively for educational and cybersecurity-training purposes. It does not connect to real financial institutions, transfer real money, or perform unauthorized testing against external systems.

---

## 1. Main Features

### 3D Interactive Environment

- Interactive 3D smartphone and computer workstation.
- Responsive 60/40 interface with a 3D scene and separate interactive control panel.
- Smartphone, workstation, and overview camera modes.
- Camera orbit and zoom controls.
- Window resizing and fullscreen support.
- Interactive banking and security-training interfaces.

### Digital Banking System

- Customer registration and authentication.
- Multiple bank accounts for each registered customer.
- Chequing accounts.
- Savings accounts.
- Fixed-deposit accounts.
- Fictional credit-card accounts.
- Account balance management.
- Transfers between customer-owned accounts.
- Transfers to registered recipients.
- Saved recipients.
- Credit-card purchases and payments.
- Transaction history.
- Simulated account limits, fees, interest rates, and terms.

### Cybersecurity Training Workstation

- View registered fictional customers.
- Inspect customer-owned accounts and balances.
- Examine credential protection.
- Perform authorized training-related balance modifications.
- Review transaction history.
- View security and activity logs.
- Explicitly restore previous training modifications.
- Execute supported manual security-testing commands.
- Generate security-testing reports.
- Interact with a restricted local HTTP API.

### Database and Security

- Persistent SQLite database storage.
- Automatic database initialization.
- Salted PBKDF2-SHA256 password hashing.
- SQLite transactions for banking operations.
- Financial values stored as integer cents.
- Database schema migration and backup support.
- Audited security-training operations.
- Customer account persistence between application restarts.

---

## 2. Technologies Used

| Technology | Purpose |
|---|---|
| C++17 | Main application development |
| raylib | 3D graphics, rendering, and interaction |
| OpenGL | Graphics rendering support |
| SQLite3 | Persistent database management |
| SQL | Database queries and schema management |
| OpenSSL Crypto | Password hashing and cryptographic operations |
| CMake | Build configuration |
| Ninja | Build automation |
| CTest | Automated testing |
| HTTP | Local application API |
| Git and GitHub | Version control and project distribution |
| MSYS2 UCRT64 | Windows development environment |

---

## 3. System Requirements

### Supported Development Environment

- Windows 10 or Windows 11, 64-bit.
- MSYS2 UCRT64.
- Graphics hardware and drivers compatible with raylib and OpenGL.
- Git for cloning the repository, or a downloaded source-code ZIP.

### Required Development Tools and Libraries

- C++17-compatible compiler.
- CMake 3.16 or newer.
- Ninja.
- raylib.
- SQLite3.
- OpenSSL Crypto.

The following installation instructions are intended for Windows using MSYS2 UCRT64. Other operating systems may require additional configuration and have not been independently verified.

---

## 4. Downloading the Project

### Option A — Clone Using Git

Open a terminal with Git installed and execute:

```bash
git clone https://github.com/Shekin2005/3D-PhoneBank-Security-Simulator.git
```

Navigate to the downloaded project:

```bash
cd 3D-PhoneBank-Security-Simulator
```

### Option B — Download as a ZIP

1. Open the GitHub repository:

   https://github.com/Shekin2005/3D-PhoneBank-Security-Simulator

2. Click the **Code** button.
3. Select **Download ZIP**.
4. Extract the ZIP file into a writable folder.
5. Open the extracted project directory.

The source-code ZIP must be compiled before the application can be executed.

---

## 5. Installing the Required Software

### Step 1 — Install MSYS2

Download and install MSYS2 from:

https://www.msys2.org/

After installation, open the **MSYS2 UCRT64** terminal.

Make sure you are using the UCRT64 terminal, not the standard MSYS terminal.

### Step 2 — Update MSYS2

Execute:

```bash
pacman -Syu
```

If prompted to close the terminal, reopen MSYS2 UCRT64 and execute the command again.

### Step 3 — Install the Compiler and Libraries

Run the following command inside MSYS2 UCRT64:

```bash
pacman -S --needed \
  git \
  mingw-w64-ucrt-x86_64-toolchain \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-raylib \
  mingw-w64-ucrt-x86_64-sqlite3 \
  mingw-w64-ucrt-x86_64-openssl
```

Accept the installation prompts.

### Step 4 — Verify the Installation

```bash
g++ --version
cmake --version
ninja --version
git --version
```

If the commands display their respective version information, the development tools are available.

---

## 6. Building the Application

All commands in this section should be executed inside the MSYS2 UCRT64 terminal.

### Step 1 — Open the Project Directory

If the repository has already been cloned, navigate to its directory.

For example:

```bash
cd "/c/Users/YourUsername/Documents/3D-PhoneBank-Security-Simulator"
```

Replace the example path with the actual location of the project.

Alternatively, clone the repository directly from the UCRT64 terminal:

```bash
git clone https://github.com/Shekin2005/3D-PhoneBank-Security-Simulator.git
cd 3D-PhoneBank-Security-Simulator
```

### Step 2 — Configure CMake

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64
```

CMake configures the project and locates the required libraries.

### Step 3 — Compile the Application

```bash
cmake --build build --parallel
```

After successful compilation, the main executable will be generated at:

```text
build/PhoneBank.exe
```

If automated testing is enabled, the build also generates:

```text
build/PhoneBankDatabaseTests.exe
```

The database-test executable is not the main application.

---

## 7. Running the Application

### Graphical Mode

Launch the interactive 3D simulator:

```bash
./build/PhoneBank.exe
```

This opens the primary graphical environment containing the smartphone and computer workstation.

### Console Mode

The application also provides a text-based interface:

```bash
./build/PhoneBank.exe --console
```

Console mode provides an alternative way to interact with the banking system and supported training features.

For source builds, running the executable through MSYS2 UCRT64 ensures that the required runtime libraries are available.

---

## 8. Getting Started

### First Launch

When the application is launched for the first time:

1. The application initializes the local database.
2. A new `bank.db` file is created if one does not already exist.
3. The database schema is initialized.
4. Fictional banking product configurations are loaded.
5. The user can register a new customer.

A fresh installation does not contain the developer's previous customer accounts or transaction history.

### Smartphone Banking

1. Launch the graphical application.
2. Select the smartphone view.
3. Unlock the smartphone using the displayed interface. The default console phone PIN is `1234`.
4. Open the banking application.
5. Register a new fictional customer.
6. Log in with the registered username and password.
7. Create or select available bank accounts.
8. Perform fictional banking operations.
9. Review account balances and transaction history.

New deposit accounts begin with a zero balance.

### Computer Workstation

1. Select the workstation view.
2. Open the authorized security-training interface.
3. Select a registered fictional customer.
4. Review the customer's accounts and available training operations.
5. Perform supported security-training exercises.
6. Review the resulting balance changes, activity logs, and security reports.

Balance modifications performed through the training environment require explicit confirmation. Restoration is performed only when explicitly selected.

---

## 9. Supported Banking Operations

| Operation | Description |
|---|---|
| Registration | Create a new fictional customer |
| Login | Authenticate an existing customer |
| Chequing account | Manage everyday fictional banking activities |
| Savings account | Manage simulated savings balances |
| Fixed deposit | Manage fictional fixed-deposit products |
| Credit card | Simulate credit-card purchases and payments |
| Internal transfer | Transfer fictional funds between owned accounts |
| Recipient transfer | Transfer fictional funds to registered recipients |
| Saved recipients | Maintain recipient information for future transfers |
| Transaction history | Review recorded banking activity |
| Account management | View and manage customer-owned financial products |

All financial operations are simulated. No actual funds are transferred.

---

## 10. Database Initialization and Persistence

The application uses SQLite to maintain persistent customer and banking information.

The primary database file is:

```text
bank.db
```

The database structure is defined in:

```text
schema.sql
```

### Automatic Database Creation

The application automatically creates a local database when no existing database is found.

Users do not need to download an existing `bank.db` file or manually configure a database server.

### Saved Information

The database stores information such as:

- Registered fictional customers.
- Usernames and protected password hashes.
- Customer-owned bank accounts.
- Account numbers and balances.
- Saved recipients.
- Financial transactions.
- Credit-card activity.
- Security-training modifications.
- Security and activity logs.

### Persistence Between Sessions

The application is designed to retain saved information after it is closed.

For example:

1. A user registers a customer.
2. The user creates one or more bank accounts.
3. The user completes fictional banking transactions.
4. The user closes the application.
5. The user opens the application again.
6. The user logs in using the previously registered credentials.
7. Previously saved account information and transactions remain available.

This requires the application to continue using the same writable database location.

### Default Database Location

For normal development builds, the data directory defaults to the project root.

For example:

```text
3D-PhoneBank-Security-Simulator/
    bank.db
    schema.sql
    build/
        PhoneBank.exe
```

The application prints the resolved database path during startup.

### Custom Database Location

A different development data directory can be configured using:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64 \
  -DPHONEBANK_DATA_DIR="C:/YourFolder/PhoneBankData"
```

Ensure that the selected directory is writable and contains `schema.sql`.

Different data directories contain independent customer records.

### Database Migration

Existing databases are opened without being intentionally replaced during normal startup.

The application supports schema migration for older database versions, with pre-migration backup handling.

Keep private backups of important demonstration data.

### Database Privacy

The working database is intentionally excluded from GitHub.

This ensures that every user receives an independent database and prevents the developer's saved customer records from being publicly distributed.

Do not upload:

- Working customer databases.
- Database backup files.
- Password hashes or credentials.
- Private transaction records.
- Real personal or financial information.

---

## 11. Cybersecurity Training Environment

The security-training workstation demonstrates how banking information and application security controls can be examined within an authorized educational environment.

### Registered Customer Inspection

- Display registered fictional customers.
- Select an individual customer.
- Review customer-owned accounts.
- Inspect available balances and transaction records.

### Credential Security

The application uses salted PBKDF2-SHA256 password hashing through OpenSSL.

Passwords are intended to be protected rather than stored as plaintext.

### Account Balance Training

The workstation supports explicitly authorized training operations involving fictional account balances.

These operations demonstrate the potential consequences of unauthorized financial modifications and the importance of appropriate security controls.

Training modifications are audited and can be reviewed through the application's activity records.

### Transaction and Security Monitoring

The workstation provides access to supported transaction and security records for educational analysis.

### Restoration

Supported training modifications can be restored through an explicit restoration operation.

Closing the application does not automatically restore training changes.

### Manual Security Testing

The workstation includes a manual terminal for supported local security-testing commands.

External security-testing utilities, where used, may require separate installation. The core banking simulator does not require these optional tools for ordinary registration, login, and banking operations.

Testing must remain limited to authorized local systems.

---

## 12. Local HTTP API

The application includes a local HTTP API for supported application and security-training operations.

The API uses the loopback address:

```text
127.0.0.1:48731
```

It is intended for local communication on the computer running the simulator.

The API is not intended to be exposed publicly or used to test external financial systems.

---

## 13. Project Structure

```text
3D-PhoneBank-Security-Simulator/
│
├── main.cpp
├── Phone.cpp
├── Phone.h
├── Bank.cpp
├── Bank.h
├── Database.cpp
├── Database.h
├── Account.h
├── Transaction.h
│
├── Renderer.cpp
├── Renderer.h
├── Smartphone3D.cpp
├── Smartphone3D.h
├── CameraController.cpp
├── CameraController.h
├── UIComponents.cpp
├── UIComponents.h
│
├── BankUI.cpp
├── BankUI.h
├── Hacker.cpp
├── Hacker.h
├── HackerUI.cpp
├── HackerUI.h
│
├── ApiServer.cpp
├── ApiServer.h
├── PentestTerminal.cpp
├── PentestTerminal.h
├── CommandRunner.cpp
├── CommandRunner.h
├── SecurityTester.cpp
├── SecurityTester.h
├── SecurityReport.cpp
├── SecurityReport.h
│
├── tests/
│   └── DatabaseTests.cpp
│
├── schema.sql
├── CMakeLists.txt
├── .gitignore
└── README.md
```

Generated build files and local databases are excluded from the published source repository.

---

## 14. Source Code Organization

| Files | Responsibilities |
|---|---|
| `main.cpp` | Application startup and mode selection |
| `Phone.cpp`, `Phone.h` | Console smartphone interface |
| `Bank.cpp`, `Bank.h` | Console banking operations |
| `Database.cpp`, `Database.h` | Database initialization, authentication, persistence, and banking operations |
| `Account.h`, `Transaction.h` | Account and transaction data structures |
| `Renderer.cpp`, `Renderer.h` | Main rendering loop and graphical environment |
| `Smartphone3D.cpp`, `Smartphone3D.h` | Interactive 3D smartphone |
| `CameraController.cpp`, `CameraController.h` | Camera modes and movement |
| `UIComponents.cpp`, `UIComponents.h` | Shared graphical interface components |
| `BankUI.cpp`, `BankUI.h` | Graphical banking interface |
| `Hacker.cpp`, `Hacker.h` | Console security-training operations |
| `HackerUI.cpp`, `HackerUI.h` | Graphical security-training workstation |
| `ApiServer.cpp`, `ApiServer.h` | Local HTTP API |
| `PentestTerminal.cpp`, `PentestTerminal.h` | Manual security-training terminal |
| `CommandRunner.cpp`, `CommandRunner.h` | Restricted local command execution |
| `SecurityTester.cpp`, `SecurityTester.h` | Supported security checks |
| `SecurityReport.cpp`, `SecurityReport.h` | Security-testing reports |
| `schema.sql` | Database schema and banking product configuration |
| `tests/DatabaseTests.cpp` | Automated database integration tests |
| `CMakeLists.txt` | Build configuration and dependency management |

---

## 15. Automated Testing

The project includes automated database integration tests using CTest.

### Build the Database Tests

From the project directory, run:

```bash
cmake --build build --target PhoneBankDatabaseTests --parallel
```

### Execute the Tests

```bash
ctest --test-dir build -R phonebank_database_flows --output-on-failure
```

Alternatively, execute all configured tests:

```bash
ctest --test-dir build --output-on-failure
```

### Test Coverage

The database test suite covers:

- Fresh database initialization.
- Customer registration.
- Customer authentication.
- Customer persistence after reopening the database.
- Legacy database migration.
- Banking product configurations.
- Customer-owned accounts.
- Account transfers.
- Saved recipients.
- Credit-card operations.
- Security-training modifications and restoration.

The automated tests use an isolated test database rather than the user's working database.

### Expected Successful Output

```text
Test #1: phonebank_database_flows ... Passed

100% tests passed, 0 tests failed out of 1
```

The example displays the expected result of a successful test run. Actual results depend on the current build and execution environment.

---

## 16. Suggested Project Demonstration

The following sequence can be used for an academic evaluation or project presentation.

### Part A — 3D Environment

- Launch the graphical application.
- Demonstrate the smartphone and workstation.
- Switch between camera views.
- Demonstrate zoom and interface interaction.

### Part B — Banking Application

- Register a fictional customer.
- Log in to the banking application.
- Create multiple financial accounts.
- Demonstrate available banking transactions.
- Review account balances and transaction history.

### Part C — Database Persistence

- Close the application.
- Reopen the application.
- Log in as the previously registered customer.
- Confirm that the saved accounts and transactions remain available.

### Part D — Cybersecurity Workstation

- Open the security-training workstation.
- Select the previously registered customer.
- Review the customer's accounts.
- Demonstrate an authorized training-related balance modification.
- Review security and activity logs.
- Explicitly restore the modification.

### Part E — Automated Testing

Run the database integration tests and review the results.

---

## 17. Troubleshooting

### CMake Is Not Recognized

Ensure CMake has been installed through MSYS2 UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-cmake
```

Run the build commands from the UCRT64 terminal.

### Ninja Is Not Available

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-ninja
```

### raylib Is Not Found

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-raylib
```

Reconfigure CMake after installing the library.

### SQLite Is Not Found

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-sqlite3
```

### OpenSSL Is Not Found

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-openssl
```

### Missing DLL Error

For development builds, launch the executable from MSYS2 UCRT64 so the runtime libraries can be located.

The executable may require libraries such as:

- `libgcc_s_seh-1.dll`
- `libwinpthread-1.dll`
- `libstdc++-6.dll`
- `libcrypto-3-x64.dll`
- `libraylib.dll`
- `libsqlite3-0.dll`

Additional indirect dependencies may also be required.

### Application Compilation Fails

Verify that the required software is installed and that the CMake configuration completed successfully.

To generate a fresh build without deleting the existing build directory:

```bash
cmake -S . -B build-clean -G Ninja \
  -DCMAKE_CXX_COMPILER=/ucrt64/bin/g++.exe \
  -DCMAKE_PREFIX_PATH=/ucrt64

cmake --build build-clean --parallel
```

Launch the new build using:

```bash
./build-clean/PhoneBank.exe
```

### Database Cannot Be Created

Ensure that:

- The configured data directory exists and is writable.
- `schema.sql` is available in the appropriate data directory.
- The application has permission to create and modify `bank.db`.

### Previously Saved Accounts Are Missing

Confirm that the application is using the same database path as the previous session.

A fresh GitHub download does not contain the developer's existing database.

Newly registered accounts should remain saved between application restarts when the same database is used.

Do not delete or replace `bank.db` if you want to retain previously saved accounts.

### Graphics Window Does Not Open

Check that:

- The required graphics drivers are installed.
- The computer supports the graphics requirements of raylib.
- All necessary runtime libraries are available.
- The application was compiled successfully.

Console mode can also be used to access supported text-based functionality.

```bash
./build/PhoneBank.exe --console
```

---

## 18. Portable Windows Release

The project includes support for portable Windows distribution.

A properly packaged portable release can contain:

```text
PhoneBankSimulator-Windows-x64/
├── PhoneBank.exe
├── schema.sql
├── Required runtime DLLs
├── README.md
└── Third-party license notices
```

The portable configuration is intended to create and maintain the database beside the executable.

A portable release does not need to contain an existing customer database.

### Release Availability

A precompiled Windows download is not currently documented as available.

Until a verified release package is published, use the source-code installation and compilation instructions provided above.

Future releases, when available, can be found at:

https://github.com/Shekin2005/3D-PhoneBank-Security-Simulator/releases

---

## 19. Version Control and Privacy

The repository excludes generated build files and private application data through `.gitignore`.

Excluded files include:

- Generated build directories.
- Local SQLite databases.
- SQLite journal and temporary database files.
- Database backups.
- Compiled executables.
- Runtime DLLs.
- Private environment configuration files.

These exclusions keep the source repository clean and prevent accidental publication of local customer data.

Users should compile their own copy of the project and allow the application to initialize its own database.

---

## 20. Skills Demonstrated

### Software Development

- C++ programming.
- Object-oriented programming.
- Modular application architecture.
- Error handling.
- Application integration.
- Build configuration.
- Software testing.

### Computer Graphics

- 3D rendering.
- Interactive graphical interfaces.
- Camera transformations.
- Responsive interface design.
- Real-time user interaction.
- Scene and object management.

### Database Development

- SQLite integration.
- SQL database design.
- Persistent data storage.
- Transaction management.
- Database initialization.
- Schema migration.
- Data consistency.

### Cybersecurity

- Password hashing.
- Authentication.
- Credential protection.
- Application security testing.
- Security logging.
- Controlled security-training exercises.
- Transaction auditing.
- Restricted local API communication.

### Development Tools

- Git.
- GitHub.
- CMake.
- Ninja.
- CTest.
- MSYS2.
- Visual Studio Code.

---

## 21. Educational Purpose and Ethical Use

This application was developed as an academic software development project combining C++ programming, graphics, database systems, and cybersecurity concepts.

All banking activities, transactions, account balances, credit-card operations, and security-training exercises are fictional.

The application must only be used for:

- Academic demonstrations.
- Software development practice.
- Authorized local security testing.
- Cybersecurity education.
- Database and application-security experimentation.

It must not be used to access, manipulate, or test real financial systems without explicit authorization.

Third-party libraries remain subject to their respective licenses.

---

## 22. Developer

**Shekin David Raj**

Bachelor of Computer Science  
Acadia University  
Wolfville, Nova Scotia, Canada

GitHub: https://github.com/Shekin2005

Project Repository:

https://github.com/Shekin2005/3D-PhoneBank-Security-Simulator

---

**3D PhoneBank Security Simulator — An educational integration of interactive computer graphics, digital banking, persistent databases, and cybersecurity training.**

## Browser edition

The Pages build compiles the 3D renderer and banking screens to WebAssembly with Emscripten 3.1.74. Use device PIN `1234`. The three fictional historical logins are `nova`, `she`, and `Shekin`. Each uses the public demo password `PhoneBankDemo`. New registrations have their own passwords.

Each browser profile receives a copy of the historical SQLite database on its first visit. IndexedDB stores registrations, balances, recipients and transaction history on that device. Wait for **Saved on this browser** before closing. Clearing site data removes local changes. One tab at a time can edit the database.

The browser workstation supports guided exercises, training balance changes and restoration, and local checks for SQLite integrity, foreign-key references and transaction amounts. The desktop edition also includes its Windows loopback API and command-line tools.

With Emscripten 3.1.74 activated, run `bash web/build.sh` to generate the static site in `dist/`. GitHub Actions builds and deploys that directory on pushes to main.
