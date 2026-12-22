#include "mapdoc_support.hpp"

#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    // Every tile without a tree is walkable and flat enough for a house, all of them are one area, and trees
    // leave most of the ground free.
    void checkGround(const EditorDocument& document) {
        const sim::Terrain& terrain = document.data().map.terrain;
        const sim::PassabilityRules rules(testing::gameData().sim.terrainKinds,
                                          testing::gameData().sim.mapElements);
        const std::int32_t width = terrain.width();
        const std::int32_t height = terrain.height();
        std::vector<bool> open(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
        std::size_t trees = 0;
        std::size_t blocked = 0;
        std::size_t steep = 0;
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const sim::TileSurroundings tile =
                    sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
                steep += sim::slopeBelow(tile.cornerHeights, tile.heightScale, 18) ? 0U : 1U;
                if (terrain.objectAt(x, y) != sim::Terrain::kNoObject) {
                    ++trees;
                    continue;
                }
                const bool walkable =
                    (sim::computePassability(tile, rules) & sim::passabilityBit(sim::Passability::Walk)) != 0;
                blocked += walkable ? 0U : 1U;
                open[terrain.tileIndex(x, y)] = walkable;
            }
        }
        CHECK(blocked == 0);
        CHECK(steep == 0);
        CHECK(trees * 8 <= open.size());

        // Straight steps only, which no object can block.
        const auto openTiles = static_cast<std::size_t>(std::ranges::count(open, true));
        std::vector<sim::TilePos> pending;
        std::size_t reached = 0;
        const auto visit = [&](std::int32_t x, std::int32_t y) {
            if (terrain.containsTile(x, y) && open[terrain.tileIndex(x, y)]) {
                open[terrain.tileIndex(x, y)] = false;
                pending.push_back({x, y});
                ++reached;
            }
        };
        const auto first = std::ranges::find(open, true);
        REQUIRE(first != open.end());
        const auto index = static_cast<std::int32_t>(first - open.begin());
        visit(index % width, index / width);
        while (!pending.empty()) {
            const sim::TilePos at = pending.back();
            pending.pop_back();
            visit(at.x - 1, at.y);
            visit(at.x + 1, at.y);
            visit(at.x, at.y - 1);
            visit(at.x, at.y + 1);
        }
        CHECK(reached == openTiles);
    }

    bool hasTrees(const EditorDocument& document) {
        return std::ranges::any_of(document.data().map.terrain.objects(),
                                   [](std::uint8_t object) { return object != sim::Terrain::kNoObject; });
    }

}

TEST_CASE("A new map with variety depends only on its size and seed", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const EditRules rules = testing::rules();
    const NewMap spec{.width = 64, .height = 48, .varietySeed = 7};
    const EditorDocument document = newMap(spec, rules);
    CHECK_FALSE(document.canUndo());
    CHECK_FALSE(document.unsaved());
    CHECK(document.playerCount() == 0);
    CHECK(hasTrees(document));

    const std::string bytes = testing::fileBytes(document);
    CHECK(testing::fileBytes(newMap(spec, rules)) == bytes);
    CHECK(testing::fileBytes(newMap({.width = 64, .height = 48, .varietySeed = 8}, rules)) != bytes);
}

TEST_CASE("Variety leaves the ground of a new map walkable", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const EditRules rules = testing::rules();
    for (const std::uint64_t seed : {1U, 2U, 3U, 4U}) {
        INFO("seed " << seed);
        checkGround(newMap({.width = 96, .height = 96, .varietySeed = seed}, rules));
        checkGround(newMap({.width = 1, .height = 1, .varietySeed = seed}, rules));
        checkGround(newMap({.width = 1, .height = 64, .varietySeed = seed}, rules));
        checkGround(newMap({.width = 2, .height = 64, .varietySeed = seed}, rules));
    }
}

TEST_CASE("Variety leaves the ground of the largest new map walkable", "[mapdoc][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const EditRules rules = testing::rules();
    constexpr std::int32_t kEdge = sim::Terrain::kMaxEdge;
    const auto start = std::chrono::steady_clock::now();
    const EditorDocument document = newMap({.width = kEdge, .height = kEdge, .varietySeed = 1}, rules);
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    std::cout << "largest new map with variety: " << elapsed.count() << " ms\n";
    checkGround(document);
}

TEST_CASE("A new map with variety survives saving and loading", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const EditRules rules = testing::rules();
    const EditorDocument document = newMap({.width = 64, .height = 64, .varietySeed = 5}, rules);

    const std::filesystem::path maps = std::filesystem::temp_directory_path() / "kr_mapdoc_new_map_test";
    std::filesystem::remove_all(maps);
    REQUIRE(saveNewMap(document.data(), maps, "Varied", rules).empty());
    content::KrMapReadResult read =
        content::readKrMap(maps / "Varied" / "Varied.krmap", {.tiles = data.import.tileDefinitions,
                                                              .houses = data.sim.houseTypes,
                                                              .units = data.sim.unitDefinitions.types,
                                                              .wares = data.sim.wares,
                                                              .fieldStages = data.sim.fieldStages,
                                                              .playerColors = data.import.playerColors});
    REQUIRE(read.ok());
    const EditorDocument loaded(std::move(*read.document), rules);
    CHECK(testing::fileBytes(loaded) == testing::fileBytes(document));
    std::filesystem::remove_all(maps);
}
