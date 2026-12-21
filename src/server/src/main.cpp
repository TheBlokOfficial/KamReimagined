#include <kr/core/logger.hpp>
#include <kr/server/lobby_server.hpp>
#include <kr/server/serve_options.hpp>
#include <kr/server/soak.hpp>

#include <atomic>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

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

    // The directory of the running executable as an absolute path. argv[0] alone has no directory when the
    // program is started through PATH, so the operating system's answer comes first.
    std::filesystem::path executableDir(const char* argv0) {
        std::error_code ec;
#ifdef _WIN32
        std::wstring buffer(32768, L'\0');
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length > 0 && length < buffer.size()) {
            buffer.resize(length);
            return std::filesystem::path(buffer).parent_path();
        }
#else
        const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", ec);
        if (!ec && !self.empty()) {
            return self.parent_path();
        }
#endif
        const std::filesystem::path absolute = std::filesystem::absolute(argv0, ec);
        return ec ? std::filesystem::path(argv0).parent_path() : absolute.parent_path();
    }

    // Set by SIGINT and SIGTERM; the serve loop polls it. A lock-free atomic is safe to set in a handler.
    std::atomic<bool> gStop{false};

    extern "C" void onStopSignal(int) {
        gStop.store(true);
    }

    // `serve`: the lobby server, which runs until SIGINT or SIGTERM. The options come from the defaults,
    // then the config file (--config, which must exist, else server.properties next to the executable, which
    // is written with the defaults when missing, never overwritten), then the flags.
    int serve(std::span<const std::string_view> args, const std::filesystem::path& exeDir) {
        kr::server::ServeOptions defaults;
        defaults.dataDir = "data";
        defaults.mapsDir = "MapsMP";
        defaults.logFile = "server.log";

        for (const std::string_view arg : args) {
            if (arg == "--help") {
                std::fputs(kr::server::serveUsage().data(), stdout);
                return 0;
            }
        }
        std::filesystem::path configPath = kr::server::findConfigPath(args);
        const bool configNamed = !configPath.empty();
        if (!configNamed) {
            configPath = exeDir / "server.properties";
        }
        kr::server::ServeOptions base = defaults;
        std::error_code ignored;
        // 0 nothing to report, 1 the default file was written, 2 it could not be written
        int generated = 0;
        if (!configNamed && !std::filesystem::exists(configPath, ignored)) {
            std::ofstream file(configPath, std::ios::binary | std::ios::trunc);
            file << kr::server::serveConfigText(defaults);
            file.close();
            generated = file.fail() ? 2 : 1;
        } else if (configNamed || std::filesystem::is_regular_file(configPath, ignored)) {
            const kr::server::ParsedServeOptions fromFile = kr::server::loadServeConfig(configPath, defaults);
            if (!fromFile.options) {
                std::fprintf(stderr, "error: %s\n", fromFile.error.c_str());
                return 2;
            }
            base = *fromFile.options;
        }
        // Keep generated paths portable when the server directory moves. CLI overrides use the caller's cwd.
        base.dataDir = exeDir / base.dataDir;
        base.mapsDir = exeDir / base.mapsDir;
        base.savesMpDir = exeDir / "SavesMP";
        const kr::server::ParsedServeOptions parsed = kr::server::parseServeOptions(args, base);
        if (!parsed.options) {
            std::fprintf(stderr, "error: %s\n%s", parsed.error.c_str(), kr::server::serveUsage().data());
            return 2;
        }
        const std::unique_ptr<kr::core::Logger> log = openLog(parsed.options->logFile);
        if (!log) {
            return 2;
        }
        if (generated == 1) {
            log->log(kr::core::LogLevel::Info, "event=config_created path=\"{}\"", configPath.string());
        } else if (generated == 2) {
            log->log(kr::core::LogLevel::Warning, "event=config_not_written path=\"{}\"",
                     configPath.string());
        }
        std::signal(SIGINT, onStopSignal);
        std::signal(SIGTERM, onStopSignal);
        return kr::server::runServe(*parsed.options, *log, gStop) ? 0 : 1;
    }

}

// Exit codes: 0 the run finished (serve: stopped by a signal), 1 the data or the mission failed to load
// (serve: the data, the network or the port is unavailable), 2 bad arguments, bad config file or no log file.
int main(int argc, char** argv) {
    std::vector<std::string_view> args;
    for (int i = 1; i < argc; ++i) {
        args.emplace_back(argv[i]);
    }
    const std::filesystem::path exeDir = executableDir(argv[0]);
    if (args.empty() || args.front() == "serve") {
        return serve(std::span<const std::string_view>(args).subspan(args.empty() ? 0 : 1), exeDir);
    }
    if (args.front() != "soak") {
        std::fputs(kr::server::serveUsage().data(), stdout);
        std::fputs(kr::server::usage().data(), stdout);
        return args.front() == "--help" ? 0 : 2;
    }

    kr::server::SoakOptions defaults;
    defaults.dataDir = exeDir / "data";
    defaults.mapPath = exeDir / "Campaigns/The Shattered Kingdom/TSK08/TSK08.map";
    defaults.logFile = "server.log";
    const kr::server::ParsedOptions parsed =
        kr::server::parseOptions(std::span<const std::string_view>(args).subspan(1), defaults);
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
