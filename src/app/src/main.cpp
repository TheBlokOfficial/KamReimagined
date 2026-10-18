#include <kr/game/application.hpp>

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

    // The game's data files are copied next to the executable at build time, so they are found from any
    // working directory.
    std::filesystem::path dataDirNextTo(const char* executable) {
        std::error_code error;
        const std::filesystem::path absolute = std::filesystem::absolute(executable, error);
        return error ? std::filesystem::path("data") : absolute.parent_path() / "data";
    }

}

int main(int argc, char** argv) {
    const std::vector<std::string_view> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    auto commandLine = kr::game::parseCommandLine(args);
    if (!commandLine.ok()) {
        std::fprintf(
            stderr, "error: %s\nusage: kam_reimagined [--frames N] [--seed N] [--kam-dir <KaM Remake dir>]\n",
            commandLine.error.c_str());
        return 2;
    }
    if (argc > 0) {
        commandLine.options.dataDir = dataDirNextTo(argv[0]);
    }
    return kr::game::runApplication(commandLine.options);
}
