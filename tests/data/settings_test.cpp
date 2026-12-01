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
    settings.display.uiScale = 3;
    settings.input.scrollSpeed = 17;
    settings.audio = {.sfxVolume = 3, .musicVolume = kMaxVolume, .musicEnabled = false, .shuffle = true};
    settings.menu.mapRadio = 2;
    settings.menu.mapPerRadio[1] = "Map \"with\" quotes";
    settings.menu.mapPerRadio[2] = "Żółw";
    settings.language = "svk";

    const auto file = dir.path / "settings.json";
    REQUIRE(writeSettings(file, settings));
    CHECK(readSettings(file) == settings);
    CHECK_FALSE(std::filesystem::exists(dir.path / "settings.json.tmp"));
}

TEST_CASE("settings: an invalid UI scale falls back to 1", "[data][settings]") {
    TempDir dir("kr_settings_test_uiscale");
    const auto file = dir.path / "settings.json";
    for (const char* bad : {"0", "4", "-2", "\"x2\""}) {
        writeFile(file, std::string("{\"display\":{\"uiScale\":") + bad + "}}");
        CHECK(readSettings(file).display.uiScale == 1);
    }
    writeFile(file, "{\"display\":{\"uiScale\":2}}");
    CHECK(readSettings(file).display.uiScale == 2);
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
