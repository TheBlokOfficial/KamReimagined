#include "mapdoc_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/map_file.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    constexpr std::int32_t kHouses = 200;
    constexpr std::int32_t kUnits = 500;
    constexpr std::int32_t kFields = 1000;

    template <class Function> double medianMs(Function&& function) {
        std::array<double, 5> times{};
        for (double& time : times) {
            const auto start = std::chrono::steady_clock::now();
            function();
            time =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        std::ranges::sort(times);
        return times[times.size() / 2];
    }

    void report(const std::string& name, const content::MapDocument& document, DisplayWorld& display) {
        content::OriginalMap source = document.map;
        source.look = {}; // a rebuild leaves the look out of its copy
        std::size_t copiedTiles = 0;
        const double copy = medianMs([&] {
            const content::OriginalMap copied = source;
            copiedTiles = copied.terrain.objects().size();
        });
        const double rebuild =
            medianMs([&] { display.mirror(document, Change{.terrain = {}, .removedEntities = true}); });
        std::cout << "rebuild " << name << " " << source.terrain.width() << "x" << source.terrain.height()
                  << ": " << rebuild << " ms, of which the map copy " << copy << " ms; "
                  << display.world().houses().size() << " houses, " << display.world().units().size()
                  << " units, " << display.world().fields().size() << " fields" << std::endl;
        CHECK(copiedTiles > 0);
    }

    // Flat grass with storehouses, serfs and young corn fields, none overlapping.
    content::MapDocument crowdedMap(std::int32_t edge) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        const auto store = std::ranges::find(types, "store", &data::HouseTypeDefinition::key);
        REQUIRE(store != types.end());
        content::OriginalMap map{.terrain = sim::Terrain(edge, edge),
                                 .look = {},
                                 .houses = {},
                                 .playerColors = content::defaultPlayerColors(testing::gameData().import),
                                 .units = {},
                                 .groups = {},
                                 .groupOrders = {},
                                 .alliances = {},
                                 .houseLocks = {},
                                 .fields = {}};
        for (std::int32_t i = 0; i < kHouses; ++i) {
            map.houses.push_back({.type = store->id, .owner = 0, .x = 8 + i % 20 * 8, .y = 8 + i / 20 * 8});
        }
        for (std::int32_t i = 0; i < kUnits; ++i) {
            map.units.push_back({.type = {}, .owner = 0, .tile = {8 + i % 100 * 2, 100 + i / 100 * 2}});
        }
        for (std::int32_t i = 0; i < kFields; ++i) {
            map.fields.push_back(
                {.tile = {8 + i % 100, 140 + i / 100}, .kind = sim::FieldKind::Corn, .stage = 0});
        }
        return content::MapDocument{.map = std::move(map)};
    }

}

TEST_CASE("Display world rebuild time with many entities", "[mapdoc][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    for (const std::int32_t edge : {256, 1024}) {
        const content::MapDocument document = crowdedMap(edge);
        DisplayWorld display(document, testing::gameData().sim, content::testing::testLogger());
        REQUIRE(display.world().houses().size() == kHouses);
        REQUIRE(display.world().units().size() == kUnits);
        REQUIRE(display.world().fields().size() == kFields);
        report("synthetic", document, display);
    }
}

TEST_CASE("Display world rebuild time on the largest installed map", "[mapdoc][slow]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("needs the game data packs and KR_KAM_REMAKE_DIR");
    }
    std::filesystem::path largest;
    std::int64_t tiles = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".map") {
            continue;
        }
        const data::MapReadResult size = data::readMapSize(entry.path());
        if (!size.ok()) {
            continue;
        }
        const std::int64_t count = std::int64_t{size.file.verticesX} * size.file.verticesY;
        // The name breaks ties, so the choice does not depend on the order of the directory.
        if (count > tiles || (count == tiles && entry.path() < largest)) {
            largest = entry.path();
            tiles = count;
        }
    }
    REQUIRE(tiles > 0);

    const auto& game = testing::gameData();
    const content::MissionTerrainRules rules = content::makeMissionRules(game.sim, game.import);
    std::string note;
    content::OriginalMapResult loaded = content::loadMapFile(largest, game.import.transitions, &rules, note);
    INFO(loaded.error);
    REQUIRE(loaded.ok());
    const content::MapDocument document{.map = std::move(*loaded.map)};
    DisplayWorld display(document, game.sim, content::testing::testLogger());
    std::cout << "largest installed map: " << largest.string() << std::endl;
    report(largest.stem().string(), document, display);
}
