#pragma once

#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/interfaces/catch_interfaces_capture.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::mapdoc::testing {

    struct GameData {
        content::SimData sim;
        content::ImportData import;
    };

    // The data the game loads, from the game's data dir; read once per process. Callers skip without packs.
    inline const GameData& gameData() {
        static const GameData loaded = [] {
            const std::filesystem::path packDir = content::testing::gamePackDir();
            auto sim = content::loadSimData(KR_GAME_DATA_DIR, packDir);
            INFO(sim.error);
            REQUIRE(sim.ok());
            auto imported = content::loadImportData(KR_GAME_DATA_DIR, packDir, *sim.data);
            INFO(imported.error);
            REQUIRE(imported.ok());
            return GameData{std::move(*sim.data), std::move(*imported.data)};
        }();
        return loaded;
    }

    inline EditRules rules() {
        return {.sim = gameData().sim, .import = gameData().import};
    }

    // Every map with a mission script under the Remake installation at `kamDir`. With KR_MAPS_PART="i/n"
    // only the i-th of n parts, i from 0, so that n processes can share the maps.
    inline std::vector<std::filesystem::path> allRemakeMaps(const std::filesystem::path& kamDir) {
        std::vector<std::filesystem::path> maps;
        for (const char* root : {"Campaigns", "Maps", "MapsMP"}) {
            std::error_code error;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(kamDir / root, error)) {
                std::filesystem::path mission = entry.path();
                if (mission.extension() == ".map" &&
                    std::filesystem::exists(mission.replace_extension(".dat"))) {
                    maps.push_back(entry.path());
                }
            }
        }
        if (const char* part = std::getenv("KR_MAPS_PART"); part != nullptr) {
            std::size_t index = 0;
            std::size_t count = 0;
            char slash = 0;
            std::istringstream(part) >> index >> slash >> count;
            INFO("KR_MAPS_PART=" << part);
            REQUIRE((slash == '/' && index < count));
            std::ranges::sort(maps);
            std::vector<std::filesystem::path> own;
            for (std::size_t i = index; i < maps.size(); i += count) {
                own.push_back(maps[i]);
            }
            return own;
        }
        return maps;
    }

    // A few maps of that installation that differ as much as they can.
    inline std::vector<std::filesystem::path> variedRemakeMaps(const std::filesystem::path& kamDir) {
        std::vector<std::filesystem::path> maps;
        for (const char* name : {
                 "MapsMP/Paradise Island/Paradise Island",        // the largest size, many computer players
                 "MapsMP/Arena/Arena",                            // the smallest size, a fight
                 "Campaigns/The Federation of Neryn/VAS09/VAS09", // far from square, the original map format
                 "MapsMP/TPR 05/TPR 05",                          // co-operative
                 "MapsMP/Cursed Land/Cursed Land",                // a fight without houses or roads
                 "MapsMP/Shallows of Death/Shallows of Death",    // much stone
                 "MapsMP/Battle Sun/Battle Sun",                  // much ore
                 "Campaigns/The Shattered Kingdom/TSK09/TSK09",   // campaign: unlocks, events, .libx texts
                 "MapsMP/Gorges/Gorges",                          // taller than wide
             }) {
            maps.push_back(kamDir / (std::string(name) + ".map"));
        }
        return maps;
    }

    inline constexpr std::int32_t kEdge = 32;

    // Flat grass with a road along row 4, a corn field at (20, 20) and a storehouse placed at (10, 12).
    inline content::MapDocument furnishedMap() {
        const auto& types = gameData().sim.houseTypes.types;
        const auto store = std::ranges::find(types, "store", &data::HouseTypeDefinition::key);
        REQUIRE(store != types.end());
        content::OriginalMap map{.terrain = sim::Terrain(kEdge, kEdge),
                                 .look = {},
                                 .houses = {{.type = store->id, .owner = 0, .x = 10, .y = 12}},
                                 .playerColors = content::defaultPlayerColors(gameData().import),
                                 .units = {},
                                 .groups = {},
                                 .groupOrders = {},
                                 .alliances = {},
                                 .houseLocks = {},
                                 .fields = {{.tile = {20, 20}, .kind = sim::FieldKind::Corn, .stage = 0}}};
        for (std::int32_t x = 0; x < kEdge; ++x) {
            map.terrain.setTileOverlay(x, 4, sim::TileOverlay::Road);
        }
        return content::MapDocument{.map = std::move(map)};
    }

    // Both files the document saves as, one after the other; requires that it can be saved.
    inline std::string fileBytes(const EditorDocument& document) {
        // Test cases run as parallel processes, so each needs a folder of its own.
        const std::size_t testCase = std::hash<std::string>{}(Catch::getResultCapture().getCurrentTestName());
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() / ("kr_mapdoc_bytes_" + std::to_string(testCase));
        const GameData& data = gameData();
        const content::KrMapRules rules{.tiles = data.import.tileDefinitions,
                                        .houses = data.sim.houseTypes,
                                        .units = data.sim.unitDefinitions.types,
                                        .wares = data.sim.wares,
                                        .fieldStages = data.sim.fieldStages,
                                        .playerColors = data.import.playerColors};
        const auto issues = content::writeKrMap(folder, "bytes", document.data(), rules);
        for (const auto& issue : issues) {
            UNSCOPED_INFO(issue.where << ": " << issue.message);
        }
        REQUIRE(issues.empty());
        std::string bytes;
        for (const char* name : {"bytes.krmap", "bytes.krlayers"}) {
            std::ifstream file(folder / name, std::ios::binary);
            REQUIRE(file);
            bytes.append(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
        std::filesystem::remove_all(folder);
        return bytes;
    }

    inline std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

}
