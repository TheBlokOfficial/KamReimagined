#include <kr/core/logger.hpp>
#include <kr/server/lobby_server.hpp>
#include <kr/server/serve_options.hpp>
#include <kr/server/soak.hpp>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

    std::unique_ptr<kr::core::Logger> openLog(const std::filesystem::path& logFile) {
        std::vector<std::unique_ptr<kr::core::LogSink>> sinks;
        sinks.push_back(kr::core::consoleSink(stdout));
        if (!logFile.empty()) {
            std::unique_ptr<kr::core::LogSink> file = kr::core::fileSink(logFile);
            if (!file) {
                std::fprintf(stderr, "error: cannot open the log file %s\n", logFile.string().c_str());
                return nullptr;
            }
            sinks.push_back(std::move(file));
        }
        return std::make_unique<kr::core::Logger>(kr::core::LogLevel::Info, std::move(sinks));
    }

    // `serve`: the lobby server, which runs until the process is stopped.
    int serve(std::span<const std::string_view> args) {
        kr::server::ServeOptions defaults;
        defaults.dataDir = KR_SERVER_DATA_DIR;
        defaults.mapsDir = KR_SERVER_MAPS_DIR;
        defaults.logFile = "server.log";
        const kr::server::ParsedServeOptions parsed = kr::server::parseServeOptions(args, defaults);
        if (parsed.help) {
            std::fputs(kr::server::serveUsage().data(), stdout);
            return 0;
        }
        if (!parsed.options) {
            std::fprintf(stderr, "error: %s\n%s", parsed.error.c_str(), kr::server::serveUsage().data());
            return 2;
        }
        const std::unique_ptr<kr::core::Logger> log = openLog(parsed.options->logFile);
        if (!log) {
            return 2;
        }
        return kr::server::runServe(*parsed.options, *log) ? 0 : 1;
    }

}

// Exit codes: 0 the run finished, 1 the data or the mission failed to load (serve: the data, the network or
// the port is unavailable), 2 bad arguments or no log file.
int main(int argc, char** argv) {
    std::vector<std::string_view> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }
    if (!args.empty() && args.front() == "serve") {
        return serve(std::span<const std::string_view>(args).subspan(1));
    }

    // The defaults point at the game's build output (data dir and copied campaigns), so a plain run soaks
    // TSK08 from the build tree.
    kr::server::SoakOptions defaults;
    defaults.dataDir = KR_SERVER_DATA_DIR;
    defaults.mapPath = KR_SERVER_MAP;
    defaults.logFile = "server.log";
    const kr::server::ParsedOptions parsed = kr::server::parseOptions(args, defaults);
    if (parsed.help) {
        std::fputs(kr::server::usage().data(), stdout);
        return 0;
    }
    if (!parsed.options) {
        std::fprintf(stderr, "error: %s\n%s", parsed.error.c_str(), kr::server::usage().data());
        return 2;
    }
    const kr::server::SoakOptions& options = *parsed.options;

    const std::unique_ptr<kr::core::Logger> log = openLog(options.logFile);
    if (!log) {
        return 2;
    }
    return kr::server::runSoak(options, *log).ok ? 0 : 1;
}
