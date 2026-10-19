#include <kr/data/terrain_transitions.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using kr::data::ComboTile;
using kr::data::MaskUsage;
using kr::data::parseTerrainTransitions;
using kr::data::TerrainKindTable;

namespace {

    TerrainKindTable testKinds() {
        TerrainKindTable table;
        table.kinds = {{"tkCustom", {}}, {"tkGrass", {}}, {"tkMoss", {}}};
        return table;
    }

    // Smallest valid file; `combo`, `masks` and `computedLayers` replace their sections.
    constexpr const char* kMinimalMasks = R"([
        {"kind": "mkSoft1", "type": "tmt2Straight", "main": 4949},
        {"kind": "mkSoft1", "type": "tmt3Straight", "main": 4951, "extra": 4949}])";

    std::string
    transitionsJson(const std::string& combo = "[]", const std::string& masks = kMinimalMasks,
                    const std::string& computedLayers = R"({"maskKind": "mkSoft1", "blendingLvl": 9})") {
        return R"({"computedLayers": )" + computedLayers + R"(, "combo": )" + combo + R"(,
            "randomTiling": [{"kind": "tkGrass", "oneIn": 6, "variants": [{"tile": 1, "weight": 3}]}],
            "specialTiles": [{"kind": "tkCustom", "tiles": [24, 25]}],
            "maskKinds": [{"number": 0, "name": "mkNone", "usage": "pixel"},
                          {"number": 1, "name": "mkSoft1", "usage": "alpha"}],
            "maskTypes": [{"number": 1, "name": "tmt2Straight", "layers": 2},
                          {"number": 0, "name": "tmtNone", "layers": 1},
                          {"number": 2, "name": "tmt3Straight", "layers": 3}],
            "masks": )" +
               masks + "}";
    }

    TerrainKindTable realKinds() {
        const auto result =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result.table;
    }

    std::uint8_t kind(const TerrainKindTable& kinds, const char* name) {
        const auto number = kinds.findByName(name);
        REQUIRE(number);
        return *number;
    }

    bool sameTile(const std::optional<ComboTile>& tile, std::uint16_t tileId, std::uint8_t rotation) {
        return tile && tile->tileId == tileId && tile->rotation == rotation;
    }

}

TEST_CASE("parseTerrainTransitions reads every section", "[data][terrain]") {
    const auto result = parseTerrainTransitions(
        transitionsJson(R"([{"upper": "tkMoss", "lower": "tkGrass", "oneCorner": {"tile": 19, "rotation": 2},
                             "threeCorners": {"tile": 9, "rotation": 0}}])"),
        testKinds());
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& transitions = result.transitions;

    REQUIRE(transitions.combos.size() == 1);
    const auto* combo = transitions.findCombo(1, 2);
    REQUIRE(combo != nullptr);
    CHECK(combo == transitions.findCombo(2, 1));
    CHECK(combo->upper == 2);
    CHECK(combo->lower == 1);
    CHECK(sameTile(combo->byUpperCorners[0], 19, 2));
    CHECK_FALSE(combo->byUpperCorners[1]);
    CHECK(sameTile(combo->byUpperCorners[2], 9, 0));
    CHECK(transitions.findCombo(0, 1) == nullptr);

    const auto* tiling = transitions.findRandomTiling(1);
    REQUIRE(tiling != nullptr);
    CHECK(tiling->oneIn == 6);
    REQUIRE(tiling->variants.size() == 1);
    CHECK(tiling->variants[0].tileId == 1);
    CHECK(tiling->variants[0].weight == 3);

    REQUIRE(transitions.specialTiles.size() == 1);
    CHECK(transitions.specialTiles[0].kind == 0);
    CHECK(transitions.specialTiles[0].tileIds == std::vector<std::uint16_t>{24, 25});

    REQUIRE(transitions.maskKinds.size() == 2);
    CHECK(transitions.maskKinds[1].name == "mkSoft1");
    CHECK(transitions.maskKinds[1].usage == MaskUsage::Alpha);
    REQUIRE(transitions.maskTypes.size() == 3);
    CHECK(transitions.maskTypes[0].name == "tmtNone");
    CHECK(transitions.maskTypes[2].layers == 3);

    const auto* mask = transitions.findMask(1, 2);
    REQUIRE(mask != nullptr);
    CHECK(mask->mainTileId == 4951);
    CHECK(mask->extraTileId == std::uint16_t{4949});
    CHECK_FALSE(transitions.findMask(1, 1)->extraTileId);

    CHECK(transitions.computedLayers.maskKind == 1);
    CHECK(transitions.computedLayers.blendingLvl == 9);
}

TEST_CASE("parseTerrainTransitions validates computedLayers", "[data][terrain]") {
    const auto kinds = testKinds();
    const auto error = [&kinds](const std::string& computedLayers) {
        return parseTerrainTransitions(transitionsJson("[]", kMinimalMasks, computedLayers), kinds)
            .error.message;
    };
    CHECK(error(R"({"maskKind": "mkSoft1", "blendingLvl": 0})").empty());
    CHECK(error(R"({"maskKind": "mkSoft1", "blendingLvl": 15})").empty());
    CHECK_THAT(error(R"({"maskKind": "mkSoft1", "blendingLvl": 16})"), ContainsSubstring("0..15"));
    CHECK_THAT(error(R"({"maskKind": "mkNone", "blendingLvl": 8})"),
               ContainsSubstring("'mkNone' has no mask images"));
    CHECK_THAT(error(R"({"maskKind": "mkSoft9", "blendingLvl": 8})"),
               ContainsSubstring("unknown 'maskKind' 'mkSoft9'"));
    CHECK_THAT(error(R"({"blendingLvl": 8})"), ContainsSubstring("maskKind"));
    CHECK_THAT(error(R"({"maskKind": "mkSoft1", "blendingLvl": 8, "noise": 1})"),
               ContainsSubstring("unknown key 'noise'"));
    CHECK_THAT(error("[]"), ContainsSubstring("must be an object"));
    CHECK_FALSE(parseTerrainTransitions(R"({"combo": [], "randomTiling": [], "specialTiles": [],
        "maskKinds": [{"number": 0, "name": "mkNone", "usage": "pixel"}],
        "maskTypes": [{"number": 0, "name": "tmtNone", "layers": 1}], "masks": []})",
                                        kinds)
                    .ok());
}

TEST_CASE("parseTerrainTransitions rejects inconsistent data with a position", "[data][terrain]") {
    const auto kinds = testKinds();
    const auto comboError = [&kinds](const std::string& combo) {
        return parseTerrainTransitions(transitionsJson(combo), kinds).error;
    };
    const auto unknown = comboError("[\n{\"upper\": \"tkLava\", \"lower\": \"tkGrass\"}]");
    CHECK(unknown.toString() == "2:11: unknown terrain kind 'tkLava'");
    CHECK_THAT(
        comboError(R"([{"upper": "tkGrass", "lower": "tkMoss", "oneCorner": {"tile": 1, "rotation": 0}}])")
            .message,
        ContainsSubstring("higher kind number"));
    CHECK_THAT(
        comboError(R"([{"upper": "tkMoss", "lower": "tkGrass", "oneCorner": {"tile": 1, "rotation": 4}}])")
            .message,
        ContainsSubstring("'rotation' must be an integer in 0..3"));
    CHECK_THAT(comboError(R"([{"upper": "tkMoss", "lower": "tkGrass"}])").message,
               ContainsSubstring("needs at least one"));
    CHECK_THAT(comboError(R"([{"upper": "tkMoss", "lower": "tkGrass", "half": {"tile": 1, "rotation": 0}}])")
                   .message,
               ContainsSubstring("unknown key 'half'"));
    CHECK_THAT(
        comboError(R"([{"upper": "tkMoss", "lower": "tkGrass", "oneCorner": {"tile": 1, "rotation": 0}},
                             {"upper": "tkMoss", "lower": "tkGrass", "oneCorner": {"tile": 2, "rotation": 0}}])")
            .message,
        ContainsSubstring("already listed"));

    const auto maskError = [&kinds](const std::string& masks) {
        return parseTerrainTransitions(transitionsJson("[]", masks), kinds).error.message;
    };
    CHECK_THAT(maskError(R"([{"kind": "mkSoft1", "type": "tmt2Straight", "main": 4949}])"),
               ContainsSubstring("no mask for 'mkSoft1' and 'tmt3Straight'"));
    CHECK_THAT(maskError(R"([{"kind": "mkNone", "type": "tmt2Straight", "main": 4949}])"),
               ContainsSubstring("'mkNone' has no mask images"));
    CHECK_THAT(maskError(R"([{"kind": "mkHard", "type": "tmt2Straight", "main": 4949}])"),
               ContainsSubstring("unknown 'kind' 'mkHard'"));
}

TEST_CASE("terrain_transitions.json matches KaM Remake's tables", "[data][terrain]") {
    const TerrainKindTable kinds = realKinds();
    const auto result = kr::data::readTerrainTransitions(
        std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_transitions.json", kinds);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& transitions = result.transitions;

    // Off-diagonal non-zero cells of Combo (KM_TerrainPainter.pas), RandomTiling rows with variants,
    // SPECIAL_TILES + OTHER_WATER_TILES, 5 mask kinds x 7 mask types.
    CHECK(transitions.combos.size() == 121);
    CHECK(transitions.randomTiling.size() == 14);
    REQUIRE(transitions.specialTiles.size() == 2);
    CHECK(transitions.specialTiles[0].kind == kind(kinds, "tkCustom"));
    CHECK(transitions.specialTiles[0].tileIds.size() == 29);
    CHECK(transitions.specialTiles[1].kind == kind(kinds, "tkWater"));
    CHECK(transitions.specialTiles[1].tileIds == std::vector<std::uint16_t>{193, 208, 209, 240, 244});
    CHECK(transitions.maskKinds.size() == 6);
    CHECK(transitions.maskTypes.size() == 8);
    CHECK(transitions.masks.size() == 35);

    // Combo {Moss} x {Grass} = (-19, -18, 9): the sign becomes a half turn.
    const auto* moss = transitions.findCombo(kind(kinds, "tkMoss"), kind(kinds, "tkGrass"));
    REQUIRE(moss != nullptr);
    CHECK(sameTile(moss->byUpperCorners[0], 19, 2));
    CHECK(sameTile(moss->byUpperCorners[1], 18, 2));
    CHECK(sameTile(moss->byUpperCorners[2], 9, 0));
    // {Water} x {Grass} = (123, -125, 127).
    const auto* water = transitions.findCombo(kind(kinds, "tkWater"), kind(kinds, "tkGrass"));
    REQUIRE(water != nullptr);
    CHECK(sameTile(water->byUpperCorners[0], 123, 0));
    CHECK(sameTile(water->byUpperCorners[1], 125, 2));
    CHECK(sameTile(water->byUpperCorners[2], 127, 0));
    // {Abyss} x {Water} = (245, 0, 0): only the one-corner tile exists.
    const auto* abyss = transitions.findCombo(kind(kinds, "tkAbyss"), kind(kinds, "tkWater"));
    REQUIRE(abyss != nullptr);
    CHECK(sameTile(abyss->byUpperCorners[0], 245, 0));
    CHECK_FALSE(abyss->byUpperCorners[1]);
    CHECK_FALSE(abyss->byUpperCorners[2]);
    // {Lava} x {GoldMount} = (-15, 7, 7): lava adds a quarter turn on top of the sign.
    const auto* lava = transitions.findCombo(kind(kinds, "tkLava"), kind(kinds, "tkGoldMount"));
    REQUIRE(lava != nullptr);
    CHECK(sameTile(lava->byUpperCorners[0], 15, 3));
    CHECK(sameTile(lava->byUpperCorners[1], 7, 1));
    CHECK(transitions.findCombo(kind(kinds, "tkGrass"), kind(kinds, "tkCustom")) == nullptr);

    // RandomTiling Coal: (11, 152, 153, 154, 154, 154, 155, 155, 155, 155, 263, 263), always random.
    const auto* coal = transitions.findRandomTiling(kind(kinds, "tkCoal"));
    REQUIRE(coal != nullptr);
    CHECK(coal->oneIn == 1);
    REQUIRE(coal->variants.size() == 5);
    CHECK(coal->variants[2].tileId == 154);
    CHECK(coal->variants[2].weight == 3);
    CHECK(coal->variants[3].weight == 4);
    const auto* grass = transitions.findRandomTiling(kind(kinds, "tkGrass"));
    REQUIRE(grass != nullptr);
    CHECK(grass->oneIn == 6);
    CHECK(transitions.findRandomTiling(kind(kinds, "tkGravel")) == nullptr);

    // TILE_MASKS_FOR_LAYERS: mkSoft2 x tmt3Opposite = (4961, 4962); mkGradient x tmt2Diagonal = (4990, -1).
    const std::uint8_t mkSoft2 = 2;
    const std::uint8_t mkGradient = 5;
    const std::uint8_t tmt2Diagonal = 2;
    const std::uint8_t tmt3Opposite = 6;
    CHECK(transitions.maskKinds[mkGradient].name == "mkGradient");
    CHECK(transitions.maskKinds[mkGradient].usage == MaskUsage::Alpha);
    CHECK(transitions.maskTypes[tmt3Opposite].name == "tmt3Opposite");
    CHECK(transitions.maskTypes[tmt3Opposite].layers == 3);
    const auto* opposite = transitions.findMask(mkSoft2, tmt3Opposite);
    REQUIRE(opposite != nullptr);
    CHECK(opposite->mainTileId == 4961);
    CHECK(opposite->extraTileId == std::uint16_t{4962});
    const auto* diagonal = transitions.findMask(mkGradient, tmt2Diagonal);
    REQUIRE(diagonal != nullptr);
    CHECK(diagonal->mainTileId == 4990);
    CHECK_FALSE(diagonal->extraTileId);

    // ADR-0006 point 3: computed tiles draw Soft2 masks with blending level 8 (the Remake's brush default).
    CHECK(transitions.maskKinds[transitions.computedLayers.maskKind].name == "mkSoft2");
    CHECK(transitions.computedLayers.blendingLvl == 8);
}
