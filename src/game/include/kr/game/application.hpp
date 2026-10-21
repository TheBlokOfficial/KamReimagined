#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::game {

    // Seed of the generated world when --map-seed is not given; fixed, so every plain start shows the same
    // map.
    inline constexpr std::uint64_t kDefaultMapSeed = 1;

    struct ApplicationOptions {
        // --frames N: quit with exit code 0 after N rendered frames (smoke tests, CI).
        std::optional<std::int64_t> maxFrames;
        // --seed N: the match seed behind every random stream of the simulation (ADR-0002 point 5). Without
        // it the game draws one when the mission starts and prints it, so --seed replays that run.
        std::optional<std::uint64_t> matchSeed;
        // --map-seed N: seed of the randomly generated world. With --map it keeps the default and only picks
        // the variants of looks computed after editing.
        std::uint64_t mapSeed = kDefaultMapSeed;
        // --map <path>: KaM / KaM Remake .map file to start on instead of a generated world; empty =
        // generate. Excludes --map-seed, because the map seed only shapes the generated world.
        std::filesystem::path mapPath;
        // --kam-dir <path>: KaM Remake installation to read Tileset.rxx and data/defines/tiles.json from, and
        // the optional map object files Trees_a.rxx and data/defines/mapelem.dat and house files Houses_a.rxx
        // and data/defines/houses.dat; empty = use KR_KAM_REMAKE_DIR.
        std::filesystem::path kamDir;
        // --smooth-units: draw units between their positions of the last two ticks. Off by default: KaM
        // Remake moves a unit together with its animation frame once per tick, so its feet do not slide.
        bool smoothUnits = false;
        // Directory with the game's own data files (data/terrain/terrain_kinds.json and
        // terrain_transitions.json). Not a CLI option: app sets it to the "data" directory next to the
        // executable.
        std::filesystem::path dataDir = "data";
    };

    struct CommandLineResult {
        ApplicationOptions options;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // One-line usage text for error messages.
    inline constexpr std::string_view kCommandLineUsage =
        "usage: kam_reimagined [--frames N] [--seed N] [--map-seed N | --map <file.map>] "
        "[--kam-dir <KaM Remake dir>] [--smooth-units]";

    // Parses the arguments after the program name. Unknown arguments are an error, so typos are not ignored.
    [[nodiscard]] CommandLineResult parseCommandLine(std::span<const std::string_view> args);

    // Opens the game window and runs the main loop: fixed 10 Hz simulation ticks, rendering every frame.
    // Returns the process exit code (0 = closed normally or frame limit reached, 1 = startup failed).
    [[nodiscard]] int runApplication(const ApplicationOptions& options);

}
