#pragma once

#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <utility>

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

}
