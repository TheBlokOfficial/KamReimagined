#include <kr/content/map_catalog.hpp>
#include <kr/content/map_locations.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

    kr::data::MissionCommand cmd(const char* name, std::vector<std::optional<std::int32_t>> params = {}) {
        return {.name = name, .params = std::move(params), .text = {}};
    }

}

// MP maps write the capability commands bare under SET_CURR_PLAYER; Remake reads a missing parameter as -1.
TEST_CASE("readMapLocations takes a bare capability command for the current location", "[content][maps]") {
    const std::vector<kr::data::MissionCommand> commands{cmd("SET_CURR_PLAYER", {1}), cmd("SET_USER_PLAYER"),
                                                         cmd("SET_AI_PLAYER"), cmd("SET_ADVANCED_AI_PLAYER")};
    const auto result = kr::content::readMapLocations(commands, 2);
    CHECK_FALSE(result.locations[0].canBeHuman);
    CHECK(result.locations[1].canBeHuman);
    CHECK(result.locations[1].canBeClassicAI);
    CHECK(result.locations[1].canBeAdvancedAI);
}

TEST_CASE("readMapLocations follows SET_CURR_PLAYER and defaults", "[content][maps]") {
    using Kind = kr::content::LocationColor::Kind;
    const std::vector<kr::data::MissionCommand> commands{
        cmd("SET_USER_PLAYER", {-1}), // no current player yet: ignored
        cmd("SET_HUMAN_PLAYER", {2}),     cmd("SET_USER_PLAYER", {0}),  cmd("SET_CURR_PLAYER", {1}),
        cmd("SET_USER_PLAYER", {-1}),     cmd("SET_AI_PLAYER", {-1}),   cmd("SET_ALLIANCE", {0, 1}),
        cmd("SET_ALLIANCE", {2, 0}),      cmd("SET_ALLIANCE", {1, 1}), // itself: ignored
        cmd("SET_MAP_COLOR", {0x1FF}),    cmd("SET_CURR_PLAYER", {2}),  cmd("SET_ADVANCED_AI_PLAYER", {-1}),
        cmd("SET_RGB_COLOR", {0x030201}), cmd("SET_MAP_COLOR", {7}), // the last colour command wins
        cmd("SET_CURR_PLAYER", {9}),                                 // out of range: no target
        cmd("SET_USER_PLAYER", {-1}),     cmd("SET_HUMAN_PLAYER", {9}),
    };
    const auto result = kr::content::readMapLocations(commands, 3);
    REQUIRE(result.locations.size() == 3);
    CHECK(result.defaultHuman == 2);
    CHECK(result.locations[0].canBeHuman);
    CHECK(result.locations[1].canBeHuman);
    CHECK(result.locations[1].canBeClassicAI);
    CHECK_FALSE(result.locations[1].canBeAdvancedAI);
    CHECK(result.locations[2].canBeHuman);
    CHECK(result.locations[2].canBeAdvancedAI);

    CHECK(result.locations[0].color.kind == Kind::Default);
    CHECK(result.locations[1].color.kind == Kind::Palette);
    CHECK(result.locations[1].color.paletteIndex == 0xFF);
    CHECK(result.locations[2].color.kind == Kind::Palette);
    CHECK(result.locations[2].color.paletteIndex == 7);

    CHECK(result.allied[1][0]);
    CHECK_FALSE(result.allied[1][1]);
    CHECK_FALSE(result.allied[1][2]);
    CHECK_FALSE(result.allied[0][1]); // one direction only, as written in the file
    CHECK_FALSE(result.allied[2][0]);
}

// Remake's IsColorCloseToColors with MIN_PLAYER_COLOR_DIST 0.15 (KM_CommonUtils.pas, KM_Defaults.pas:418).
TEST_CASE("colorsAwayFrom drops the palette colours closer than 0.15 to a fixed colour", "[content][maps]") {
    const std::vector<kr::data::Rgb8> palette = {{0xEB, 0, 0}, {0xFF, 0xFF, 0xFF}, {0x83, 0x83, 0x83}};
    // 0x20 = 0.125 away in one channel: dropped; 0x26 = 0.149: dropped; 0x27 = 0.153: kept.
    CHECK(kr::content::colorsAwayFrom(palette, std::vector<kr::data::Rgb8>{{0xCB, 0, 0}}).size() == 2);
    CHECK(kr::content::colorsAwayFrom(palette, std::vector<kr::data::Rgb8>{{0xEB, 0x26, 0}}).size() == 2);
    CHECK(kr::content::colorsAwayFrom(palette, std::vector<kr::data::Rgb8>{{0xEB, 0x27, 0}}).size() == 3);
    CHECK(kr::content::colorsAwayFrom(palette, {}).size() == 3);
    const auto kept = kr::content::colorsAwayFrom(palette, std::vector<kr::data::Rgb8>{{0xFF, 0xFF, 0xFF}});
    REQUIRE(kept.size() == 2);
    CHECK(kept[0] == kr::data::Rgb8{0xEB, 0, 0});
    CHECK(kept[1] == kr::data::Rgb8{0x83, 0x83, 0x83});
}

TEST_CASE("readMapLocations decodes SET_RGB_COLOR as BBGGRR", "[content][maps]") {
    const std::vector<kr::data::MissionCommand> commands{cmd("SET_CURR_PLAYER", {0}),
                                                         cmd("SET_RGB_COLOR", {0x030201})};
    const auto result = kr::content::readMapLocations(commands, 1);
    REQUIRE(result.locations.size() == 1);
    CHECK(result.locations[0].color.kind == kr::content::LocationColor::Kind::Rgb);
    CHECK(result.locations[0].color.rgb == kr::data::Rgb8{.r = 1, .g = 2, .b = 3});
}

TEST_CASE("MapCatalog fills the locations of every shipped map", "[content][maps]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto catalog = kr::content::MapCatalog::scan(std::filesystem::path(kamDir) / "Maps", {});
    REQUIRE_FALSE(catalog.maps().empty());
    for (const kr::content::MapEntry& map : catalog.maps()) {
        INFO(map.name);
        CHECK(map.locations.locations.size() == static_cast<std::size_t>(map.locCount));
        CHECK(map.locations.allied.size() == static_cast<std::size_t>(map.locCount));
    }
    const auto it = std::ranges::find(catalog.maps(), "A new Beginning", &kr::content::MapEntry::name);
    REQUIRE(it != catalog.maps().end());
    REQUIRE(it->locCount > 0);
    CHECK(it->locations.locations[static_cast<std::size_t>(it->locations.defaultHuman)].canBeHuman);
}
