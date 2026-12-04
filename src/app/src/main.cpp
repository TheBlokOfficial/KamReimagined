#include <kr/game/application.hpp>
#include <kr/platform/install_dir.hpp>

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
    const std::vector<std::string_view> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    auto commandLine = kr::game::parseCommandLine(args);
    if (!commandLine.ok()) {
        const std::string usage(kr::game::kCommandLineUsage);
        std::fprintf(stderr, "error: %s\n%s\n", commandLine.error.c_str(), usage.c_str());
        return 2;
    }
    if (const auto installDir = kr::platform::installDir(); !installDir.empty()) {
        commandLine.options.dataDir = installDir / "data";
        commandLine.options.mapsDir = installDir / "Maps";
        commandLine.options.campaignsDir = installDir / "Campaigns";
        commandLine.options.settingsPath = installDir / "settings.json";
        commandLine.options.savesDir = installDir / "Saves";
    }
    return kr::game::runApplication(commandLine.options);
}
