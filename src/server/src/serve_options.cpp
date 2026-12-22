#include <kr/server/serve_options.hpp>

#include <charconv>
#include <format>
#include <fstream>
#include <iterator>
#include <utility>

namespace kr::server {

    namespace {

        // Sets the option called `key` (the long name without dashes) from `value`. Returns an empty
        // string, or what is wrong with the key or the value.
        std::string setOption(ServeOptions& options, std::string_view key, std::string_view value) {
            const auto number = [&](std::uint32_t low, std::uint32_t high) -> std::optional<std::uint32_t> {
                std::uint32_t parsed = 0;
                const char* end = value.data() + value.size();
                const auto [ptr, error] = std::from_chars(value.data(), end, parsed);
                if (value.empty() || error != std::errc{} || ptr != end || parsed < low || parsed > high) {
                    return std::nullopt;
                }
                return parsed;
            };
            if (key == "data-dir") {
                options.dataDir = value;
            } else if (key == "maps-dir") {
                options.mapsDir = value;
            } else if (key == "log") {
                options.logFile = value;
            } else if (key == "name") {
                options.name = value;
            } else if (key == "beacon") {
                if (value != "true" && value != "false") {
                    return std::format("'{}' is a bad value for beacon (expected true or false)", value);
                }
                options.beacon = value == "true";
            } else if (key == "port" || key == "max-players") {
                const bool isPort = key == "port";
                const std::optional<std::uint32_t> parsed = isPort ? number(1, 65535) : number(1, 12);
                if (!parsed) {
                    return std::format("'{}' is a bad value for {}", value, key);
                }
                if (isPort) {
                    options.port = static_cast<std::uint16_t>(*parsed);
                } else {
                    options.maxPlayers = static_cast<std::uint8_t>(*parsed);
                }
            } else {
                return std::format("unknown option '{}'", key);
            }
            return {};
        }

        std::string_view trim(std::string_view text) {
            constexpr std::string_view kSpace = " \t\r";
            const std::size_t first = text.find_first_not_of(kSpace);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
        }

        ParsedServeOptions failed(std::string error) {
            return {.options = std::nullopt, .error = std::move(error), .help = false};
        }

    }

    std::string_view serveUsage() noexcept {
        return "usage: KamReimagined-Server serve [options]\n"
               "  --port <n>           the UDP port to listen on (1..65535, default 56789)\n"
               "  --data-dir <dir>     the game's data dir (with packs/)\n"
               "  --maps-dir <dir>     the multiplayer maps the room offers\n"
               "  --log <file>         the log file, truncated per run\n"
               "  --name <text>        the server's name in the log and LAN announcements\n"
               "  --beacon <true|false> announce this server on the LAN (default true)\n"
               "  --max-players <n>    how many players the room seats at once (1..12, default 12)\n"
               "  --config <file>      read options from a key=value file (default: server.properties next\n"
               "                       to the executable, written with the defaults if missing);\n"
               "                       flags override the file\n"
               "                       (a relative data-dir or maps-dir in the file resolves against the\n"
               "                       executable's directory, in a flag against the working directory)\n"
               "  --help               this text\n"
               "exit codes: 0 stopped cleanly (SIGINT, SIGTERM) or --help, 1 data, network or port\n"
               "unavailable, 2 bad options or config file, or the log file cannot be opened\n";
    }

    ParsedServeOptions parseServeOptions(std::span<const std::string_view> args,
                                         const ServeOptions& defaults) {
        ServeOptions options = defaults;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view flag = args[i];
            if (flag == "--help") {
                return {.options = std::nullopt, .error = {}, .help = true};
            }
            if (!flag.starts_with("--")) {
                return failed(std::format("unknown argument '{}'", flag));
            }
            if (i + 1 == args.size()) {
                return failed(std::format("{} needs a value", flag));
            }
            const std::string_view value = args[++i];
            if (flag == "--config") {
                options.configFile = value;
                continue;
            }
            std::string error = setOption(options, flag.substr(2), value);
            if (!error.empty()) {
                return failed(std::format("{}: {}", flag, error));
            }
        }
        return {.options = std::move(options), .error = {}, .help = false};
    }

    std::filesystem::path findConfigPath(std::span<const std::string_view> args) {
        for (std::size_t i = 0; i + 1 < args.size(); ++i) {
            if (args[i] == "--config") {
                return std::filesystem::path(args[i + 1]);
            }
        }
        return {};
    }

    ParsedServeOptions applyServeConfig(std::string_view text, const ServeOptions& base) {
        ServeOptions options = base;
        // Editors that save UTF-8 with a byte order mark would otherwise turn the first key into garbage.
        if (text.starts_with("\xEF\xBB\xBF")) {
            text.remove_prefix(3);
        }
        std::size_t lineNumber = 0;
        while (!text.empty()) {
            ++lineNumber;
            const std::size_t end = text.find('\n');
            const std::string_view line = trim(text.substr(0, end));
            text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
            if (line.empty() || line.front() == '#') {
                continue;
            }
            const std::size_t equals = line.find('=');
            if (equals == std::string_view::npos) {
                return failed(std::format("line {}: expected key=value", lineNumber));
            }
            std::string error =
                setOption(options, trim(line.substr(0, equals)), trim(line.substr(equals + 1)));
            if (!error.empty()) {
                return failed(std::format("line {}: {}", lineNumber, error));
            }
        }
        return {.options = std::move(options), .error = {}, .help = false};
    }

    std::string serveConfigText(const ServeOptions& options) {
        return std::format("# The UDP port to listen on, 1..65535.\n"
                           "port={}\n"
                           "# The server's name in the log and LAN announcements (up to 64 UTF-8 bytes).\n"
                           "name={}\n"
                           "# Announce this server on the LAN, true or false.\n"
                           "beacon={}\n"
                           "# How many players the room seats at once, 1..12.\n"
                           "max-players={}\n"
                           "# The game's data dir (with packs/), which fixes the rules joiners must match.\n"
                           "data-dir={}\n"
                           "# The multiplayer maps the room offers.\n"
                           "maps-dir={}\n"
                           "# The log file, truncated at every start; empty = console only.\n"
                           "log={}\n",
                           options.port, options.name, options.beacon, options.maxPlayers,
                           options.dataDir.string(), options.mapsDir.string(), options.logFile.string());
    }

    ParsedServeOptions loadServeConfig(const std::filesystem::path& path, const ServeOptions& base) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return failed(std::format("cannot read the config file {}", path.string()));
        }
        const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        ParsedServeOptions parsed = applyServeConfig(text, base);
        if (!parsed.error.empty()) {
            parsed.error = std::format("{}: {}", path.string(), parsed.error);
        }
        return parsed;
    }

}
