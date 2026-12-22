#include <kr/map_stats/measure.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>

namespace {

    constexpr auto kGrass = static_cast<std::size_t>(kr::sim::TerrainKind::Grass);
    constexpr auto kWater = static_cast<std::size_t>(kr::sim::TerrainKind::Water);

    kr::data::TerrainKindTable kinds() {
        kr::data::TerrainKindTable table;
        table.kinds.resize(kr::sim::kTerrainKindCount);
        table.kinds[kGrass].walkable = true;
        table.kinds[kWater].water = true;
        return table;
    }

}

TEST_CASE("Kind adjacency counts every neighbour vertex pair once, symmetrically", "[map_stats]") {
    // 2 x 1 tiles, 3 x 2 vertices: the middle column is water.
    kr::sim::Terrain terrain(2, 1);
    terrain.setVertexKind(1, 0, kr::sim::TerrainKind::Water);
    terrain.setVertexKind(1, 1, kr::sim::TerrainKind::Water);

    const kr::map_stats::Adjacency counts = kr::map_stats::kindAdjacency(terrain);

    CHECK(counts[kGrass][kWater] == 4);
    CHECK(counts[kWater][kGrass] == 4);
    CHECK(counts[kWater][kWater] == 1);
    CHECK(counts[kGrass][kGrass] == 2);
}

TEST_CASE("Walking distance goes around water", "[map_stats]") {
    // 5 x 4 tiles; the water vertex columns 2 and 3 above row 3 leave only the bottom tile row to cross by.
    kr::sim::Terrain terrain(5, 4);
    for (std::int32_t y = 0; y <= 2; ++y) {
        terrain.setVertexKind(2, y, kr::sim::TerrainKind::Water);
        terrain.setVertexKind(3, y, kr::sim::TerrainKind::Water);
    }
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> elements{};
    const kr::sim::PassabilityRules rules(kinds(), elements);
    kr::sim::PassabilityCache cache;
    cache.rebuild(terrain, rules);

    const auto distances = kr::map_stats::walkDistances(cache, {0, 0});
    const auto at = [&](std::int32_t x, std::int32_t y) {
        return distances[static_cast<std::size_t>(y * 5 + x)];
    };

    CHECK(at(2, 0) == kr::map_stats::kUnreachable);
    // Down the left side, through the bottom row and back up: four diagonal and two straight steps.
    CHECK(at(4, 0) == 76);
}
