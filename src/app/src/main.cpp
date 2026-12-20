#include <kr/core/logger.hpp>
#include <kr/game/application.hpp>
#include <kr/platform/crash_handler.hpp>
#include <kr/platform/install_dir.hpp>
#include <kr/platform/log_file.hpp>

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifndef NDEBUG
namespace {

    // Hidden Debug switch to check the crash handler by hand: --crash-test=segv|abort|assert|throw.
    [[gnu::noinline]] void crashTest(std::string_view kind) {
        if (kind == "segv") {
            *static_cast<volatile int*>(nullptr) = 1;
        } else if (kind == "abort") {
            std::abort();
        } else if (kind == "assert") {
            assert(kind != "assert" && "crash test");
        } else if (kind == "throw") {
            throw std::runtime_error("crash test");
        }
    }

}
#endif

int main(int argc, char** argv) {
    const auto installDir = kr::platform::installDir();
#ifdef KR_WINDOWED_BUILD
    kr::platform::redirectStderrWithoutConsole((installDir.empty() ? std::filesystem::path() : installDir) /
                                               "log.txt");
#endif
    kr::platform::installCrashHandler((installDir.empty() ? std::filesystem::path() : installDir) /
                                      "crash.log");
    const std::vector<std::string_view> args(argv + (argc > 0 ? 1 : 0), argv + argc);
#ifndef NDEBUG
    for (const auto arg : args) {
        constexpr std::string_view kPrefix = "--crash-test=";
        if (arg.starts_with(kPrefix)) {
            crashTest(arg.substr(kPrefix.size()));
            return 0;
        }
    }
#endif
    // The windowed build's stderr is log.txt, so stderr is the only sink: a second writer would corrupt the
    // file.
    std::vector<std::unique_ptr<kr::core::LogSink>> sinks;
    sinks.push_back(kr::core::consoleSink(stderr));
    kr::core::Logger logger(kr::core::LogLevel::Info, std::move(sinks));
    auto commandLine = kr::game::parseCommandLine(args);
    if (!commandLine.ok()) {
        const std::string usage(kr::game::kCommandLineUsage);
        logger.log(kr::core::LogLevel::Error, "{}\n{}", commandLine.error, usage);
        return 2;
    }
    // The release package is a player build; --dev / --player and the Options setting override it.
#ifdef KR_PLAYER_BUILD
    commandLine.options.playerBuild = true;
#endif
    if (!installDir.empty()) {
        commandLine.options.dataDir = installDir / "data";
        commandLine.options.mapsDir = installDir / "Maps";
        commandLine.options.mapsMpDir = installDir / "MapsMP";
        commandLine.options.campaignsDir = installDir / "Campaigns";
        commandLine.options.settingsPath = installDir / "settings.json";
        commandLine.options.savesDir = installDir / "Saves";
        commandLine.options.savesMpDir = installDir / "SavesMP";
    }
    return kr::game::runApplication(commandLine.options, logger);
}
