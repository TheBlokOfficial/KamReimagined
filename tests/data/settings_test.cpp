#include <kr/data/settings.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

using namespace kr::data;

namespace {

    struct TempDir {
        std::filesystem::path path;

        explicit TempDir(const char* name) : path(std::filesystem::temp_directory_path() / name) {
            std::filesystem::remove_all(path);
            std::filesystem::create_directories(path);
        }
        ~TempDir() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    };

    void writeFile(const std::filesystem::path& path, const std::string& text) {
        std::ofstream(path, std::ios::binary) << text;
    }

}

TEST_CASE("settings round trip", "[data][settings]") {
    TempDir dir("kr_settings_test_1");
    Settings settings;
    settings.display.windowWidth = 1600;
    settings.display.windowHeight = 900;
    settings.display.windowPositioned = true;
    settings.display.windowX = -1280; // a monitor left of the primary one
    settings.display.windowY = 40;
    settings.display.windowMaximized = true;
    settings.display.windowMode = WindowMode::BorderlessFullscreen;
    settings.display.vsync = false;
    settings.display.loadFullFonts = true;
    settings.display.uiScale = 150;
    settings.input.scrollSpeed = 17;
    settings.gameplay = {.autosave = false};
    settings.audio = {.sfxVolume = 3, .musicVolume = kMaxVolume, .musicEnabled = false, .shuffle = true};
    settings.menu.mapRadio = 2;
    settings.menu.mapPerRadio[1] = "Map \"with\" quotes";
    settings.menu.mapPerRadio[2] = "Żółw";
    settings.menu.lastCampaign = "The Shattered Kingdom";
    settings.language = "svk";
    settings.editor = {.layersOpen = true, .layers = {"terrain.grid", "tiles.mines"}};

    const auto file = dir.path / "settings.json";
    REQUIRE(writeSettings(file, settings));
    CHECK(readSettings(file) == settings);
    CHECK_FALSE(std::filesystem::exists(dir.path / "settings.json.tmp"));
}

TEST_CASE("settings: the server-list fields round-trip and default when absent", "[data][settings]") {
    TempDir dir("kr_settings_test_server_fields");
    const auto file = dir.path / "settings.json";

    Settings settings;
    settings.menu.playerName = "Zażółć";
    settings.menu.serverName = "My \"room\"";
    settings.menu.serverPort = "1234";
    settings.menu.findAddress = "example.org";
    settings.menu.findPort = "99";
    settings.menu.findRoom = "7";
    settings.menu.lastPassword = "pa\"ss 1";
    REQUIRE(writeSettings(file, settings));
    CHECK(readSettings(file) == settings);

    writeFile(file, R"({"menu": {"lastSave": "x"}})");
    const Settings older = readSettings(file);
    CHECK(older.menu.lastSave == "x");
    CHECK(older.menu.playerName == "NoName");
    CHECK(older.menu.serverName == "KaM Reimagined Server");
    CHECK(older.menu.serverPort == "56789");
    CHECK(older.menu.findAddress == "127.0.0.1");
    CHECK(older.menu.findPort == "56789");
    CHECK(older.menu.findRoom == "0");
    CHECK(older.menu.lastPassword.empty());
}

TEST_CASE("settings: the map editor fields round-trip and default in an older file", "[data][settings]") {
    TempDir dir("kr_settings_test_editor_fields");
    const auto file = dir.path / "settings.json";

    Settings settings;
    settings.menu.editorKind = 1;
    settings.menu.editorWidth = 33;
    settings.menu.editorHeight = 256;
    settings.menu.editorMaps = {"A", "Żółw", ""};
    settings.menu.favouriteMaps = {"Maps/A", "MapsMP/B"};
    REQUIRE(writeSettings(file, settings));
    CHECK(readSettings(file) == settings);

    writeFile(file, R"({"menu": {"lastSave": "x"}})");
    const Settings older = readSettings(file);
    CHECK(older.menu.editorKind == 0);
    CHECK(older.menu.editorWidth == 128);
    CHECK(older.menu.editorHeight == 128);
    CHECK(older.menu.editorMaps == MenuMemory{}.editorMaps);
    CHECK(older.menu.favouriteMaps.empty());
}

TEST_CASE("settings: saving keeps the keys it does not know", "[data][settings]") {
    TempDir dir("kr_settings_test_unknown");
    const auto file = dir.path / "settings.json";
    writeFile(file, R"({"future": {"a": [1, 2.5, "x"]}, "developerMode": true,
                        "menu": {"other": "kept", "lastSave": "old"},
                        "display": {"windowX": 5, "windowY": 6, "gamma": 7}})");

    Settings settings;
    settings.menu.lastSave = "new";
    REQUIRE(writeSettings(file, settings));
    CHECK(readSettings(file) == settings); // what was left out on purpose does not come back

    const auto text = readTextFile(file);
    REQUIRE(text);
    const JsonParseResult written = parseJson(*text);
    const JsonValue root = written.document.root();
    CHECK(root.find("future").find("a").size() == 3);
    CHECK(root.find("menu").find("other").asString() == "kept");
    CHECK(root.find("display").find("gamma").asInt64() == 7);
}

TEST_CASE("settings: a stale minimapClassic key is ignored", "[data][settings]") {
    TempDir dir("kr_settings_test_classic");
    const auto file = dir.path / "settings.json";
    writeFile(file, R"({"gameplay": {"autosave": false, "minimapClassic": true}})");
    CHECK_FALSE(readSettings(file).gameplay.autosave);
}

TEST_CASE("settings: the developer mode is unset unless the file says so and round-trips",
          "[data][settings]") {
    TempDir dir("kr_settings_test_devmode");
    const auto file = dir.path / "settings.json";
    // An old file without the key: unset, so the build default applies.
    writeFile(file, R"({"gameplay": {"autosave": false}})");
    CHECK_FALSE(readSettings(file).developerMode.has_value());
    for (const bool value : {false, true}) {
        Settings settings;
        settings.developerMode = value;
        REQUIRE(writeSettings(file, settings));
        CHECK(readSettings(file).developerMode == value);
    }
    writeFile(file, R"({"developerMode": "yes"})"); // a wrong type counts as unset
    CHECK_FALSE(readSettings(file).developerMode.has_value());
}

TEST_CASE("settings: the UI scale reads 100 to 200 in 25 steps, old values map, the rest is Auto",
          "[data][settings]") {
    TempDir dir("kr_settings_test_uiscale");
    const auto file = dir.path / "settings.json";
    const auto read = [&](const char* value) {
        writeFile(file, std::string("{\"display\":{\"uiScale\":") + value + "}}");
        return readSettings(file).display.uiScale;
    };
    for (const char* good : {"100", "125", "150", "175", "200"}) {
        CHECK(read(good) == std::stoi(good));
    }
    CHECK(read("1") == 100); // the first version's x1
    CHECK(read("2") == 0);   // its x2 and x3 asked for "bigger": Auto
    CHECK(read("3") == 0);
    for (const char* bad : {"0", "4", "-2", "130", "225", "\"x2\""}) {
        CHECK(read(bad) == 0);
    }
}

TEST_CASE("settings: missing file gives defaults and creates nothing", "[data][settings]") {
    TempDir dir("kr_settings_test_2");
    const auto file = dir.path / "settings.json";
    CHECK(readSettings(file) == Settings{});
    CHECK(Settings{}.display.windowWidth == 1024);
    CHECK(Settings{}.display.windowHeight == 768);
    CHECK_FALSE(std::filesystem::exists(file));
}

TEST_CASE("settings: malformed file is kept aside as .bad", "[data][settings]") {
    TempDir dir("kr_settings_test_3");
    const auto file = dir.path / "settings.json";
    writeFile(dir.path / "settings.json.bad", "older");
    writeFile(file, "{ \"display\": ");

    JsonError error;
    CHECK(readSettings(file, &error) == Settings{});
    CHECK_FALSE(error.empty());
    CHECK_FALSE(std::filesystem::exists(file));
    CHECK(readTextFile(dir.path / "settings.json.bad") == "{ \"display\": ");

    writeFile(file, "[1, 2]"); // valid JSON, wrong root
    CHECK(readSettings(file, &error) == Settings{});
    CHECK_FALSE(std::filesystem::exists(file));
}

TEST_CASE("settings: missing and unknown keys, bad values", "[data][settings]") {
    TempDir dir("kr_settings_test_4");
    const auto file = dir.path / "settings.json";
    writeFile(file, R"({
        "future": {"x": 1},
        "display": {"windowWidth": 99999, "windowHeight": 100, "vsync": "yes", "extra": true},
        "input": {"scrollSpeed": 99},
        "menu": {"mapRadio": 7, "mapPerRadio": ["A", 5, "C", "D", "ignored"]}
    })");

    const Settings settings = readSettings(file);
    CHECK(std::filesystem::exists(file));
    CHECK(settings.display.windowWidth == kMaxWindowSize);
    CHECK(settings.display.windowHeight == kMinWindowHeight);
    CHECK(settings.display.vsync == Settings{}.display.vsync); // wrong type = missing
    CHECK(settings.display.windowMode == WindowMode::Windowed);
    CHECK(settings.input.scrollSpeed == kMaxScrollSpeed);
    CHECK(settings.menu.mapRadio == 3);
    CHECK(settings.menu.mapPerRadio[0] == "A");
    CHECK(settings.menu.mapPerRadio[1].empty());
    CHECK(settings.menu.mapPerRadio[3] == "D");
}

TEST_CASE("settings: audio defaults, missing keys and clamping", "[data][settings]") {
    // Remake's volumes default to 0.5 of 20 slider steps, music on.
    CHECK(Settings{}.audio == AudioSettings{10, 10, true, false});

    TempDir dir("kr_settings_test_5");
    const auto file = dir.path / "settings.json";
    writeFile(file, R"({"audio": {"sfxVolume": -4, "musicVolume": 99, "shuffle": 1}})");
    const Settings settings = readSettings(file);
    CHECK(settings.audio.sfxVolume == 0);
    CHECK(settings.audio.musicVolume == kMaxVolume);
    CHECK(settings.audio.musicEnabled);  // missing = default
    CHECK_FALSE(settings.audio.shuffle); // wrong type = missing
}

TEST_CASE("settings: a file without a window position stays unpositioned", "[data][settings]") {
    TempDir dir("kr_settings_test_pos");
    const auto file = dir.path / "settings.json";
    writeFile(file, R"({"display":{"windowWidth":1280,"windowHeight":800,"windowX":50}})");
    const Settings settings = readSettings(file);
    CHECK(settings.display.windowWidth == 1280);
    CHECK_FALSE(settings.display.windowPositioned); // one coordinate alone is no position
    CHECK_FALSE(settings.display.windowMaximized);
}
