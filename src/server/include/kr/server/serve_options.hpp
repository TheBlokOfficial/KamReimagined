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
    };

    struct ParsedServeOptions {
        std::optional<ServeOptions> options; // none on an error or on --help
        std::string error;                   // empty unless the arguments are wrong
        bool help = false;                   // --help was given
    };

    // The command-line usage text of the serve mode, several lines with a trailing newline.
    [[nodiscard]] std::string_view serveUsage() noexcept;

    // Parses the arguments after `serve`: --port <1..65535>, --data-dir <dir>, --maps-dir <dir>, --log
    // <file>,
    // --help. A flag left out keeps its value from `defaults`. An unknown flag, a missing value or a port
    // that is not a number in 1..65535 is an error naming the argument.
    [[nodiscard]] ParsedServeOptions parseServeOptions(std::span<const std::string_view> args,
                                                       const ServeOptions& defaults);

}
