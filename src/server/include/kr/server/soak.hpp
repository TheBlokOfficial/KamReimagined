#pragma once

#include <kr/core/logger.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// The headless host (docs/design/multiplayer.md, phase 7): a match run with no window, no player and no
// network, the AI hands driven through the same Host path a solo game takes, its state hash logged at a fixed
// cadence so two runs, or two platforms, compare by diffing their logs.
namespace kr::server {

    // What one soak run plays. Every path is used as given (relative to the working directory).
    struct SoakOptions {
        std::filesystem::path dataDir; // the game's data dir, with packs/ inside
        std::filesystem::path mapPath; // a mission .map file
        std::uint64_t seed = 1;        // the match seed
        std::uint64_t ticks = 12000;   // the run stops when the world's tick count reaches this
        std::uint64_t hashEvery = 10;  // a hash line at every tick count divisible by this; 0 = none
        std::filesystem::path logFile; // the log file, truncated per run; empty = console only
        bool dynamicFog = false;
        bool benchHash =
            false; // time the state hash against the tick on every tick and log a summary at the end
    };

    struct ParsedOptions {
        std::optional<SoakOptions> options; // none on an error or on --help
        std::string error;                  // empty unless the arguments are wrong
        bool help = false;                  // --help was given
    };

    // The command-line usage text, several lines with a trailing newline.
    [[nodiscard]] std::string_view usage() noexcept;

    // Parses the arguments after the program name: --data-dir <dir>, --map <file>, --seed <u64>,
    // --ticks <u64>, --hash-every <u64 >= 1>, --log <file>, --dynamic-fog, --bench-hash, --help. A flag left
    // out keeps its value from `defaults`. An unknown flag, a missing or malformed value, or a zero
    // --hash-every is an error naming the argument.
    [[nodiscard]] ParsedOptions parseOptions(std::span<const std::string_view> args,
                                             const SoakOptions& defaults);

    // The text of one hash line (the logger adds the "info: " prefix): "tick=<tick> event=hash hash=<16
    // lowercase hex digits>", no timestamp, so two runs diff line by line.
    [[nodiscard]] std::string hashLineText(std::uint64_t tick, std::uint64_t hash);

    struct SoakResult {
        bool ok = false;
        std::uint64_t tick = 0;      // the world's tick count at the end
        std::uint64_t finalHash = 0; // the state hash at the end
    };

    // Loads the data, assembles the mission of `options` and ticks it to options.ticks: a start line, a hash
    // line every options.hashEvery ticks, an end line, and the assembly's notes as warnings, all to `log`.
    // A load or assembly failure is logged as an error and returns ok = false. Deterministic: the same
    // options and data give the same lines. With benchHash, every tick is also timed with the wall clock (the
    // tick without its hash, and the hash alone), and two "event=bench" lines at the end give the median and
    // maximum in microseconds over all ticks and over the last quarter; those lines vary from run to run.
    [[nodiscard]] SoakResult runSoak(const SoakOptions& options, core::Logger& log);

}
