#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/terrain_flatten.hpp>
#include <kr/sim/terrain_state.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <utility>

// The flatten of a dug tile (economy-g2-construction.md S8; research house-placement.md §3, §6.3). Heights
// are written and read in KaM Remake units, so the expectations are the spec's arithmetic on whole numbers.

using kr::sim::PassabilityRules;
using kr::sim::Terrain;
using kr::sim::TileLock;

namespace {

    PassabilityRules rules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    void setRemake(Terrain& terrain, std::int32_t x, std::int32_t y, std::uint8_t height) {
        terrain.setVertexHeight(x, y, kr::sim::scaleMapHeight(height));
    }

    std::int32_t remakeAt(const Terrain& terrain, std::int32_t x, std::int32_t y) {
        return kr::sim::remakeHeightOf(terrain.heightAt(x, y));
    }

    // Tile (3, 3) with corners 20, 10 / 10, 0 on flat ground: avg = round(40 / 12) = 3.
    Terrain slopedTile() {
        Terrain terrain(8, 8);
        setRemake(terrain, 3, 3, 20);
        setRemake(terrain, 4, 3, 10);
        setRemake(terrain, 3, 4, 10);
        return terrain;
    }

}

TEST_CASE("A flatten averages the tile's 4 corners with its 8 outer vertices and moves each corner halfway",
          "[sim][flatten]") {
    Terrain fixture = slopedTile();
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    kr::sim::flattenTile(state, {3, 3});
    CHECK(remakeAt(terrain, 3, 3) == 12); // (3 + 20) / 2 = 11.5, to even
    CHECK(remakeAt(terrain, 4, 3) == 6);  // 6.5, to even
    CHECK(remakeAt(terrain, 3, 4) == 6);
    CHECK(remakeAt(terrain, 4, 4) == 2); // 1.5, to even
    CHECK(remakeAt(terrain, 5, 3) == 0); // outer vertices only count
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
}

TEST_CASE("A flatten leaves out outer vertices of iron and gold kinds and rounds a half average to even",
          "[sim][flatten]") {
    Terrain fixture(8, 8);
    setRemake(fixture, 3, 4, 4);
    setRemake(fixture, 4, 4, 6);
    constexpr std::array<std::array<std::int32_t, 2>, 8> kOuter{
        {{3, 2}, {4, 2}, {2, 3}, {5, 3}, {2, 4}, {5, 4}, {3, 5}, {4, 5}}};
    for (const auto [x, y] : kOuter) {
        setRemake(fixture, x, y, 20);
        fixture.setVertexKind(x, y, x % 2 == 0 ? kr::sim::TerrainKind::Iron : kr::sim::TerrainKind::Gold);
    }
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    kr::sim::flattenTile(state, {3, 3});
    // 4 corners only: avg = round(10 / 4) = round(2.5) = 2 (half up would give 3: 2, 2, 4, 4).
    CHECK(remakeAt(terrain, 3, 3) == 1);
    CHECK(remakeAt(terrain, 4, 3) == 1);
    CHECK(remakeAt(terrain, 3, 4) == 3);
    CHECK(remakeAt(terrain, 4, 4) == 4);
}

TEST_CASE("A corner touching a House-locked tile keeps its height; Fenced and Digged tiles do not hold one",
          "[sim][flatten]") {
    Terrain fixture = slopedTile();
    fixture.setTileLock(2, 2, TileLock::House);
    fixture.setTileLock(3, 3, TileLock::Fenced);
    fixture.setTileLock(4, 4, TileLock::Digged);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    kr::sim::flattenTile(state, {3, 3});
    CHECK(remakeAt(terrain, 3, 3) == 20);
    CHECK(remakeAt(terrain, 4, 3) == 6);
    CHECK(remakeAt(terrain, 3, 4) == 6);
    CHECK(remakeAt(terrain, 4, 4) == 2);
}

TEST_CASE("A walkable neighbour the flatten makes too steep is flattened in turn", "[sim][flatten]") {
    // Tile (4, 2) has corners 48, 48 / 30, 48: walkable. Flattening (3, 3): avg = round(126 / 12) = 10,
    // corner (4, 3) -> 20 and (4, 2)'s left side 48 - 20 = 28 fails the limit of 25.
    Terrain fixture(8, 8);
    setRemake(fixture, 4, 2, 48);
    setRemake(fixture, 5, 2, 48);
    setRemake(fixture, 5, 3, 48);
    setRemake(fixture, 4, 3, 30);
    kr::sim::TerrainState state(std::move(fixture), rules());
    const Terrain& terrain = state.terrain();
    kr::sim::flattenTile(state, {3, 3});
    CHECK(remakeAt(terrain, 3, 3) == 5);
    CHECK(remakeAt(terrain, 3, 4) == 5);
    CHECK(remakeAt(terrain, 4, 4) == 5);
    // (4, 2) flattened: corners 48, 48, 20, 48, outer 0, 0, 0, 0, 5, 0, 5, 0: avg = round(174 / 12) = 14.
    CHECK(remakeAt(terrain, 4, 2) == 31);
    CHECK(remakeAt(terrain, 5, 2) == 31);
    CHECK(remakeAt(terrain, 4, 3) == 17);
    CHECK(remakeAt(terrain, 5, 3) == 31);
    CHECK(remakeAt(terrain, 6, 2) == 0);
    CHECK(state.pending().rect == kr::sim::VertexRect{3, 2, 6, 5});
}
