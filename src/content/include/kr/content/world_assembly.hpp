#pragma once

#include <kr/content/original_map.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/ai_tactics.hpp>
#include <kr/data/build_menu.hpp>
#include <kr/data/deposit_table.hpp>
#include <kr/data/goal_sets.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/market_look.hpp>
#include <kr/data/market_ratios.hpp>
#include <kr/data/object_groups.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::content {

    // Remake's chart sampling period in ticks by mission mode (g6-map.md R1); the results screen tells the
    // mode from the world's period.
    inline constexpr std::uint32_t kBuildChartPeriod = 150;
    inline constexpr std::uint32_t kFightChartPeriod = 30;

    // Everything a sim::World needs besides its terrain and its seed, from our data files and the KaM Remake
    // installation. No window, no GL, no UI assets. All of it is required: a world on zeroed stats or empty
    // tables would run and hide the mistake.
    struct SimData {
        data::TerrainKindTable terrainKinds;                                // terrain_kinds.json
        data::DepositTable deposits;                                        // deposits.json
        std::array<data::MapElement, data::kMapElementCount> mapElements{}; // mapelem.dat
        data::HouseTypeTable houseTypes;                                    // houses.json
        data::BuildMenu buildMenu;                                          // build_menu.json
        data::HouseDatFile houseDat;                                        // houses.dat, also for drawing
        data::UnitDatFile unitDat;                                          // unit.dat, also for drawing
        data::WareTable wares;                                              // wares.json
        data::MarketRatios marketRatios;                                    // market_ratios.json
        data::MarketLook marketLook;                                        // market.json, for drawing
        data::WareDistribution wareDistribution;                            // ware_distribution.json
        data::WorkPlanTable workPlans;                                      // work_plans.json
        std::vector<data::HouseEconomy> houseEconomy; // by house type id: houses.json + houses.dat + plans
        sim::UnitDefinitions unitDefinitions;         // units.json + unit.dat + movement.json + combat.json
        sim::TreeRules treeRules;                     // map_objects.json
        data::FieldStages fieldStages;                // map_objects.json
        data::GoalSets goalSets;                      // goal_sets.json: mission goal conditions 3, 4, 6, 7, 8
        data::AiTactics aiTactics; // ai/tactics.json: for the AI controllers, not the world
    };

    struct SimDataResult {
        std::optional<SimData> data;
        std::string error;                 // empty on success: the file and the reason
        std::vector<std::string> warnings; // minor data mistakes (unit.dat patches) that do not stop the load

        [[nodiscard]] bool ok() const noexcept { return data.has_value(); }
    };

    // Reads our data files from `dataDir` (the assets_src layout) and the map elements, house and unit
    // defines from `packDir`'s defines.krpk (the runtime packs the importer builds, the game's `data/packs`).
    [[nodiscard]] SimDataResult loadSimData(const std::filesystem::path& dataDir,
                                            const std::filesystem::path& packDir);

    // What the map import needs besides SimData: the look of the terrain (transitions, KaM tile definitions)
    // and the rules a mission applies to it.
    struct ImportData {
        data::TerrainTransitions transitions;              // terrain_transitions.json
        std::vector<data::TileDefinition> tileDefinitions; // data/defines/tiles.json of the KaM Remake
        data::MapObjectRuleTable objectRules;              // map_objects.json
        data::ObjectGroups objectGroups;                   // object_groups.json, for the map editor
        std::vector<data::Rgb8> playerColors;              // player_colors.json
        std::vector<data::Rgb8> mpPlayerColors;            // mp_player_colors.json: the menu's Color choices
        std::optional<data::Palette> palette; // packs/defines.krpk; none = SET_MAP_COLOR is ignored
        std::filesystem::path unlocksDir;     // <dataDir>/unlocks: the per-mission unlock files (optional)
        std::filesystem::path eventsDir;      // <dataDir>/events: the per-mission events files (optional)
    };

    struct ImportDataResult {
        std::optional<ImportData> data;
        std::string error; // empty on success: the file and the reason
        std::vector<std::string> warnings;

        [[nodiscard]] bool ok() const noexcept { return data.has_value(); }
    };

    // `packDir` holds the runtime packs the importer builds (the game's `data/packs`); the tile definitions
    // and the palette come from its defines.krpk, and a missing pack or entry is an error.
    [[nodiscard]] ImportDataResult loadImportData(const std::filesystem::path& dataDir,
                                                  const std::filesystem::path& packDir, const SimData& sim);

    // The rules loadOriginalMap() applies a mission with. Points into both arguments, which must outlive it.
    [[nodiscard]] MissionTerrainRules makeMissionRules(const SimData& sim, const ImportData& importData);

    // A world with the rules of `data` on a 1 x 1 terrain and nothing in it: the template sim::loadWorld()
    // fills, since it keeps the template's rules and reads terrain, seed and entities from the save.
    [[nodiscard]] sim::World makeRulesWorld(const SimData& data, std::uint64_t seed = 0);

    // Houses first, then units and groups in mission order (ADR-0008 point 4). The mission import already
    // checked every place, so anything populateWorld() cannot insert is a bug and is reported on `log`, as
    // are goals and events the world rejects. Takes the map's terrain. `ids`, if given, receives the entities
    // as populateWorld() reports them. Ends with sim::World::startFog(`fog`), so fog sharing follows the
    // mission's alliances.
    [[nodiscard]] sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed,
                                        core::Logger& log, PopulatedIds* ids = nullptr,
                                        sim::FogMode fog = sim::FogMode::Classic);

}
