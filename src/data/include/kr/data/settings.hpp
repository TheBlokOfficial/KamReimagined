#pragma once

#include <kr/data/json.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::data {

    // The settings file `<install dir>/settings.json` (ADR-0024). A plain value: the reader fills what the
    // file has and leaves the defaults elsewhere, so a missing key never fails.

    enum class WindowMode : std::uint8_t { Windowed, BorderlessFullscreen };

    inline constexpr int kMinWindowWidth = 1024;
    inline constexpr int kMinWindowHeight = 768;
    inline constexpr int kMaxWindowSize = 16384;
    // UI scale choices (deviation #16), in percent: 0 follows the window height (about 1440 pixels per 1.0),
    // else 100 to 200 in steps of 25.
    inline constexpr int kUiScaleAuto = 0;
    inline constexpr int kUiScale100 = 100;
    inline constexpr int kUiScaleMax = 200;
    inline constexpr int kUiScaleStep = 25;
    inline constexpr int kUiScaleStepHeight = 360; // the window height of one step, 1440 / 4
    inline constexpr int kMaxScrollSpeed =
        20; // slider position; the camera maps it to a speed (position x 2.5)
    inline constexpr std::size_t kMapRadioCount = 4; // Scenario, Mission, Tactic, Special

    struct DisplaySettings {
        int windowWidth = kMinWindowWidth;
        int windowHeight = kMinWindowHeight;
        // The restored (not maximised) client rectangle's top-left, when known; windowWidth and windowHeight
        // are that rectangle's size too, so a maximised window comes back maximised and restores to it.
        bool windowPositioned = false;
        int windowX = 0;
        int windowY = 0;
        bool windowMaximized = false;
        WindowMode windowMode = WindowMode::Windowed;
        bool vsync = true;
        // The UI scale choice (deviation #16): kUiScaleAuto or 100 to 200 in steps of 25; the window can
        // force it lower.
        int uiScale = kUiScaleAuto;
        // Remake's LoadFullFonts: all font atlases (Asian glyphs) even for a locale that does not need them.
        bool loadFullFonts = false;

        bool operator==(const DisplaySettings&) const = default;
    };

    struct InputSettings {
        int scrollSpeed = 2; // slider position 0..kMaxScrollSpeed

        bool operator==(const InputSettings&) const = default;
    };

    struct GameplaySettings {
        bool autosave = true; // Remake's default; interval and count are kr::game constants for now

        bool operator==(const GameplaySettings&) const = default;
    };

    // Slider positions like Remake's OPT_SLIDER_MAX; the audio maps a position to a gain (position / max).
    inline constexpr int kMaxVolume = 20;

    struct AudioSettings {
        int sfxVolume = kMaxVolume / 2; // 0 = mute; Remake's default is 0.5
        int musicVolume = kMaxVolume / 2;
        bool musicEnabled = true; // the "Disable music" checkbox, inverted
        bool shuffle = false;     // stored and shown; the playlist that uses it comes with ADR-0028 A9

        bool operator==(const AudioSettings&) const = default;
    };

    // The map editor page's lists: single-player, multiplayer, downloaded maps.
    inline constexpr std::size_t kEditorMapKindCount = 3;

    // The player name of an install nobody has named. Every such install sends it, so a lobby numbers a
    // clash of it instead of refusing the join.
    inline constexpr const char* kDefaultPlayerName = "NoName";

    // What the menu pages reopen on. Maps are identified by their folder name.
    struct MenuMemory {
        int mapRadio = 0;                                    // 0..kMapRadioCount-1
        std::array<std::string, kMapRadioCount> mapPerRadio; // empty = nothing remembered
        std::string lastSave;     // name (file stem) of the save last loaded; the Load page selects it
        std::string lastCampaign; // folder name of the campaign selected last on the Campaigns page
        // The server-list page's fields, with Remake's defaults (a visible default server name of our own).
        std::string playerName = kDefaultPlayerName;
        std::string serverName = "KaM Reimagined Server";
        std::string serverPort = "56789";
        std::string findAddress = "127.0.0.1";
        std::string findPort = "56789";
        std::string findRoom = "0";
        // The password last remembered in the lobby's room settings; plain text, as in Remake.
        std::string lastPassword;
        // The map editor page: the list it shows (0 single-player, 1 multiplayer), the size of a new map in
        // tiles (32..256), the map selected in each list (empty = none) and the favourite maps, each as
        // "<maps folder>/<map name>".
        int editorKind = 0;
        int editorWidth = 128;
        int editorHeight = 128;
        std::array<std::string, kEditorMapKindCount> editorMaps;
        std::vector<std::string> favouriteMaps;

        bool operator==(const MenuMemory&) const = default;
    };

    // How the map editor was left.
    struct EditorSettings {
        bool layersOpen = false;         // the box of map layers
        std::vector<std::string> layers; // ids of the layers drawn over the map

        bool operator==(const EditorSettings&) const = default;
    };

    struct Settings {
        EditorSettings editor;
        DisplaySettings display;
        InputSettings input;
        GameplaySettings gameplay;
        AudioSettings audio;
        MenuMemory menu;
        // UI language, a code of locales.txt; empty = never chosen. Kept verbatim: an unknown code is the
        // consumer's to replace.
        std::string language;
        // The maturity mode the player chose in Options (ADR-0033): true = developer mode. Empty = never
        // chosen, so the build's default applies; --dev / --player beat it.
        std::optional<bool> developerMode;

        bool operator==(const Settings&) const = default;
    };

    // Defaults when the file is missing. A malformed file (bad JSON or a root that is not an object) is
    // renamed to `<path>.bad`, replacing an older one, and defaults are returned; `error`, when given,
    // receives what was wrong so the caller can log it. Unknown keys are ignored, missing keys keep their
    // default and out-of-range values are clamped.
    [[nodiscard]] Settings readSettings(const std::filesystem::path& path, JsonError* error = nullptr);

    // Writes through a temp file and a rename. Keys of the file already there that `Settings` does not hold
    // are kept, at the root and inside each section. False when the file could not be written.
    [[nodiscard]] bool writeSettings(const std::filesystem::path& path, const Settings& settings);

}
