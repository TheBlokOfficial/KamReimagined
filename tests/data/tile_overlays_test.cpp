#include <kr/data/tile_overlays.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstddef>
#include <string>

using Catch::Matchers::ContainsSubstring;
using kr::data::OverlayTile;
using kr::data::parseTileOverlayRules;

namespace {

    // A valid file whose road entry `badMask` (if any) names the wrong mask.
    std::string rulesJson(std::size_t badMask = 99, std::size_t roadCount = 16) {
        std::string json = R"({"digStages": [{"tile": 249, "rotation": 0}, {"tile": 251, "rotation": 0},
            {"tile": 253, "rotation": 0}, {"tile": 255, "rotation": 2}], "roads": [)";
        for (std::size_t mask = 0; mask < roadCount; ++mask) {
            const std::size_t named = mask == badMask ? mask + 1 : mask;
            json += (mask == 0 ? "" : ",") + std::string("{\"mask\": ") + std::to_string(named) +
                    ", \"tile\": " + std::to_string(248 + mask) +
                    ", \"rotation\": " + std::to_string(mask % 4) + "}";
        }
        return json + "]}";
    }

}

TEST_CASE("parseTileOverlayRules reads dig stages and roads in mask order", "[data][overlay]") {
    const auto result = parseTileOverlayRules(rulesJson());
    REQUIRE(result.ok());
    CHECK(result.rules.digStages[0] == OverlayTile{249, 0});
    CHECK(result.rules.digStages[3] == OverlayTile{255, 2});
    for (std::size_t mask = 0; mask < kr::data::kRoadMaskCount; ++mask) {
        CHECK(result.rules.roads[mask].tile == 248 + mask);
        CHECK(result.rules.roads[mask].rotation == mask % 4);
    }
}

TEST_CASE("parseTileOverlayRules rejects a table that is not complete or in order", "[data][overlay]") {
    CHECK_THAT(parseTileOverlayRules(rulesJson(99, 15)).error.message, ContainsSubstring("16 entries"));
    CHECK_THAT(parseTileOverlayRules(rulesJson(5)).error.message, ContainsSubstring("must have 'mask' 5"));
    CHECK_THAT(parseTileOverlayRules(R"({"digStages": [], "roads": []})").error.message,
               ContainsSubstring("4 entries"));
    CHECK_THAT(
        parseTileOverlayRules(R"({"digStages": [{"tile": 1, "rotation": 4}, {}, {}, {}], "roads": []})")
            .error.message,
        ContainsSubstring("'rotation'"));
    CHECK_THAT(parseTileOverlayRules(R"({"roads": [], "fences": []})").error.message,
               ContainsSubstring("unknown key 'fences'"));
}

TEST_CASE("the shipped overlays.json matches KaM Remake's RoadsConnectivity", "[data][overlay]") {
    const auto result = kr::data::readTileOverlayRules(KR_TERRAIN_ASSETS_DIR "/overlays.json");
    REQUIRE(result.ok());
    // tile-overlays.md §1.1: straight 248, corner 250, T 252, crossing 254.
    CHECK(result.rules.roads[0] == OverlayTile{248, 0});
    CHECK(result.rules.roads[10] == OverlayTile{248, 1});
    CHECK(result.rules.roads[3] == OverlayTile{250, 3});
    CHECK(result.rules.roads[13] == OverlayTile{252, 2});
    CHECK(result.rules.roads[15] == OverlayTile{254, 0});
    CHECK(result.rules.digStages[1] == OverlayTile{251, 0});
}
