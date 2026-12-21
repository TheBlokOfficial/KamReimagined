#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// The options of the server's `serve` mode: one lobby on one port, which game clients join by address.
namespace kr::server {

    // What one serve run listens on and reads. Every path is used as given (relative to the working
    // directory).
    struct ServeOptions {
        std::uint16_t port = 56789; // the UDP port to listen on, 1..65535 (Remake's default server port)
        std::filesystem::path
            dataDir; // the game's data dir, with packs/ inside (the rules joiners must match)
        std::filesystem::path mapsDir; // the multiplayer maps the room offers (MapsMP)
        std::filesystem::path logFile; // the log file, truncated per run; empty = console only
        // The network saves the room offers and a passed return vote writes; no flag or config key sets it.
        std::filesystem::path savesMpDir;
        std::string name = "KaM Reimagined server"; // the server's name in the log and LAN announcements
        bool beacon = true;                         // announce this server on the LAN
        // How many players may be connected at once, 1..12; one more connection is not accepted.
        std::uint8_t maxPlayers = 12;
        // The config file named by --config; empty = none given. Read before the other flags apply, never
        // by parseServeOptions itself.
        std::filesystem::path configFile;
    };

    struct ParsedServeOptions {
        std::optional<ServeOptions> options; // none on an error or on --help
        std::string error;                   // empty unless the arguments or the file are wrong
        bool help = false;                   // --help was given
    };

    // The command-line usage text of the serve mode, several lines with a trailing newline, ending with the
    // exit codes.
    [[nodiscard]] std::string_view serveUsage() noexcept;

    // Parses the arguments after `serve`: --port <1..65535>, --data-dir <dir>, --maps-dir <dir>, --log
    // <file>, --name <text>, --beacon <true|false>, --max-players <1..12>, --config <file> (recorded in
    // `configFile` only),
    // --help. A flag left out keeps its value from `defaults`. An unknown flag, a missing value or a bad
    // value is an error naming the argument.
    [[nodiscard]] ParsedServeOptions parseServeOptions(std::span<const std::string_view> args,
                                                       const ServeOptions& defaults);

    // The value of --config in `args`, empty when it is absent or has no value.
    [[nodiscard]] std::filesystem::path findConfigPath(std::span<const std::string_view> args);

    // Applies a config file's text over `base`: one `key=value` per line, the keys being the long option
    // names without the dashes (port, data-dir, maps-dir, log, name, beacon, max-players); blank lines and
    // lines starting with `#` are skipped, and spaces around the key and the value are trimmed. An unknown
    // key, a line without `=` or a bad value is an error naming the line.
    [[nodiscard]] ParsedServeOptions applyServeConfig(std::string_view text, const ServeOptions& base);

    // The text of a config file with every option set to its value in `options`, each under a one-line `#`
    // comment saying what it does. applyServeConfig reads it back to the same options.
    [[nodiscard]] std::string serveConfigText(const ServeOptions& options);

    // Reads the file at `path` and applies it as applyServeConfig does; an unreadable file is an error.
    [[nodiscard]] ParsedServeOptions loadServeConfig(const std::filesystem::path& path,
                                                     const ServeOptions& base);

}
