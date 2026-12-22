#include <kr/core/random.hpp>
#include <kr/data/deposit_table.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/terrain_state.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The stone dig's effect on terrain: one stage per dig, the corners sink towards their target, and a spent
// tile shows the ground under it.

using kr::data::Deposit;
using kr::data::DepositResource;
using kr::sim::PassabilityRules;
using kr::sim::Terrain;
using kr::sim::TerrainDirtyMask;
using kr::sim::TerrainKind;

namespace {

    PassabilityRules rules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    void setStone(Terrain& terrain, std::int32_t x, std::int32_t y, std::uint8_t stage) {
        terrain.setDeposit(x, y, kr::sim::encodeDeposit(Deposit{DepositResource::Stone, stage, false}));
    }

    // Tile (3, 3) with corners 20, 10 / 10, 0 on flat ground: avg = round(40 / 12) = 3 (as in
    // terrain_flatten_test.cpp).
    Terrain slopedTile() {
        Terrain terrain(8, 8);
        terrain.setVertexHeight(3, 3, kr::sim::scaleMapHeight(20));
        terrain.setVertexHeight(4, 3, kr::sim::scaleMapHeight(10));
        terrain.setVertexHeight(3, 4, kr::sim::scaleMapHeight(10));
        return terrain;
    }

}

TEST_CASE("A stone dig above stage 1 lowers the stage and sinks the corners by their share", "[sim][stone]") {
    Terrain fixture = slopedTile();
    setStone(fixture, 3, 3, 5); // the target is height 0 everywhere
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Stone, 4, false});
    // A fifth of the way from 34, 17, 17 and 0, rounded half away from zero.
    CHECK(terrain.heightAt(3, 3) == 27);
    CHECK(terrain.heightAt(4, 3) == 14);
    CHECK(terrain.heightAt(3, 4) == 14);
    CHECK(terrain.heightAt(4, 4) == 0);
    CHECK(state.pending().mask == (TerrainDirtyMask::Deposit | TerrainDirtyMask::Height));
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
}

TEST_CASE("The last stone dig leaves no deposit and the ground under each corner", "[sim][stone]") {
    Terrain fixture(8, 8);
    for (const auto [x, y] : std::array<std::array<std::int32_t, 2>, 4>{{{3, 3}, {4, 3}, {3, 4}, {4, 4}}}) {
        fixture.setVertexKind(x, y, TerrainKind::Stone);
    }
    fixture.resetGround();
    for (const auto [x, y] : std::array<std::array<std::int32_t, 2>, 4>{{{3, 3}, {4, 3}, {3, 4}, {4, 4}}}) {
        fixture.setVertexGround(x, y, TerrainKind::Dirt);
    }
    setStone(fixture, 3, 3, 1);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.depositAt(3, 3) == kr::sim::kDepositNone);
    CHECK(terrain.kindAt(3, 3) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(4, 3) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(3, 4) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(4, 4) == TerrainKind::Dirt);
    CHECK(state.pending().mask == (TerrainDirtyMask::Deposit | TerrainDirtyMask::Kind));
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
}

// Scenario terrain cannot give a vertex a kind other than its tile's, as drifted map-editor kinds do.
TEST_CASE("The last stone dig turns a corner shared with remaining stone into Stone whatever its kind",
          "[sim][stone]") {
    Terrain fixture(8, 8);
    setStone(fixture, 3, 3, 1);
    setStone(fixture, 4, 2, 5); // shares only vertex (4, 3) with (3, 3)
    fixture.setVertexKind(4, 3, TerrainKind::DeepSnow);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.kindAt(4, 3) == TerrainKind::Stone);
    CHECK(terrain.kindAt(3, 3) == TerrainKind::Grass);
    CHECK(terrain.kindAt(3, 4) == TerrainKind::Grass);
    CHECK(terrain.kindAt(4, 4) == TerrainKind::Grass);
}

TEST_CASE("A stone dig on a tile without stone gives nothing and changes nothing", "[sim][stone]") {
    Terrain fixture = slopedTile();
    fixture.setDeposit(3, 3, kr::sim::encodeDeposit(Deposit{DepositResource::Coal, 3, false}));
    const Terrain before = fixture;
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    CHECK_FALSE(kr::sim::digStone(state, {3, 3}));
    CHECK_FALSE(kr::sim::digStone(state, {5, 5}));
    CHECK(std::ranges::equal(terrain.heights(), before.heights()));
    CHECK(std::ranges::equal(terrain.kinds(), before.kinds()));
    CHECK(std::ranges::equal(terrain.deposits(), before.deposits()));
    CHECK(state.pending().empty());
}

TEST_CASE("A House lock does not hold a corner of a stone dig back", "[sim][stone]") {
    Terrain fixture = slopedTile();
    fixture.setTileLock(2, 2, kr::sim::TileLock::House);
    setStone(fixture, 3, 3, 2);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.heightAt(3, 3) == 17); // half of the way from 34
}

TEST_CASE("Stone dug in any order ends on the target heights and the ground", "[sim][stone]") {
    // A 2 x 2 block with one more tile touching it at a corner.
    constexpr std::array<kr::sim::TilePos, 5> kTiles{{{3, 3}, {4, 3}, {3, 4}, {4, 4}, {5, 5}}};
    constexpr std::array<std::uint8_t, 5> kStages{5, 3, 1, 2, 4};
    Terrain fixture(8, 8);
    for (std::int32_t y = 0; y <= 8; ++y) {
        for (std::int32_t x = 0; x <= 8; ++x) {
            fixture.setVertexKind(x, y, TerrainKind::Stone);
            fixture.setVertexHeight(x, y, static_cast<std::uint8_t>(150 + x * 7 + y * 3));
        }
    }
    fixture.resetGround();
    for (std::int32_t y = 0; y <= 8; ++y) {
        for (std::int32_t x = 0; x <= 8; ++x) {
            fixture.setVertexGround(x, y, x <= 4 ? TerrainKind::Dirt : TerrainKind::Snow);
            fixture.setVertexTarget(x, y, static_cast<std::uint8_t>(40 + x * 5 + y));
        }
    }
    for (std::size_t i = 0; i < kTiles.size(); ++i) {
        setStone(fixture, kTiles[i].x, kTiles[i].y, kStages[i]);
    }

    // Digs one unit per pick until every tile is spent; `pick` chooses among the tiles that still hold stone.
    const auto mine = [&](auto&& pick) {
        kr::sim::TerrainState state(fixture, rules());
        for (;;) {
            std::vector<kr::sim::TilePos> left;
            for (const kr::sim::TilePos tile : kTiles) {
                if (state.terrain().depositAt(tile.x, tile.y) != kr::sim::kDepositNone) {
                    left.push_back(tile);
                }
            }
            if (left.empty()) {
                return state.terrain();
            }
            REQUIRE(kr::sim::digStone(state, left[pick(left.size())]));
        }
    };

    std::size_t turn = 0;
    const Terrain first = mine([&](std::size_t n) { return turn++ % n; });
    for (const kr::sim::TilePos tile : kTiles) {
        for (std::int32_t y = tile.y; y <= tile.y + 1; ++y) {
            for (std::int32_t x = tile.x; x <= tile.x + 1; ++x) {
                CHECK(first.heightAt(x, y) == first.targetAt(x, y));
                CHECK(first.kindAt(x, y) == first.groundAt(x, y));
            }
        }
    }

    kr::core::RandomStream stream({.seed = 59});
    const std::array<Terrain, 4> others{
        mine([](std::size_t) { return std::size_t{0}; }), mine([](std::size_t n) { return n - 1; }),
        mine([&](std::size_t n) {
            return static_cast<std::size_t>(stream.below(static_cast<std::int32_t>(n)));
        }),
        mine([&](std::size_t n) {
            return static_cast<std::size_t>(stream.below(static_cast<std::int32_t>(n)));
        })};
    for (const Terrain& other : others) {
        CHECK(std::ranges::equal(other.heights(), first.heights()));
        CHECK(std::ranges::equal(other.kinds(), first.kinds()));
    }
}

TEST_CASE("A stone dig does not make the ground around too steep before the last stone goes",
          "[sim][stone]") {
    // A high flat map over a target of 0: any corner that moved half way would be a cliff.
    Terrain fixture(8, 8);
    for (std::int32_t y = 0; y <= 8; ++y) {
        for (std::int32_t x = 0; x <= 8; ++x) {
            fixture.setVertexHeight(x, y, 200);
        }
    }
    setStone(fixture, 3, 3, 2);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.heightAt(3, 3) == 200);
    CHECK(terrain.heightAt(4, 4) == 200);
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.heightAt(3, 3) == 0);
    CHECK(terrain.heightAt(4, 4) == 0);
}
