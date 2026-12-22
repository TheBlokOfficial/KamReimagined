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

// The stone dig's effect on terrain (economy-g3-production.md D3, D6; research terrain-resources.md Q1:
// one stage per dig, clean ground of the tile below after stage 1, the flatten after every dig with the
// House rule ignored).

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

    std::int32_t remakeAt(const Terrain& terrain, std::int32_t x, std::int32_t y) {
        return kr::sim::remakeHeightOf(terrain.heightAt(x, y));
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

TEST_CASE("A stone dig above stage 1 lowers the stage and flattens the tile", "[sim][stone]") {
    Terrain fixture = slopedTile();
    setStone(fixture, 3, 3, 5);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(kr::sim::decodeDeposit(terrain.depositAt(3, 3)) == Deposit{DepositResource::Stone, 4, false});
    CHECK(remakeAt(terrain, 3, 3) == 12);
    CHECK(remakeAt(terrain, 4, 3) == 6);
    CHECK(remakeAt(terrain, 3, 4) == 6);
    CHECK(remakeAt(terrain, 4, 4) == 2);
    CHECK(state.pending().mask == (TerrainDirtyMask::Deposit | TerrainDirtyMask::Height));
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
}

TEST_CASE("The last stone dig leaves no deposit and the stand tile's ground on all four corners",
          "[sim][stone]") {
    Terrain fixture(8, 8);
    for (const auto [x, y] : std::array<std::array<std::int32_t, 2>, 4>{{{3, 3}, {4, 3}, {3, 4}, {4, 4}}}) {
        fixture.setVertexKind(x, y, TerrainKind::Stone);
    }
    // Stand tile (3, 4): only Stone and Dirt corners, so Dirt is its ground.
    fixture.setVertexKind(3, 5, TerrainKind::Stone);
    fixture.setVertexKind(4, 5, TerrainKind::Dirt);
    setStone(fixture, 3, 3, 1);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(terrain.depositAt(3, 3) == kr::sim::kDepositNone);
    CHECK(terrain.kindAt(3, 3) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(4, 3) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(3, 4) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(4, 4) == TerrainKind::Dirt);
    CHECK(terrain.kindAt(3, 5) == TerrainKind::Stone);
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

TEST_CASE("A stone dig flattens a corner touching a House-locked tile", "[sim][stone]") {
    Terrain fixture = slopedTile();
    fixture.setTileLock(2, 2, kr::sim::TileLock::House);
    setStone(fixture, 3, 3, 2);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    REQUIRE(kr::sim::digStone(state, {3, 3}));
    CHECK(remakeAt(terrain, 3, 3) == 12); // the plain flatten keeps 20 here
}
