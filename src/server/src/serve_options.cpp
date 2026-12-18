#include <kr/server/serve_options.hpp>

#include <charconv>
#include <format>
#include <utility>

namespace kr::server {

    std::string_view serveUsage() noexcept {
        return "usage: kam_reimagined_server serve [options]\n"
               "  --port <n>           the UDP port to listen on (1..65535, default 56789)\n"
               "  --data-dir <dir>     the game's data dir (with packs/)\n"
               "  --maps-dir <dir>     the multiplayer maps the room offers\n"
               "  --log <file>         the log file, truncated per run\n"
               "  --help               this text\n";
    }

    ParsedServeOptions parseServeOptions(std::span<const std::string_view> args,
                                         const ServeOptions& defaults) {
        ServeOptions options = defaults;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view flag = args[i];
            if (flag == "--help") {
                return {.options = std::nullopt, .error = {}, .help = true};
            }
            const bool takesValue =
                flag == "--port" || flag == "--data-dir" || flag == "--maps-dir" || flag == "--log";
            if (!takesValue) {
                return {.options = std::nullopt,
                        .error = std::format("unknown argument '{}'", flag),
                        .help = false};
            }
            if (i + 1 == args.size()) {
                return {
                    .options = std::nullopt, .error = std::format("{} needs a value", flag), .help = false};
            }
            const std::string_view value = args[++i];
            if (flag == "--data-dir") {
                options.dataDir = value;
            } else if (flag == "--maps-dir") {
                options.mapsDir = value;
            } else if (flag == "--log") {
                options.logFile = value;
            } else {
                std::uint32_t port = 0;
                const char* end = value.data() + value.size();
                const auto [ptr, error] = std::from_chars(value.data(), end, port);
                if (value.empty() || error != std::errc{} || ptr != end || port == 0 || port > 65535) {
                    return {.options = std::nullopt,
                            .error = std::format("{} has a bad value '{}'", flag, value),
                            .help = false};
                }
                options.port = static_cast<std::uint16_t>(port);
            }
        }
        return {.options = std::move(options), .error = {}, .help = false};
    }

}
