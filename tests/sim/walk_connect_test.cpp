#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/sim/walk_connect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using kr::sim::AreaId;
using kr::sim::Passability;

namespace {

    // Rows of a map: '#' walkable, 'x' walkable with a diagonal-blocking object, '.' impassable.
    struct Grid {
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::vector<kr::sim::PassabilityMask> flags;
        std::vector<std::uint8_t> diagonal;
        std::vector<AreaId> areas;
        AreaId count = 0;

        explicit Grid(const std::vector<std::string>& rows)
            : width(static_cast<std::int32_t>(rows[0].size())),
              height(static_cast<std::int32_t>(rows.size())) {
            for (const std::string& row : rows) {
                for (const char c : row) {
                    flags.push_back(c == '.' ? kr::sim::PassabilityMask{0}
                                             : kr::sim::passabilityBit(Passability::Walk));
                    diagonal.push_back(static_cast<std::uint8_t>(c == 'x' ? 1 : 0));
                }
            }
            areas.resize(flags.size());
            count = kr::sim::labelWalkConnect(width, height, flags, Passability::Walk, diagonal, areas);
        }

        [[nodiscard]] AreaId at(std::int32_t x, std::int32_t y) const {
            return areas[static_cast<std::size_t>(y * width + x)];
        }
    };

}

TEST_CASE("labelWalkConnect numbers islands in row-major order", "[sim][walk-connect]") {
    const Grid grid({"##.##", //
                     "##.##", //
                     "...##"});
    CHECK(grid.count == 2);
    CHECK(grid.at(0, 0) == 1);
    CHECK(grid.at(1, 1) == 1);
    CHECK(grid.at(3, 0) == 2);
    CHECK(grid.at(4, 2) == 2);
    CHECK(grid.at(2, 0) == kr::sim::kNoArea);
    // Another passability sees nothing passable.
    std::vector<AreaId> fish(grid.flags.size(), 7);
    CHECK(kr::sim::labelWalkConnect(grid.width, grid.height, grid.flags, Passability::Fish, grid.diagonal,
                                    fish) == 0);
    CHECK(std::all_of(fish.begin(), fish.end(), [](AreaId id) { return id == kr::sim::kNoArea; }));
}

TEST_CASE("labelWalkConnect leaves single-tile islands at 0", "[sim][walk-connect]") {
    const Grid grid({"#..", //
                     "..#", //
                     "..#"});
    CHECK(grid.count == 1);
    CHECK(grid.at(0, 0) == kr::sim::kNoArea);
    CHECK(grid.at(2, 1) == 1);
    CHECK(grid.at(2, 2) == 1);
}

TEST_CASE("labelWalkConnect steps diagonally unless the shared corner's object blocks it",
          "[sim][walk-connect]") {
    // NW-SE pair: the corner is the top-left vertex of tile (1, 1).
    CHECK(Grid({"#.", ".#"}).count == 1);
    CHECK(Grid({"#.", ".x"}).count == 0);
    CHECK(Grid({"x.", ".#"}).count == 1);
    // NE-SW pair: the same corner, still tile (1, 1), which here is impassable itself.
    const std::vector<std::string> antiDiagonal{".#.", "#..", "..."};
    CHECK(Grid(antiDiagonal).count == 1);
    Grid blocked(antiDiagonal);
    blocked.diagonal[4] = 1; // object on tile (1, 1)
    CHECK(kr::sim::labelWalkConnect(3, 3, blocked.flags, Passability::Walk, blocked.diagonal,
                                    blocked.areas) == 0);
    CHECK(Grid({".x", "#."}).count == 1); // an object on a tile of the pair is not on the shared corner
}

TEST_CASE("PassabilityCache rebuilds and updates areas like a rebuild", "[sim][walk-connect]") {
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
    const kr::sim::PassabilityRules rules(kinds.table, objects);

    // Water vertices x = 3..5: tiles 3..4 are water, tiles 2 and 5 half-wet shore (neither walk nor fish).
    kr::sim::Terrain terrain(8, 4);
    for (std::int32_t y = 0; y <= 4; ++y) {
        for (std::int32_t x = 3; x <= 5; ++x) {
            terrain.setVertexKind(x, y, kr::sim::TerrainKind::Water);
        }
    }
    kr::sim::PassabilityCache cache;
    cache.rebuild(terrain, rules);
    CHECK(cache.areaCount(Passability::Walk) == 2);
    CHECK(cache.areaCount(Passability::Fish) == 1);
    CHECK(cache.walkConnectAt(0, 0, Passability::Walk) == 1);
    CHECK(cache.walkConnectAt(7, 3, Passability::Walk) == 2);
    CHECK(cache.walkConnectAt(3, 0, Passability::Walk) == kr::sim::kNoArea);
    CHECK(cache.passable(3, 2, Passability::Fish));

    // A house row across the left bank splits it in two.
    for (std::int32_t y = 0; y < 4; ++y) {
        terrain.setTileLock(0, y, kr::sim::TileLock::House);
    }
    terrain.setTileLock(1, 1, kr::sim::TileLock::House);
    terrain.setTileLock(1, 2, kr::sim::TileLock::House);
    CHECK(cache.update(terrain, rules, {0, 0, 2, 4}));
    CHECK_FALSE(cache.update(terrain, rules, {-5, -5, 20, 20}));
    kr::sim::PassabilityCache fresh;
    fresh.rebuild(terrain, rules);
    for (std::size_t p = 0; p < kr::sim::kPassabilityCount; ++p) {
        const auto passability = static_cast<Passability>(p);
        CHECK(cache.areaCount(passability) == fresh.areaCount(passability));
        for (std::int32_t y = 0; y < 4; ++y) {
            for (std::int32_t x = 0; x < 8; ++x) {
                CHECK(cache.walkConnectAt(x, y, passability) == fresh.walkConnectAt(x, y, passability));
            }
        }
    }
    // Tiles (1, 0) and (1, 3) are single-tile islands now.
    CHECK(cache.walkConnectAt(1, 0, Passability::Walk) == kr::sim::kNoArea);
    CHECK(cache.areaCount(Passability::Walk) == 1);
}

TEST_CASE("PassabilityCache labels a KaM Remake campaign map deterministically",
          "[sim][walk-connect][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    REQUIRE(kinds.ok());
    const auto objects =
        kr::data::readMapElements(std::filesystem::path(dir) / "data" / "defines" / "mapelem.dat");
    REQUIRE(objects.ok());
    const kr::sim::PassabilityRules rules(kinds.table, objects.elements);

    const auto map = kr::data::readMap(std::filesystem::path(dir) / "Campaigns" / "The Shattered Kingdom" /
                                       "TSK01" / "TSK01.map");
    REQUIRE(map.ok());
    REQUIRE(map.file.vertexKinds.size() == map.file.tiles.size());
    // Raw KaM Remake heights, as the import judges them.
    kr::sim::Terrain terrain(map.file.verticesX - 1, map.file.verticesY - 1);
    for (std::int32_t y = 0; y < map.file.verticesY; ++y) {
        for (std::int32_t x = 0; x < map.file.verticesX; ++x) {
            const std::size_t index = static_cast<std::size_t>(y * map.file.verticesX + x);
            terrain.setVertexHeight(x, y, map.file.tiles[index].height);
            terrain.setVertexKind(x, y, static_cast<kr::sim::TerrainKind>(map.file.vertexKinds[index]));
            if (x < terrain.width() && y < terrain.height() && map.file.tiles[index].object <= 255) {
                terrain.setTileObject(x, y, static_cast<std::uint8_t>(map.file.tiles[index].object));
            }
        }
    }
    kr::sim::PassabilityCache first;
    first.rebuild(terrain, rules, kr::sim::HeightScale::Remake);
    kr::sim::PassabilityCache second;
    second.rebuild(terrain, rules, kr::sim::HeightScale::Remake);
    CHECK(first.areaCount(Passability::Walk) > 0);
    CHECK(first.areaCount(Passability::Fish) > 0);
    for (std::size_t p = 0; p < kr::sim::kPassabilityCount; ++p) {
        const auto passability = static_cast<Passability>(p);
        CHECK(first.areaCount(passability) == second.areaCount(passability));
        bool same = true;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                same =
                    same && first.walkConnectAt(x, y, passability) == second.walkConnectAt(x, y, passability);
            }
        }
        CHECK(same);
    }
}
