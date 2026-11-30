// Starts the phone-bank simulator application.
#include "Phone.h"
#include "Renderer.h"
#include <iostream>

// Starts the console or 3D application and converts startup failures to exit codes.
int main(int argc, char** argv) {
    try {
        Database db;
        if (argc == 2 && std::string(argv[1]) == "--console") {
            Phone phone(db);
            phone.run();
            return 0;
        }
        if (argc > 1) {
            std::cerr << "Usage: PhoneBank.exe [--console]\n";
            return 2;
        }
        Renderer renderer(db);
        return renderer.Run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
