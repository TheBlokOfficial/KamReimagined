#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::game {

    // Seed of the generated world when --seed is not given; fixed, so every plain start shows the same map.
    inline constexpr std::uint64_t kDefaultMapSeed = 1;

    struct ApplicationOptions {
        // --frames N: quit with exit code 0 after N rendered frames (smoke tests, CI).
        std::optional<std::int64_t> maxFrames;
        // --seed N: seed of the randomly generated world.
        std::uint64_t seed = kDefaultMapSeed;
        // --kam-dir <path>: KaM Remake installation to read Tileset.rxx from; empty = use KR_KAM_REMAKE_DIR.
        std::filesystem::path kamDir;
        // Directory with the game's own data files (data/terrain/terrain_kinds.json). Not a CLI option: app
        // sets it to the "data" directory next to the executable.
        std::filesystem::path dataDir = "data";
    };

    struct CommandLineResult {
        ApplicationOptions options;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Parses the arguments after the program name. Unknown arguments are an error, so typos are not ignored.
    [[nodiscard]] CommandLineResult parseCommandLine(std::span<const std::string_view> args);

    // Opens the game window and runs the main loop: fixed 10 Hz simulation ticks, rendering every frame.
    // Returns the process exit code (0 = closed normally or frame limit reached, 1 = startup failed).
    [[nodiscard]] int runApplication(const ApplicationOptions& options);

}
