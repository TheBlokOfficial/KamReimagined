#include <kr/data/deposit_table.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/ore_dig.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/terrain_state.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// A miner's ore pick and dig: the richest stage wins with the poor stages kept off the rect's rim; one
// stage per dig, iron and gold end exhausted, coal uncovers the ground under it.

using kr::data::Deposit;
using kr::data::DepositResource;
using kr::sim::PassabilityRules;
using kr::sim::Terrain;
using kr::sim::TerrainDirtyMask;
using kr::sim::TerrainKind;
using kr::sim::TilePos;

namespace {

    PassabilityRules rules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    void setOre(Terrain& terrain, std::int32_t x, std::int32_t y, DepositResource ore, std::uint8_t stage) {
        terrain.setDeposit(x, y, kr::sim::encodeDeposit(Deposit{ore, stage, false}));
    }

}

TEST_CASE("The last coal dig leaves no deposit, uncovers the ground and keeps mine places beside it",
          "[sim][ore]") {
    Terrain fixture(8, 8);
    for (const auto [x, y] : {TilePos{3, 3}, TilePos{4, 3}, TilePos{3, 4}, TilePos{4, 4}}) {
        fixture.setVertexKind(x, y, TerrainKind::Stone);
        fixture.setVertexGround(x, y, TerrainKind::Dirt);
    }
    fixture.setVertexGround(3, 3, TerrainKind::Snow);
    setOre(fixture, 3, 3, DepositResource::Coal, 1);
    setOre(fixture, 4, 2, DepositResource::Stone, 2); // shares only vertex (4, 3) with the coal
    fixture.setVertexHeight(3, 3, kr::sim::scaleMapHeight(20));
    fixture.setMineSite(2, 3, kr::sim::kMineSiteIron);
    fixture.setMineSite(3, 3, kr::sim::kMineSiteGold);
    const Terrain before = fixture;
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digOre(state, {3, 3}, DepositResource::Coal));
    CHECK(terrain.depositAt(3, 3) == kr::sim::kDepositNone);
    CHECK(terrain.kindAt(3, 3) == TerrainKind::Snow);
    CHECK(terrain.kindAt(4, 3) == TerrainKind::Stone);
    CHECK(terrain.kindAt(3, 4) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(4, 4) == TerrainKind::Dirt);
    CHECK(terrain.mineSiteAt(2, 3) == kr::sim::kMineSiteIron);
    CHECK(terrain.mineSiteAt(3, 3) == 0);
    CHECK(std::ranges::equal(terrain.heights(), before.heights()));
    CHECK(state.pending().mask == (TerrainDirtyMask::Deposit | TerrainDirtyMask::Kind));
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
}

TEST_CASE("The last iron dig leaves the exhausted deposit and the ground as it was", "[sim][ore]") {
    Terrain fixture(8, 8);
    setOre(fixture, 3, 3, DepositResource::Iron, 2);
    const Terrain before = fixture;
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digOre(state, {3, 3}, DepositResource::Iron));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Iron, 1, false});
    REQUIRE(kr::sim::digOre(state, {3, 3}, DepositResource::Iron));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Iron, 0, true});
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(state.pending().mask == TerrainDirtyMask::Deposit);
    // A spent deposit gives no more ore.
    CHECK_FALSE(kr::sim::digOre(state, {3, 3}, DepositResource::Iron));
}

TEST_CASE("An ore dig on a tile without that ore gives nothing and changes nothing", "[sim][ore]") {
    Terrain fixture(8, 8);
    setOre(fixture, 3, 3, DepositResource::Gold, 4);
    fixture.setDeposit(4, 4, kr::sim::encodeDeposit(Deposit{DepositResource::Gold, 0, true}));
    const Terrain before = fixture;
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    CHECK_FALSE(kr::sim::digOre(state, {3, 3}, DepositResource::Coal));
    CHECK_FALSE(kr::sim::digOre(state, {4, 4}, DepositResource::Gold));
    CHECK_FALSE(kr::sim::digOre(state, {5, 5}, DepositResource::Gold));
    CHECK_FALSE(kr::sim::digOre(state, {8, 3}, DepositResource::Gold));
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(std::ranges::equal(terrain.deposits(), before.deposits()));
    CHECK(state.pending().empty());
}

TEST_CASE("The ore pick takes the richest stage and keeps poor stages off the rect's rim", "[sim][ore]") {
    // Rect x and y 1..7 around (4, 4); shrunk by 1 it is 2..6, by 2 it is 3..5.
    Terrain terrain(10, 10);
    const kr::data::OreArea area{.ore = DepositResource::Coal, .left = 3, .top = 3, .right = 3, .bottom = 3};
    setOre(terrain, 1, 4, DepositResource::Coal, 1);
    setOre(terrain, 8, 4, DepositResource::Coal, 5); // outside the rect
    setOre(terrain, 5, 5, DepositResource::Iron, 5); // another ore
    CHECK(kr::sim::oreCandidates(terrain, {4, 4}, area).empty());
    setOre(terrain, 5, 3, DepositResource::Coal, 1);
    setOre(terrain, 3, 4, DepositResource::Coal, 1);
    CHECK(kr::sim::oreCandidates(terrain, {4, 4}, area) == std::vector<TilePos>{{5, 3}, {3, 4}});
    setOre(terrain, 6, 2, DepositResource::Coal, 2);
    setOre(terrain, 7, 7, DepositResource::Coal, 2);
    CHECK(kr::sim::oreCandidates(terrain, {4, 4}, area) == std::vector<TilePos>{{6, 2}});
    setOre(terrain, 7, 7, DepositResource::Coal, 3);
    CHECK(kr::sim::oreCandidates(terrain, {4, 4}, area) == std::vector<TilePos>{{7, 7}});
}
