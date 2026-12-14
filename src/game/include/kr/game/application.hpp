#pragma once

#include <kr/content/match_request.hpp>
#include <kr/core/logger.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::game {

    // Seed of the generated world when --map-seed is not given: the same world the menu starts.
    inline constexpr std::uint64_t kDefaultMapSeed = content::kDefaultGeneratedSeed;

    // Edge of the generated world when --map-size is not given, and the range --map-size accepts per side.
    // The minimum is the KaM Remake editor's smallest map; the maximum is the largest map the simulation
    // supports (sim::Terrain::kMaxEdge, checked in command_line.cpp), far above the editor's 256 so that
    // debugging can use big worlds.
    inline constexpr std::int32_t kDefaultMapEdge = content::kDefaultGeneratedEdge;
    inline constexpr std::int32_t kMinMapEdge = 32;
    inline constexpr std::int32_t kMaxMapEdge = 1024;

    struct ApplicationOptions {
        // --frames N: quit with exit code 0 after N rendered frames (smoke tests, CI).
        std::optional<std::int64_t> maxFrames;
        // --seed N: the match seed behind every random stream of the simulation (ADR-0002 point 5). Without
        // it the game draws one when the mission starts and prints it, so --seed replays that run. A lobby
        // match takes the room's seed; there --seed is the room's entropy, so the same lobby history under
        // the same --seed gives the same match, and it never overrides the seed the room sent.
        std::optional<std::uint64_t> matchSeed;
        // --map-seed N: seed of the randomly generated world. With --map it keeps the default and only picks
        // the variants of looks computed after editing.
        std::uint64_t mapSeed = kDefaultMapSeed;
        // --map-size N | WxH: edges of the generated world in tiles, kMinMapEdge..kMaxMapEdge each. Excludes
        // --map, because a map file brings its own size.
        std::int32_t mapWidth = kDefaultMapEdge;
        std::int32_t mapHeight = kDefaultMapEdge;
        // --map <path>: KaM / KaM Remake .map file to start on instead of a generated world, or the directory
        // of one (see resolveMapPath; parseCommandLine stores the resolved file). Empty = generate. Excludes
        // --map-seed and --map-size, because they only shape the generated world.
        std::filesystem::path mapPath;
        // --scenario <file.json>: scenario test file (docs/design/scenario-tests.md) to start on instead of a
        // map; its seed and local hand are the defaults for --seed and --hand. Empty = none. Excludes --map,
        // --map-seed, --map-size and --terrain-editor, which belong to a map or to editing it.
        std::filesystem::path scenarioPath;
        // --smooth-units: draw units between their positions of the last two ticks. Off by default: KaM
        // Remake moves a unit together with its animation frame once per tick, so its feet do not slide.
        bool smoothUnits = false;
        // --dynamic-fog: a --map or generated match plays dynamic fog (ADR-0029), as a skirmish from the menu
        // does; without it the command line keeps classic fog. Until the S5 mode selector lands.
        bool dynamicFog = false;
        // --unlock-campaigns: development and testing switch; every campaign mission is selectable regardless
        // of the saved progress.
        bool unlockCampaigns = false;
        // --dev (false) / --player (true): the maturity mode of the menus (ADR-0033). Unset by the parser
        // when neither is given, and then the setting (Settings::developerMode) or else playerBuild decides.
        // The flag only sets the mode at startup: the first toggle of the Options checkbox replaces it, and
        // it is never written to the settings.
        std::optional<bool> playerMode;
        // The build's default mode, set by app from KR_PLAYER_BUILD: true = player mode.
        bool playerBuild = false;
        // --lang <code>: language of the UI texts, a code of KaM Remake's data/locales.txt. An unknown code
        // falls back to English with a warning.
        std::string language = "pol";
        // True when --lang was given: it wins over the language stored in the settings and is not written
        // back.
        bool languageGiven = false;
        // --hand N: the hand the player commands. Taken only for a hand a human controls; otherwise the first
        // such hand (0 if none) with a warning.
        std::optional<std::uint8_t> hand;
        // --terrain-editor: the terrain editor reacts to the mouse and keys (H / K, Q / E, buttons). Off, the
        // mouse and keys are free for the player's own UI.
        bool terrainEditor = false;
        // Set by --map, --scenario, --map-seed and --map-size: the game starts that match at once instead of
        // opening the main menu. --seed and --frames alone leave the menu on.
        bool startMatch = false;
        // Directory with the game's own data files (data/terrain/terrain_kinds.json and
        // terrain_transitions.json). Not a CLI option: app sets it to the "data" directory next to the
        // executable.
        std::filesystem::path dataDir = "data";
        // Directory with the shipped maps (one folder per map). Not a CLI option: app sets it to the "Maps"
        // directory next to the executable.
        std::filesystem::path mapsDir = "Maps";
        // Directory with the shipped multiplayer maps (one folder per map). Not a CLI option: app sets it to
        // the "MapsMP" directory next to the executable.
        std::filesystem::path mapsMpDir = "MapsMP";
        // Directory with the campaigns (one folder per campaign), copied next to the executable at configure
        // time. Not a CLI option: app sets it to the "Campaigns" directory next to the executable.
        std::filesystem::path campaignsDir = "Campaigns";
        // The settings file (settings.json) and the saves directory (Saves, created on the first save). Not
        // CLI options: app sets them next to the executable.
        std::filesystem::path settingsPath = "settings.json";
        std::filesystem::path savesDir = "Saves";
    };

    struct CommandLineResult {
        ApplicationOptions options;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // One-line usage text for error messages.
    inline constexpr std::string_view kCommandLineUsage =
        "usage: kam_reimagined [--frames N] [--seed N] "
        "[[--map-seed N] [--map-size N|WxH] | --map <file.map | map dir> | --scenario <file.json>] "
        "[--smooth-units] [--lang <code>] [--hand N] [--terrain-editor] "
        "[--unlock-campaigns (dev/testing: all campaign missions selectable)] "
        "[--dev | --player (force developer or player mode of the menus)]";

    struct MapPathResult {
        std::filesystem::path path; // the .map file to load
        std::string error;          // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // The .map file behind a --map argument. A file path is returned as given (it is opened, and reported,
    // when the map loads). For a directory, which is how KaM Remake keeps a map (Maps/TSK01/TSK01.map next
    // to TSK01.dat ...): <dir>/<dir name>.map if it exists, else the directory's only *.map file, else an
    // error naming the directory and listing the .map files when there are several.
    [[nodiscard]] MapPathResult resolveMapPath(const std::filesystem::path& path);

    // Parses the arguments after the program name. Unknown arguments are an error, so typos are not ignored.
    [[nodiscard]] CommandLineResult parseCommandLine(std::span<const std::string_view> args);

    // Whether the run reads and writes settings.json: not the silent runs (--frames, --scenario), which
    // must neither depend on nor change the player's settings.
    [[nodiscard]] inline bool shouldPersistSettings(const ApplicationOptions& options) noexcept {
        return !options.maxFrames && options.scenarioPath.empty();
    }

    // Opens the game window and runs the main loop: fixed 10 Hz simulation ticks, rendering every frame.
    // Returns the process exit code (0 = closed normally or frame limit reached, 1 = startup failed).
    // `logger` receives the game shell's diagnostics and outlives the call.
    [[nodiscard]] int runApplication(const ApplicationOptions& options, core::Logger& logger);

}
