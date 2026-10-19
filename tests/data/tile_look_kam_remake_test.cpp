// Converts every campaign map of a real KaM Remake installation into TileLook with our
// terrain_transitions.json. Runs only when KR_KAM_REMAKE_DIR points at one; otherwise the test is skipped.

#include <kr/data/map_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

TEST_CASE("Every KaM Remake campaign map converts to TileLook", "[data][terrain][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }

    const auto kinds = kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
    INFO(kinds.error.toString());
    REQUIRE(kinds.ok());
    const auto transitions = kr::data::readTerrainTransitions(
        std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_transitions.json", kinds.table);
    INFO(transitions.error.toString());
    REQUIRE(transitions.ok());
    const auto images = kr::data::maskImageTiles(transitions.transitions);
    INFO(images.message);
    REQUIRE(images.ok());

    std::vector<fs::path> maps;
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(dir) / "Campaigns")) {
        if (entry.is_regular_file() && entry.path().extension() == ".map") {
            maps.push_back(entry.path());
        }
    }
    std::sort(maps.begin(), maps.end());
    REQUIRE_FALSE(maps.empty());

    std::size_t tiles = 0;
    std::array<std::size_t, kr::data::kTileLookMaxLayers + 1> byLayerCount{};
    int mapsWithLayers = 0;
    for (const auto& path : maps) {
        INFO(path.string());
        const auto map = kr::data::readMap(path);
        INFO(map.message);
        REQUIRE(map.ok());
        const auto result = kr::data::tileLooksFromMap(map.file, transitions.transitions);
        INFO(result.message);
        REQUIRE(result.ok());
        REQUIRE(result.looks.size() == static_cast<std::size_t>(map.file.verticesX - 1) *
                                           static_cast<std::size_t>(map.file.verticesY - 1));

        bool layered = false;
        for (const auto& look : result.looks) {
            const auto count = static_cast<std::size_t>(std::count_if(
                look.layers.begin(), look.layers.end(), [](const auto& l) { return l.kind != 0; }));
            ++byLayerCount[count];
            layered = layered || count > 0;
        }
        tiles += result.looks.size();
        mapsWithLayers += layered ? 1 : 0;
    }

    std::cout << "campaign maps converted: " << maps.size() << " (" << mapsWithLayers
              << " with layers), tiles " << tiles << ", layered tiles: 1 layer " << byLayerCount[1]
              << ", 2 layers " << byLayerCount[2] << ", 3 layers " << byLayerCount[3] << "\n";
}
