#include "../Renderer.h"
#include <emscripten.h>
#include <exception>
#include <filesystem>
int main() {
    try {
        const auto overwrite = std::filesystem::copy_options::overwrite_existing;
        if (!std::filesystem::exists("/phonebank/bank.db"))
            std::filesystem::copy_file("/seed.db", "/phonebank/bank.db");
        std::filesystem::copy_file("/schema.sql", "/phonebank/schema.sql", overwrite);
        EM_ASM({ Module.dirty = true; });
        Database db("/phonebank");
        Renderer renderer(db);
        return renderer.Run();
    } catch (const std::exception& e) {
        EM_ASM({ Module.fail(UTF8ToString($0)); }, e.what());
        return 1;
    }
}
