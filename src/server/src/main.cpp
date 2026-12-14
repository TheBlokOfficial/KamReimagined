#include <kr/core/logger.hpp>
#include <kr/server/soak.hpp>

#include <cstdio>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

// Exit codes: 0 the run finished, 1 the data or the mission failed to load, 2 bad arguments or no log file.
int main(int argc, char** argv) {
    std::vector<std::string_view> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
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

    std::vector<std::unique_ptr<kr::core::LogSink>> sinks;
    sinks.push_back(kr::core::consoleSink(stdout));
    if (!options.logFile.empty()) {
        std::unique_ptr<kr::core::LogSink> file = kr::core::fileSink(options.logFile);
        if (!file) {
            std::fprintf(stderr, "error: cannot open the log file %s\n", options.logFile.string().c_str());
            return 2;
        }
        sinks.push_back(std::move(file));
    }
    kr::core::Logger log(kr::core::LogLevel::Info, std::move(sinks));
    return kr::server::runSoak(options, log).ok ? 0 : 1;
}
