#include <kr/data/deposit_table.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

using Catch::Matchers::ContainsSubstring;
using kr::data::Deposit;
using kr::data::DepositResource;
using kr::data::parseDeposits;
using kr::data::TerrainKindTable;

namespace {

    TerrainKindTable realKinds() {
        const auto result =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result.table;
    }

    kr::data::DepositTable realDeposits(const TerrainKindTable& kinds) {
        const auto result =
            kr::data::readDeposits(std::string(KR_TERRAIN_ASSETS_DIR) + "/deposits.json", kinds);
        INFO(result.error.toString());
        REQUIRE(result.ok());
        return result.table;
    }

}

TEST_CASE("parseDeposits rejects malformed tables", "[data][deposits]") {
    const TerrainKindTable kinds = realKinds();
    const auto message = [&](const std::string& json) { return parseDeposits(json, kinds).error.message; };

    CHECK_THAT(message(R"({"deposits": [{"resource": "silver", "stage": 1, "tiles": [1], "flags": {}}]})"),
               ContainsSubstring("unknown name 'silver'"));
    CHECK_THAT(
        message(R"({"deposits": [{"resource": "coal", "exhausted": true, "tiles": [1], "flags": {}}]})"),
        ContainsSubstring("only iron and gold"));
    CHECK_THAT(
        message(R"({"deposits": [{"resource": "stone", "stage": 1, "ground": "tkNoSuchKind", "tiles": [1],
                          "flags": {}}]})"),
        ContainsSubstring("unknown terrain kind 'tkNoSuchKind'"));
    CHECK_THAT(message(R"({"deposits": [{"resource": "stone", "stage": 1, "tiles": [1], "flags": {}},
                          {"resource": "stone", "stage": 2, "tiles": [1], "flags": {}}]})"),
               ContainsSubstring("tile 1 is already used"));
    // A table with one entry lacks the other stages and resources.
    CHECK_THAT(message(R"({"deposits": [{"resource": "stone", "stage": 1, "tiles": [1], "flags": {}}]})"),
               ContainsSubstring("no default entry for stone stage 2"));
}

TEST_CASE("The deposit file maps tile ids to deposits and back", "[data][deposits]") {
    const TerrainKindTable kinds = realKinds();
    const auto table = realDeposits(kinds);

    CHECK(table.fromTile(150) == Deposit{DepositResource::Iron, 3, false});
    CHECK(table.fromTile(259) == Deposit{DepositResource::Iron, 3, false});
    CHECK(table.fromTile(266) == Deposit{DepositResource::Stone, 1, false});
    CHECK(table.fromTile(157) == Deposit{DepositResource::Gold, 0, true});
    CHECK_FALSE(table.fromTile(35)); // plain dirt, what exhausted coal becomes

    const Deposit stoneLast{DepositResource::Stone, 1, false};
    REQUIRE(table.tiles(stoneLast).size() == 2);
    CHECK(table.tiles(stoneLast)[0] == 128);
    const auto sand = table.tiles(stoneLast, kinds.findByName("tkCoastSand"));
    REQUIRE(sand.size() == 2);
    CHECK(sand[0] == 266);
    CHECK(table.tiles(stoneLast, kinds.findByName("tkWater")).size() == 2); // no entry: the default look
    CHECK(table.flags({DepositResource::Coal, 4, false}).walkable);
    CHECK_FALSE(table.flags({DepositResource::Iron, 4, false}).walkable);
}

TEST_CASE("Deposit tiles have the flags and amounts of KaM Remake's tiles.json", "[data][deposits]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const TerrainKindTable kinds = realKinds();
    const auto table = realDeposits(kinds);
    const auto tiles =
        kr::data::readKamTiles(std::filesystem::path(dir) / "data" / "defines" / "tiles.json", kinds);
    INFO(tiles.error.toString());
    REQUIRE(tiles.ok());

    for (const auto& entry : table.entries) {
        for (const std::uint16_t id : entry.tiles) {
            INFO("tile " << id);
            const auto& tile = tiles.tiles.at(id);
            CHECK(tile.walkable == entry.flags.walkable);
            CHECK(tile.roadable == entry.flags.roadable);
            CHECK(tile.water == entry.flags.water);
            CHECK(tile.sand == entry.flags.sand);
            CHECK(tile.soil == entry.flags.soil);
            const unsigned amount[] = {tile.stone, tile.coal, tile.iron, tile.gold};
            // Stone's ground-specific last pieces are stage 1 though tiles.json says 2.
            const bool lastPiece = entry.ground.has_value();
            CHECK(amount[static_cast<int>(entry.deposit.resource)] ==
                  (lastPiece ? 2u : static_cast<unsigned>(entry.deposit.stage)));
        }
    }
}
