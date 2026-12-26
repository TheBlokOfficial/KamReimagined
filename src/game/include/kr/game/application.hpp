#pragma once

#include <kr/content/match_request.hpp>
#include <kr/core/logger.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/run_paths.hpp>
#include <kr/ui/build_panel.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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

    // A window's client size in pixels.
    struct WindowSize {
        int width = 0;
        int height = 0;
    };

    // The state --editor-show opens the map editor in, for pictures of it. What is unset stays as the editor
    // opens.
    struct EditorShow {
        // A tab of the side column with its sub-tab. The first three are in the order of the Terrain
        // sub-tabs.
        enum class Page : std::uint8_t {
            Painting,
            Height,
            Objects,
            Houses,
            Units,
            Players,
            Menu,
            HouseLocks,
            UnitLocks,
            TradeLocks,
            Problems, // the list of the map's problems, over the Terrain tab
            Resize,   // the size page of the Menu tab
            Generator // the Terrain tab's fourth sub-tab
        };
        std::optional<Page> page;
        bool flat = false;                // the flat terrain switch of the overlays box is on
        bool hideMountains = false;       // mountains are unticked in the Layers box
        bool hideObjects = false;         // map objects are unticked in the Layers box
        bool viewLayers = false;          // the Layers box is open
        std::optional<std::uint8_t> kind; // number of a ground kind the Painting page offers
        // A tree species picked on the Objects page, by its young tree's object; other numbers pick none.
        std::optional<std::uint8_t> species;
        // A map object picked on the Objects page, by its number; one the page offers none of picks none.
        std::optional<std::uint8_t> object;
        std::optional<std::int32_t> size;   // the value of the brush bar, cut to its range
        std::optional<bool> squareBrush;    // false: the circle
        std::optional<sim::TilePos> tile;   // the pointer stays on this tile, counted from 0
        std::optional<ui::BuildMode> build; // the tool of the Houses page
        std::optional<std::uint8_t> house;  // a house type of the build grid, chosen in place of `build`
        std::optional<std::uint8_t> unit;   // a unit type chosen on the Units page
        // The numbers of the Units page: a group's members and columns, a shoal's fish.
        std::optional<std::int32_t> count;
        std::optional<std::int32_t> columns;
        std::optional<std::int32_t> fish;
        std::optional<std::uint8_t> direction; // a group's facing, 0..7 clockwise from north
        std::array<std::int32_t, 4> sides{};   // of the size page: left, top, right, bottom
        // The settings of the Generator page; a value outside what its control offers is cut to it, and
        // team counts it does not offer for the players are not taken.
        std::optional<std::int32_t> players;
        std::optional<std::int32_t> teams; // 0 is free for all
        std::optional<std::int32_t> mapSize;
        std::optional<std::uint64_t> seed; // kept as a typed one is
        // Pressed in this order once the editor is up, after `paint` and `select`: Generate, the question's
        // Generate where one is asked, Undo, Redo. A run is waited for, so the first picture shows its end.
        bool generate = false;
        bool confirm = false;
        bool undo = false;
        bool redo = false;
        bool paint = false;  // one left click of the page's tool at `tile`, held for a second; needs `tile`
        bool select = false; // selects what stands at `tile`, after `paint`; needs `tile`
    };

    struct ApplicationOptions {
        // --frames N: quit with exit code 0 after N rendered frames (smoke tests, CI).
        std::optional<std::int64_t> maxFrames;
        // --screenshot <file.png>: the last of the --frames N frames is also written to this file, at the
        // framebuffer's size; the exit code is 1 when it cannot be. Empty = none. Needs --frames.
        std::filesystem::path screenshotPath;
        // --camera x,y[,zoom]: the camera every match and the editor of this run start with, in place of
        // their own: tile (x, y) at the view centre, at `zoom` (1 by default, within
        // kMinZoomFloor..kMaxZoom). The view is still brought inside the map.
        std::optional<Camera> camera;
        // --window-size WxH: the client size of the window in pixels, in place of the remembered one and not
        // maximised or borderless; kMinWindowWidth x kMinWindowHeight of the settings or larger.
        std::optional<WindowSize> windowSize;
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
        // --map <path>: KaM / KaM Remake .map file or .krmap file of the project's own format to start on
        // instead of a generated world, or the directory of one (see resolveMapPath; parseCommandLine stores
        // the resolved file). Empty = generate. Excludes
        // --map-seed and --map-size, because they only shape the generated world.
        std::filesystem::path mapPath;
        // --scenario <file.json>: scenario test file (docs/design/scenario-tests.md) to start on instead of a
        // map; its seed and local hand are the defaults for --seed and --hand. Empty = none. Excludes --map,
        // --map-seed and --map-size, which belong to a map.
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
        // --gizmo[=id,...]: debug layers over the match map, those of the listed ids on. A developer build
        // only, and never with another machine in the match. The parser accepts only known ids.
        bool gizmo = false;
        std::vector<std::string> gizmoLayers;
        // --editor <file.map | map dir | new>: the run opens the map editor instead of the main menu; closing
        // the editor leaves the menu. The .map file to edit (resolved as for --map), or empty for a new grass
        // map of mapWidth x mapHeight. Unset = no editor. Excludes --map, --map-seed and --scenario, and with
        // a file also --map-size.
        std::optional<std::filesystem::path> editorMap;
        // --editor-show <key=value,...>: see EditorShow. Needs --editor; the exit code of a --frames run is 1
        // when the tile is not on the map.
        std::optional<EditorShow> editorShow;
        // Set by --map, --scenario, --map-seed and --map-size: the game starts that match at once instead of
        // opening the main menu. --seed and --frames alone leave the menu on.
        bool startMatch = false;
    };

    struct CommandLineResult {
        ApplicationOptions options;
        std::string error; // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // One-line usage text for error messages.
    inline constexpr std::string_view kCommandLineUsage =
        "usage: kam_reimagined [--frames N [--screenshot <file.png>]] [--camera x,y[,zoom]] "
        "[--window-size WxH] [--seed N] "
        "[[--map-seed N] [--map-size N|WxH] | --map <file.map | map dir> | --scenario <file.json> | "
        "--editor <file.map | map dir | new [--map-size N|WxH]> [--editor-show <key=value,...>]] "
        "[--smooth-units] [--lang <code>] [--hand N] [--gizmo[=id,...]] "
        "[--unlock-campaigns (dev/testing: all campaign missions selectable)] "
        "[--dev | --player (force developer or player mode of the menus)]";

    struct MapPathResult {
        std::filesystem::path path; // the .map or .krmap file to load
        std::string error;          // empty on success

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // The map file behind a --map argument. A file path is returned as given (it is opened, and reported,
    // when the map loads). For a directory, which is how KaM Remake keeps a map (Maps/TSK01/TSK01.map next
    // to TSK01.dat ...): <dir>/<dir name>.krmap if it exists, else <dir>/<dir name>.map, else the
    // directory's only *.map file, else an error naming the directory and listing the .map files when there
    // are several.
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
    // `paths` says where the run reads and writes its files. `logger` receives the game shell's diagnostics
    // and outlives the call.
    [[nodiscard]] int runApplication(const ApplicationOptions& options, const RunPaths& paths,
                                     core::Logger& logger);

}
