#include <kr/data/deposit_table.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/ore_dig.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

// A miner's ore pick and dig (economy-g3-production.md D2, D4; research economy-g3-deposits.md DP:7-49):
// the richest stage wins with the poor stages kept off the rect's rim; one stage per dig, iron and gold end
// exhausted, coal ends as Dirt ground.

using kr::data::Deposit;
using kr::data::DepositResource;
using kr::sim::Terrain;
using kr::sim::TerrainDirty;
using kr::sim::TerrainDirtyMask;
using kr::sim::TerrainKind;
using kr::sim::TilePos;

namespace {

    void setOre(Terrain& terrain, std::int32_t x, std::int32_t y, DepositResource ore, std::uint8_t stage) {
        terrain.setDeposit(x, y, kr::sim::encodeDeposit(Deposit{ore, stage, false}));
    }

}

TEST_CASE("The last coal dig leaves no deposit and Dirt on all four corners", "[sim][ore]") {
    Terrain terrain(8, 8);
    setOre(terrain, 3, 3, DepositResource::Coal, 1);
    terrain.setVertexHeight(3, 3, kr::sim::scaleMapHeight(20));
    const Terrain before = terrain;
    TerrainDirty dirty;
    REQUIRE(kr::sim::digOre(terrain, {3, 3}, DepositResource::Coal, dirty));
    CHECK(terrain.depositAt(3, 3) == kr::sim::kDepositNone);
    for (const auto [x, y] : {TilePos{3, 3}, TilePos{4, 3}, TilePos{3, 4}, TilePos{4, 4}}) {
        CHECK(terrain.kindAt(x, y) == TerrainKind::Dirt);
    }
    CHECK(terrain.kindAt(5, 5) != TerrainKind::Dirt);
    CHECK(std::ranges::equal(terrain.heights(), before.heights()));
    CHECK(dirty.mask == (TerrainDirtyMask::Deposit | TerrainDirtyMask::Kind));
    CHECK(dirty.rect == kr::sim::VertexRect{3, 3, 5, 5});
}

TEST_CASE("The last iron dig leaves the exhausted deposit and the ground as it was", "[sim][ore]") {
    Terrain terrain(8, 8);
    setOre(terrain, 3, 3, DepositResource::Iron, 2);
    const Terrain before = terrain;
    TerrainDirty dirty;
    REQUIRE(kr::sim::digOre(terrain, {3, 3}, DepositResource::Iron, dirty));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Iron, 1, false});
    REQUIRE(kr::sim::digOre(terrain, {3, 3}, DepositResource::Iron, dirty));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Iron, 0, true});
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(dirty.mask == TerrainDirtyMask::Deposit);
    // A spent deposit gives no more ore.
    CHECK_FALSE(kr::sim::digOre(terrain, {3, 3}, DepositResource::Iron, dirty));
}

TEST_CASE("An ore dig on a tile without that ore gives nothing and changes nothing", "[sim][ore]") {
    Terrain terrain(8, 8);
    setOre(terrain, 3, 3, DepositResource::Gold, 4);
    terrain.setDeposit(4, 4, kr::sim::encodeDeposit(Deposit{DepositResource::Gold, 0, true}));
    const Terrain before = terrain;
    TerrainDirty dirty;
    CHECK_FALSE(kr::sim::digOre(terrain, {3, 3}, DepositResource::Coal, dirty));
    CHECK_FALSE(kr::sim::digOre(terrain, {4, 4}, DepositResource::Gold, dirty));
    CHECK_FALSE(kr::sim::digOre(terrain, {5, 5}, DepositResource::Gold, dirty));
    CHECK_FALSE(kr::sim::digOre(terrain, {8, 3}, DepositResource::Gold, dirty));
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(std::ranges::equal(terrain.deposits(), before.deposits()));
    CHECK(dirty.empty());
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
