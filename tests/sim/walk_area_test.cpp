// The search area of ADR-0019 point 7 (docs/design/economy-g3-production.md §4 W1): Dijkstra over Walk
// tiles, 5 per straight step and 7 per diagonal, bounded by range * 5.

#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_area.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

using kr::sim::TilePos;

namespace {

    constexpr std::uint8_t kDiagonalBlocker = 7; // walkable, blocks diagonal steps across its corner
    constexpr std::uint8_t kWall = 8;            // blocks the tile

    // An open grass map with the given tiles walled or diagonal-blocked.
    kr::sim::PassabilityCache openMap(const std::vector<TilePos>& walls,
                                      const std::vector<TilePos>& blockers = {}) {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            objects[kDiagonalBlocker].diagonalBlocked = true;
            objects[kWall].allBlocked = true;
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        kr::sim::Terrain terrain(16, 16);
        for (const TilePos tile : walls) {
            terrain.setTileObject(tile.x, tile.y, kWall);
        }
        for (const TilePos tile : blockers) {
            terrain.setTileObject(tile.x, tile.y, kDiagonalBlocker);
        }
        kr::sim::PassabilityCache passability;
        passability.rebuild(terrain, rules);
        return passability;
    }

    bool contains(const std::vector<TilePos>& area, TilePos tile) {
        return std::find(area.begin(), area.end(), tile) != area.end();
    }

}

TEST_CASE("walkAreaWithin bounds straight and diagonal paths by the cost", "[sim][walk-area]") {
    const kr::sim::PassabilityCache map = openMap({});
    const auto area = kr::sim::walkAreaWithin(map, {8, 8}, 3 * 5);
    CHECK(contains(area, {11, 8}));  // three straight steps: 15
    CHECK(!contains(area, {12, 8})); // four: 20
    CHECK(contains(area, {10, 10})); // two diagonals: 14
    CHECK(!contains(area, {11, 11}));
    CHECK(!contains(area, {11, 9})); // 7 + 5 + 5 = 17
    CHECK(contains(kr::sim::walkAreaWithin(map, {8, 8}, 14), {10, 10}));
    CHECK(!contains(kr::sim::walkAreaWithin(map, {8, 8}, 13), {10, 10}));
}

TEST_CASE("walkAreaWithin follows the detour around a wall", "[sim][walk-area]") {
    // Wall at x = 9 from y = 0 to 11: (10, 8) is two straight steps away but the path round is long.
    std::vector<TilePos> walls;
    for (std::int32_t y = 0; y < 12; ++y) {
        walls.push_back({9, y});
    }
    const auto area = kr::sim::walkAreaWithin(openMap(walls), {8, 8}, 15);
    CHECK(!contains(area, {10, 8}));
    CHECK(!contains(area, {9, 8}));
    CHECK(contains(area, {8, 11}));
    CHECK(contains(kr::sim::walkAreaWithin(openMap({}), {8, 8}, 15), {10, 8}));
}

TEST_CASE("walkAreaWithin takes no diagonal the corner object blocks", "[sim][walk-area]") {
    // The step (8, 8) -> (9, 9) crosses the top-left vertex of tile (9, 9).
    const kr::sim::PassabilityCache map = openMap({}, {{9, 9}});
    CHECK(kr::sim::walkAreaWithin(map, {8, 8}, 7).size() == 8);
    CHECK(!contains(kr::sim::walkAreaWithin(map, {8, 8}, 7), {9, 9}));
    CHECK(contains(kr::sim::walkAreaWithin(map, {8, 8}, 10), {9, 9})); // two straight steps
}

TEST_CASE("walkAreaWithin lists tiles row-major and nothing from a blocked start", "[sim][walk-area]") {
    const kr::sim::PassabilityCache map = openMap({{3, 3}});
    CHECK(kr::sim::walkAreaWithin(map, {8, 8}, 5) ==
          std::vector<TilePos>{{8, 7}, {7, 8}, {8, 8}, {9, 8}, {8, 9}});
    CHECK(kr::sim::walkAreaWithin(map, {0, 0}, 7) == std::vector<TilePos>{{0, 0}, {1, 0}, {0, 1}, {1, 1}});
    CHECK(kr::sim::walkAreaWithin(map, {3, 3}, 50).empty());
    CHECK(kr::sim::walkAreaWithin(map, {-1, 4}, 50).empty());
    CHECK(kr::sim::walkAreaWithin(map, {16, 4}, 50).empty());
}
