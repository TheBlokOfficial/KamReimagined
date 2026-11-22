#include <kr/game/application.hpp>

#include <cstdio>
#include <filesystem>
#include <string>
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
        const std::string usage(kr::game::kCommandLineUsage);
        std::fprintf(stderr, "error: %s\n%s\n", commandLine.error.c_str(), usage.c_str());
        return 2;
    }
    if (argc > 0) {
        commandLine.options.dataDir = dataDirNextTo(argv[0]);
        commandLine.options.mapsDir = commandLine.options.dataDir.parent_path() / "Maps";
    }
    return kr::game::runApplication(commandLine.options);
}
