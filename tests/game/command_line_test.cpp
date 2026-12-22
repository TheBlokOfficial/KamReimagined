#include <kr/game/application.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

using kr::game::parseCommandLine;

namespace {

    kr::game::CommandLineResult parse(std::vector<std::string_view> args) {
        return parseCommandLine(args);
    }

    // A fresh directory under the system temp directory, removed with the object.
    struct TempDir {
        std::filesystem::path path;

        TempDir() {
            static int counter = 0;
            path = std::filesystem::temp_directory_path() /
                   ("kr_command_line_test_" + std::to_string(++counter) + "_" +
                    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::filesystem::create_directories(path);
        }
        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;
        ~TempDir() {
            std::error_code ec;
            std::filesystem::remove_all(path, ec);
        }
    };

    void touch(const std::filesystem::path& file) {
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file).put('\n');
    }

}

TEST_CASE("parseCommandLine accepts no arguments", "[game][cli]") {
    const auto result = parse({});
    CHECK(result.ok());
    CHECK_FALSE(result.options.maxFrames.has_value());
}

TEST_CASE("parseCommandLine takes --editor-show: it reads its list and refuses what it cannot show",
          "[game][cli]") {
    const auto result =
        parse({"--editor", "new", "--editor-show", "tab=height,kind=8,size=3,shape=square,at=40:41,paint"});
    REQUIRE(result.ok());
    REQUIRE(result.options.editorShow.has_value());
    const kr::game::EditorShow& show = *result.options.editorShow;
    CHECK(show.page == kr::game::EditorShow::Page::Height);
    CHECK(show.kind == 8);
    CHECK(show.size == 3);
    CHECK(show.squareBrush == true);
    REQUIRE(show.tile.has_value());
    CHECK(show.tile->x == 40);
    CHECK(show.tile->y == 41);
    CHECK(show.paint);

    for (const char* bad : {"tab=town", "kind=0", "size=33", "shape=star", "at=40", "paint",
                            "tab=players,at=1:1,paint", "size=3,"}) {
        INFO(bad);
        CHECK_FALSE(parse({"--editor", "new", "--editor-show", bad}).ok());
    }
    CHECK_FALSE(parse({"--editor-show", "size=3"}).ok());
}

TEST_CASE("the flags --dev and --player force the maturity mode, none leaves it to the build",
          "[game][cli]") {
    CHECK_FALSE(parse({}).options.playerMode.has_value());
    CHECK(parse({"--player"}).options.playerMode == true);
    CHECK(parse({"--dev"}).options.playerMode == false);
    CHECK(parse({"--player", "--dev"}).options.playerMode == false);
}

TEST_CASE("parseCommandLine reads --frames N", "[game][cli]") {
    const auto result = parse({"--frames", "120"});
    REQUIRE(result.ok());
    REQUIRE(result.options.maxFrames.has_value());
    CHECK(*result.options.maxFrames == 120);
}

TEST_CASE("parseCommandLine takes --screenshot only with --frames", "[game][cli]") {
    const auto result = parse({"--screenshot", "shot.png", "--frames", "5"});
    REQUIRE(result.ok());
    CHECK(result.options.screenshotPath == std::filesystem::path("shot.png"));
    CHECK_FALSE(parse({"--screenshot", "shot.png"}).ok());
    CHECK_FALSE(parse({"--frames", "5", "--screenshot"}).ok());
}

TEST_CASE("parseCommandLine reads --camera x,y[,zoom] and --window-size WxH", "[game][cli]") {
    const auto result = parse({"--camera", "30,40,0.5", "--window-size", "1600x900"});
    REQUIRE(result.ok());
    REQUIRE(result.options.camera.has_value());
    CHECK(result.options.camera->centreX == 30.5F);
    CHECK(result.options.camera->centreY == 40.5F);
    CHECK(result.options.camera->zoom == 0.5F);
    REQUIRE(result.options.windowSize.has_value());
    CHECK(result.options.windowSize->width == 1600);
    CHECK(result.options.windowSize->height == 900);
    CHECK(parse({"--camera", "30,40"}).options.camera->zoom == kr::game::kDefaultZoom);
    for (const std::string_view bad : {"30", "30,", "30,40,", "30,40,9", "30,40,nan", "-1,4"}) {
        CHECK_FALSE(parse({"--camera", bad}).ok());
    }
    CHECK_FALSE(parse({"--window-size", "800x600"}).ok());
    CHECK_FALSE(parse({"--window-size", "1600"}).ok());
}

TEST_CASE("settings.json is persisted except in --frames and --scenario runs", "[game][cli]") {
    CHECK(kr::game::shouldPersistSettings(parse({}).options));
    CHECK(kr::game::shouldPersistSettings(parse({"--map-seed", "3"}).options));
    CHECK_FALSE(kr::game::shouldPersistSettings(parse({"--frames", "60"}).options));
    CHECK_FALSE(kr::game::shouldPersistSettings(parse({"--scenario", "a.json"}).options));
}

TEST_CASE("parseCommandLine skips the menu only for a match option", "[game][cli]") {
    CHECK_FALSE(parse({}).options.startMatch);
    CHECK_FALSE(parse({"--frames", "5", "--seed", "7", "--hand", "1"}).options.startMatch);
    CHECK(parse({"--map-seed", "7"}).options.startMatch);
    CHECK(parse({"--map-size", "64"}).options.startMatch);
    CHECK(parse({"--scenario", "a.json"}).options.startMatch);
}

TEST_CASE("parseCommandLine defaults the seeds and the KaM directory", "[game][cli]") {
    const auto result = parse({});
    CHECK(result.options.mapSeed == kr::game::kDefaultMapSeed);
    CHECK_FALSE(result.options.matchSeed.has_value()); // drawn at the start of the mission
}

TEST_CASE("parseCommandLine reads --map-seed N and --seed N", "[game][cli]") {
    const auto result = parse({"--map-seed", "0", "--frames", "3"});
    REQUIRE(result.ok());
    CHECK(result.options.mapSeed == 0);
    CHECK_FALSE(result.options.matchSeed.has_value());
    CHECK(*result.options.maxFrames == 3);
    CHECK(parse({"--map-seed", "18446744073709551615"}).options.mapSeed == 18446744073709551615ULL);

    const auto match = parse({"--seed", "18446744073709551615"});
    REQUIRE(match.ok());
    CHECK(match.options.matchSeed == 18446744073709551615ULL);
    CHECK(match.options.mapSeed == kr::game::kDefaultMapSeed);
    CHECK(parse({"--seed", "0"}).options.matchSeed == 0U);
}

TEST_CASE("parseCommandLine rejects bad --seed and --map-seed, and the removed --kam-dir", "[game][cli]") {
    for (const std::string_view option : {"--seed", "--map-seed"}) {
        CHECK_FALSE(parse({option}).ok());
        CHECK_FALSE(parse({option, "-1"}).ok());
        CHECK_FALSE(parse({option, "1e3"}).ok());
        CHECK_FALSE(parse({option, "18446744073709551616"}).ok());
    }
    CHECK_FALSE(parse({"--kam-dir", "D:\\Games\\KaM Remake"}).ok());
}

TEST_CASE("parseCommandLine reads --map path", "[game][cli]") {
    CHECK(parse({}).options.mapPath.empty());
    const auto result = parse({"--map", "Campaigns\\TSK01\\TSK01.map", "--frames", "2"});
    REQUIRE(result.ok());
    CHECK(result.options.mapPath == std::filesystem::path("Campaigns\\TSK01\\TSK01.map"));
    CHECK(result.options.mapSeed == kr::game::kDefaultMapSeed);
    // The match seed replays a mission as well as a generated world.
    CHECK(parse({"--map", "a.map", "--seed", "3"}).options.matchSeed == 3U);
}

TEST_CASE("parseCommandLine rejects a missing --map path and --map with --map-seed", "[game][cli]") {
    CHECK_FALSE(parse({"--map"}).ok());
    CHECK_FALSE(parse({"--map", ""}).ok());
    CHECK_FALSE(parse({"--map", "a.map", "--map-seed", "3"}).ok());
    CHECK_FALSE(parse({"--map-seed", "1", "--map", "a.map"}).ok());
}

TEST_CASE("resolveMapPath leaves a file path alone and finds the .map of a map directory", "[game][cli]") {
    namespace fs = std::filesystem;
    const TempDir temp;
    CHECK(kr::game::resolveMapPath("missing\\a.map").path == fs::path("missing\\a.map"));

    // <dir name>.map wins over other .map files.
    touch(temp.path / "TSK01" / "TSK01.map");
    touch(temp.path / "TSK01" / "TSK01.dat");
    touch(temp.path / "TSK01" / "other.map");
    CHECK(kr::game::resolveMapPath(temp.path / "TSK01").path == temp.path / "TSK01" / "TSK01.map");
    // A trailing separator does not hide the directory name.
    CHECK(kr::game::resolveMapPath(temp.path / "TSK01" / "").path == temp.path / "TSK01" / "TSK01.map");

    // Without a file of that name, the only .map file is taken.
    touch(temp.path / "Renamed" / "start.map");
    touch(temp.path / "Renamed" / "start.dat");
    CHECK(kr::game::resolveMapPath(temp.path / "Renamed").path == temp.path / "Renamed" / "start.map");

    const auto parsed = parse({"--map", (temp.path / "TSK01").string()});
    REQUIRE(parsed.ok());
    CHECK(parsed.options.mapPath == temp.path / "TSK01" / "TSK01.map");
}

TEST_CASE("resolveMapPath finds the .map of a directory whose name is not ASCII", "[game][cli]") {
    namespace fs = std::filesystem;
    const TempDir temp;
    const fs::path dir = temp.path / fs::path(u8"Mapa żółta");
    touch(dir / fs::path(u8"Mapa żółta.map"));
    touch(dir / "other.map");
    CHECK(kr::game::resolveMapPath(dir).path == dir / fs::path(u8"Mapa żółta.map"));
}

TEST_CASE("resolveMapPath rejects a map directory without a single .map file", "[game][cli]") {
    const TempDir temp;
    touch(temp.path / "Empty" / "readme.txt");
    touch(temp.path / "Several" / "a.map");
    touch(temp.path / "Several" / "b.map");

    const auto none = kr::game::resolveMapPath(temp.path / "Empty");
    CHECK_FALSE(none.ok());
    CHECK(none.error.find("Empty") != std::string::npos);
    CHECK(none.error.find("no .map file") != std::string::npos);

    const auto several = kr::game::resolveMapPath(temp.path / "Several");
    CHECK_FALSE(several.ok());
    CHECK(several.error.find("Several") != std::string::npos);
    CHECK(several.error.find("a.map") != std::string::npos);
    CHECK(several.error.find("b.map") != std::string::npos);

    CHECK_FALSE(parse({"--map", (temp.path / "Several").string()}).ok());
}

TEST_CASE("parseCommandLine reads --map-size N and WxH, 128x128 by default", "[game][cli]") {
    CHECK(parse({}).options.mapWidth == 128);
    CHECK(parse({}).options.mapHeight == 128);

    const auto square = parse({"--map-size", "64"});
    REQUIRE(square.ok());
    CHECK(square.options.mapWidth == 64);
    CHECK(square.options.mapHeight == 64);

    const auto rectangle = parse({"--map-size", "160x96", "--map-seed", "5"});
    REQUIRE(rectangle.ok());
    CHECK(rectangle.options.mapWidth == 160);
    CHECK(rectangle.options.mapHeight == 96);

    // Well beyond the KaM Remake editor's 256, up to the largest map the simulation supports.
    const auto largest = parse({"--map-size", "1024x1024"});
    REQUIRE(largest.ok());
    CHECK(largest.options.mapWidth == 1024);
    CHECK(parse({"--map-size", "32x1024"}).ok());
    CHECK(parse({"--map-size", "32"}).ok());
}

TEST_CASE("parseCommandLine rejects a bad --map-size and --map-size with --map", "[game][cli]") {
    for (const std::string_view size :
         {"", "31", "1025", "0", "-64", "64x", "x64", "64x31", "1025x64", "64x64x64", "64 x 64", "6e1",
          "0x40", "99999999999999999999", "64X64"}) {
        INFO("--map-size '" << size << "'");
        CHECK_FALSE(parse({"--map-size", size}).ok());
    }
    CHECK_FALSE(parse({"--map-size"}).ok());
    CHECK_FALSE(parse({"--map", "a.map", "--map-size", "64"}).ok());
    CHECK_FALSE(parse({"--map-size", "64", "--map", "a.map"}).ok());
}

TEST_CASE("parseCommandLine reads --smooth-units, off by default", "[game][cli]") {
    CHECK_FALSE(parse({}).options.smoothUnits);
    const auto result = parse({"--smooth-units", "--frames", "2"});
    REQUIRE(result.ok());
    CHECK(result.options.smoothUnits);
    CHECK(*result.options.maxFrames == 2);
}

TEST_CASE("parseCommandLine reads --lang, --hand and --terrain-editor", "[game][cli]") {
    const auto defaults = parse({});
    CHECK(defaults.options.language == "pol");
    CHECK_FALSE(defaults.options.hand.has_value());
    CHECK_FALSE(defaults.options.terrainEditor);

    const auto result = parse({"--lang", "eng", "--hand", "26", "--terrain-editor"});
    REQUIRE(result.ok());
    CHECK(result.options.language == "eng");
    CHECK(result.options.hand == 26);
    CHECK(result.options.terrainEditor);
    CHECK(parse({"--hand", "0"}).options.hand == 0);
}

TEST_CASE("parseCommandLine reads --gizmo and its layer ids", "[game][cli]") {
    CHECK_FALSE(parse({}).options.gizmo);

    const auto bare = parse({"--gizmo"});
    REQUIRE(bare.ok());
    CHECK(bare.options.gizmo);
    CHECK(bare.options.gizmoLayers.empty());

    const auto named = parse({"--gizmo=passability.walk,passability.fish"});
    REQUIRE(named.ok());
    CHECK(named.options.gizmo);
    CHECK(named.options.gizmoLayers == std::vector<std::string>{"passability.walk", "passability.fish"});

    for (const std::string_view bad : {"--gizmo=", "--gizmo=passability.walk,", "--gizmo=walk"}) {
        INFO(bad);
        const auto result = parse({bad});
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("passability.walk_road") != std::string::npos);
    }
}

TEST_CASE("parseCommandLine reads --editor with a map file or new", "[game][cli]") {
    CHECK_FALSE(parse({}).options.editorMap.has_value());

    const auto file = parse({"--editor", "a.map", "--frames", "5"});
    REQUIRE(file.ok());
    CHECK(file.options.editorMap == std::filesystem::path("a.map"));
    CHECK_FALSE(file.options.startMatch);

    const auto fresh = parse({"--map-size", "96x64", "--editor", "new"});
    REQUIRE(fresh.ok());
    REQUIRE(fresh.options.editorMap.has_value());
    CHECK(fresh.options.editorMap->empty());
    CHECK(fresh.options.mapWidth == 96);
    CHECK(fresh.options.mapHeight == 64);
    CHECK_FALSE(fresh.options.startMatch);

    CHECK_FALSE(parse({"--editor"}).ok());
    CHECK_FALSE(parse({"--editor", ""}).ok());
    CHECK_FALSE(parse({"--editor", "new", "--map", "a.map"}).ok());
    CHECK_FALSE(parse({"--editor", "new", "--map-seed", "3"}).ok());
    CHECK_FALSE(parse({"--editor", "new", "--scenario", "a.json"}).ok());
    CHECK_FALSE(parse({"--editor", "a.map", "--map-size", "64"}).ok());
}

TEST_CASE("parseCommandLine rejects a bad --lang and --hand", "[game][cli]") {
    CHECK_FALSE(parse({"--lang"}).ok());
    CHECK_FALSE(parse({"--lang", ""}).ok());
    for (const std::string_view hand : {"", "-1", "27", "1e1", "x"}) {
        INFO("--hand '" << hand << "'");
        CHECK_FALSE(parse({"--hand", hand}).ok());
    }
    CHECK_FALSE(parse({"--hand"}).ok());
}

TEST_CASE("parseCommandLine reads --scenario, with --seed and --hand beside it", "[game][cli]") {
    CHECK(parse({}).options.scenarioPath.empty());
    const auto result = parse({"--seed", "9", "--scenario", "walk.json", "--hand", "3"});
    REQUIRE(result.ok());
    CHECK(result.options.scenarioPath == std::filesystem::path("walk.json"));
    CHECK(*result.options.matchSeed == 9);
    CHECK(result.options.hand == 3);
}

TEST_CASE("parseCommandLine rejects --scenario without a path or with a map option", "[game][cli]") {
    CHECK_FALSE(parse({"--scenario"}).ok());
    CHECK_FALSE(parse({"--scenario", ""}).ok());
    // The order of the arguments does not matter.
    for (const std::vector<std::string_view>& args :
         std::vector<std::vector<std::string_view>>{{"--scenario", "a.json", "--map", "a.map"},
                                                    {"--map", "a.map", "--scenario", "a.json"},
                                                    {"--scenario", "a.json", "--terrain-editor"},
                                                    {"--terrain-editor", "--scenario", "a.json"},
                                                    {"--scenario", "a.json", "--map-seed", "1"},
                                                    {"--map-size", "64", "--scenario", "a.json"}}) {
        const auto result = parse(args);
        INFO("first argument '" << args.front() << "'");
        CHECK_FALSE(result.ok());
        CHECK(result.error.find("--scenario") != std::string::npos);
    }
}

TEST_CASE("parseCommandLine rejects bad input", "[game][cli]") {
    CHECK_FALSE(parse({"--frames"}).ok());
    CHECK_FALSE(parse({"--frames", "0"}).ok());
    CHECK_FALSE(parse({"--frames", "-3"}).ok());
    CHECK_FALSE(parse({"--frames", "12x"}).ok());
    CHECK_FALSE(parse({"--frames", ""}).ok());
    CHECK_FALSE(parse({"--fullscreen"}).ok());
}
