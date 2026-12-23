#include <kr/content/world_assembly.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/goal_sets.hpp>
#include <kr/data/house_work_sounds.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/worker_step_sounds.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace kr::content {

    namespace {

        template <typename Result>
        std::string packFailure(const std::filesystem::path& path, const Result& result) {
            return path.generic_string() + ": " + result.message;
        }

        std::filesystem::path definesPackPath(const std::filesystem::path& packDir) {
            return packDir / "defines.krpk";
        }

        // The one place that hands SimData's rules to a world, so a fresh match and a loaded save share them.
        sim::World makeWorld(sim::Terrain terrain, const SimData& data, std::uint64_t seed) {
            return sim::World(std::move(terrain), seed, data.houseTypes, data.unitDefinitions,
                              sim::PassabilityRules(data.terrainKinds, data.mapElements, data.deposits),
                              data.treeRules, data.houseEconomy, data.fieldStages, data.wares,
                              data.marketRatios, data.wareDistribution);
        }

        // A hand counts for goals only if the mission gave it a house, a site or a unit at start (the
        // "enabled hand" of mission-goals.md P3); a goal of or about any other hand would decide at once.
        bool handPlaced(const sim::World& world, std::uint8_t hand) {
            return sim::hasHousesOrUnits(world.handStats(hand));
        }

        // The keys of goal_sets.json that the default goals use: all buildings, all troops.
        constexpr std::uint8_t kBuildingsCondition = 3;
        constexpr std::uint8_t kTroopsCondition = 4;

        // Remake's AddDefaultGoals for every placed hand: a survive goal on itself and a victory goal on each
        // other placed hand it sees as an enemy (allies are never listed).
        void addDefaultGoals(const sim::World& world, DefaultGoals mode, std::vector<MissionGoal>& goals) {
            if (mode == DefaultGoals::None) {
                return;
            }
            const std::uint8_t condition =
                mode == DefaultGoals::Build ? kBuildingsCondition : kTroopsCondition;
            for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (!handPlaced(world, hand)) {
                    continue;
                }
                goals.push_back({hand, MissionGoalKind::Survive, condition, hand});
                for (std::uint8_t other = 0; other < kMaxPlayers; ++other) {
                    if (other != hand && handPlaced(world, other) &&
                        world.alliance(hand, other) == sim::Alliance::Enemy) {
                        goals.push_back({hand, MissionGoalKind::Victory, condition, other});
                    }
                }
            }
        }

        // ADR-0025 "Remake conditions as instances": a victory goal on target t is any[count(t, set, ==, 0),
        // outcome(t, lost)], a survive goal count(t, set, >=, 1). A goal whose set is missing or names a
        // type past the masks is dropped with a warning.
        void setMissionGoals(sim::World& world, const std::vector<MissionGoal>& goals,
                             const data::GoalSets& sets, core::Logger& log) {
            std::array<std::vector<sim::Goal>, kMaxPlayers> byHand;
            for (const MissionGoal& goal : goals) {
                if (goal.hand >= kMaxPlayers || goal.target >= kMaxPlayers || !handPlaced(world, goal.hand) ||
                    !handPlaced(world, goal.target)) {
                    continue;
                }
                const data::GoalSet* set = sets.find(goal.condition);
                sim::ConditionNode count{.kind = sim::ConditionKind::Count, .hand = goal.target};
                const auto addBits = [](std::uint64_t& mask, const std::vector<std::uint8_t>& types) {
                    for (const std::uint8_t type : types) {
                        mask |= type < sim::kMaxGoalTypes ? std::uint64_t{1} << type : 0U;
                    }
                };
                if (set != nullptr) {
                    addBits(count.houses, set->houses);
                    addBits(count.units, set->unitTypes);
                }
                if (set == nullptr || std::popcount(count.houses) != std::ssize(set->houses) ||
                    std::popcount(count.units) != std::ssize(set->unitTypes)) {
                    log.log(core::LogLevel::Warning,
                            "goal condition {} of player {} is not supported, dropped",
                            unsigned{goal.condition}, unsigned{goal.hand});
                    continue;
                }
                if (goal.kind == MissionGoalKind::Survive) {
                    count.op = sim::CompareOp::AtLeast;
                    count.value = 1;
                    byHand[goal.hand].push_back({.kind = sim::GoalKind::Survive, .nodes = {count}});
                } else {
                    const sim::ConditionNode lost{.kind = sim::ConditionKind::Outcome,
                                                  .hand = goal.target,
                                                  .outcome = sim::HandOutcome::Lost};
                    byHand[goal.hand].push_back(
                        {.kind = sim::GoalKind::Victory,
                         .nodes = {{.kind = sim::ConditionKind::Any, .size = 3}, count, lost}});
                }
            }
            for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (!byHand[hand].empty() && !world.setGoals(hand, std::move(byHand[hand]))) {
                    log.log(core::LogLevel::Warning, "the goals of player {} were rejected", unsigned{hand});
                }
            }
        }

    }

    SimDataResult loadSimData(const std::filesystem::path& dataDir, const std::filesystem::path& packDir) {
        SimDataResult out;
        SimData data;

        const auto kindsPath = dataDir / "terrain" / "terrain_kinds.json";
        auto kinds = data::readTerrainKinds(kindsPath);
        if (!kinds.ok()) {
            out.error = kinds.error.toString();
            return out;
        }
        data.terrainKinds = std::move(kinds.table);

        auto deposits = data::readDeposits(dataDir / "terrain" / "deposits.json", data.terrainKinds);
        if (!deposits.ok()) {
            out.error = deposits.error.toString();
            return out;
        }
        data.deposits = std::move(deposits.table);

        // Packs are build products, so a missing one is a broken build, not an optional file (ADR-0035).
        const auto definesPath = definesPackPath(packDir);
        const data::PackResult defines = data::readPack(definesPath);
        if (!defines.ok()) {
            out.error = defines.message;
            return out;
        }

        auto elements = data::readPackValue<data::MapElements>(defines.pack, "mapelem");
        if (!elements.ok()) {
            out.error = packFailure(definesPath, elements);
            return out;
        }
        data.mapElements = elements.value;

        const auto houseTypesPath = dataDir / "houses" / "houses.json";
        auto houseTypes = data::readHouseTypes(houseTypesPath);
        if (!houseTypes.ok()) {
            out.error = houseTypes.error.toString();
            return out;
        }
        data.houseTypes = std::move(houseTypes.table);

        const auto buildMenu = data::readBuildMenu(dataDir / "houses" / "build_menu.json", data.houseTypes);
        if (!buildMenu.ok()) {
            out.error = buildMenu.error.toString();
            return out;
        }
        data.buildMenu = buildMenu.menu;

        auto houseDat = data::readPackValue<data::HouseDatFile>(defines.pack, "houses");
        if (!houseDat.ok()) {
            out.error = packFailure(definesPath, houseDat);
            return out;
        }
        data.houseDat = std::move(houseDat.value);

        const auto movementPath = dataDir / "units" / "movement.json";
        const auto movement = data::readMovementRules(movementPath);
        if (!movement.ok()) {
            out.error = movement.error.toString();
            return out;
        }
        const data::MovementRules& rules = movement.rules;

        const auto typesPath = dataDir / "units" / "units.json";
        auto types = data::readUnitTypes(typesPath);
        if (!types.ok()) {
            out.error = types.error.toString();
            return out;
        }
        auto unitDat = data::readPackValue<data::UnitDatFile>(defines.pack, "units");
        if (!unitDat.ok()) {
            out.error = packFailure(definesPath, unitDat);
            return out;
        }
        data.unitDat = std::move(unitDat.value);
        out.warnings = data::applyStatPatches(types.table, data.unitDat);

        data.unitDefinitions = sim::makeUnitDefinitions(types.table, data.unitDat, rules.speed);
        sim::UnitDefinitions& units = data.unitDefinitions;
        units.animal = rules.animal;
        units.pathCost = rules.pathCost;
        units.walk = rules.walk;
        units.group = rules.group;
        units.interaction = rules.interaction;
        units.outOfTheWay = rules.outOfTheWay;
        units.jam = rules.jam;

        const auto combatPath = dataDir / "units" / "combat.json";
        const auto combat = data::readCombatRules(combatPath, types.table);
        if (!combat.ok()) {
            out.error = combat.error.toString();
            return out;
        }
        units.combat = combat.rules;
        auto health = data::houseMaxHealthTable(data.houseTypes, data.houseDat,
                                                combat.rules.houseAttack.healthPerResource);
        if (!health.ok()) {
            out.error = health.error;
            return out;
        }
        units.houseMaxHealth = std::move(health.maxHealth);
        units.houseSight.reserve(data.houseTypes.types.size());
        for (const data::HouseTypeDefinition& type : data.houseTypes.types) {
            const bool known =
                type.scriptId < data.houseDat.records.size() && data.houseDat.records[type.scriptId];
            units.houseSight.push_back(data.houseTypes.sight.value_or(
                known ? data.houseDat.records[type.scriptId]->sight : std::int16_t{0}));
        }

        // As house_work.json: the sim gets the trigger columns only.
        const auto stepSoundsPath = dataDir / "sound" / "worker_steps.json";
        const auto stepSounds = data::readWorkerStepSounds(stepSoundsPath);
        if (!stepSounds.ok()) {
            out.error = stepSounds.error.toString();
            return out;
        }
        units.soundSteps.assign(units.types.types.size(), {});
        for (const auto& [key, sounds] : stepSounds.table.units) {
            const auto type = units.types.idOfKey(key);
            if (!type) {
                out.error = "cannot load '" + stepSoundsPath.string() + "': unknown unit '" + key + "'";
                return out;
            }
            for (const data::WorkerStepSound& sound : sounds) {
                for (const std::uint8_t step : sound.steps) {
                    units.soundSteps[*type].push_back(
                        {.anim = sound.anim, .step = step, .directions = sound.directions});
                }
            }
        }

        const auto waresPath = dataDir / "wares" / "wares.json";
        auto wares = data::readWares(waresPath);
        if (!wares.ok()) {
            out.error = wares.error.toString();
            return out;
        }
        data.wares = std::move(wares.table);
        if (data.wares.types.size() != sim::kWareCount) {
            out.error = "cannot load '" + waresPath.string() + "': expected " +
                        std::to_string(sim::kWareCount) + " wares (sim::kWareCount), found " +
                        std::to_string(data.wares.types.size());
            return out;
        }

        const auto ratiosPath = dataDir / "wares" / "market_ratios.json";
        auto ratios = data::readMarketRatios(ratiosPath);
        if (!ratios.ok()) {
            out.error = ratios.error.toString();
            return out;
        }
        for (std::size_t id = 0; id < ratios.table.wareKeys.size(); ++id) {
            if (data.wares.types[id].key != ratios.table.wareKeys[id]) {
                out.error = "cannot load '" + ratiosPath.string() + "': ware " + std::to_string(id) +
                            " is '" + ratios.table.wareKeys[id] + "', wares.json has '" +
                            data.wares.types[id].key + "'";
                return out;
            }
        }
        data.marketRatios = std::move(ratios.table);

        const auto lookPath = dataDir / "houses" / "market.json";
        auto look = data::readMarketLook(lookPath);
        if (!look.ok()) {
            out.error = look.error.toString();
            return out;
        }
        for (std::size_t id = 0; id < look.look.wares.size(); ++id) {
            if (data.wares.types[id].key != look.look.wares[id].key) {
                out.error = "cannot load '" + lookPath.string() + "': ware " + std::to_string(id) + " is '" +
                            look.look.wares[id].key + "', wares.json has '" + data.wares.types[id].key + "'";
                return out;
            }
        }
        // The marketplace has no houses.dat record; its sight is the look file's (Remake's override) unless
        // houses.json sets one radius for every type.
        for (std::size_t id = 0; id < data.houseTypes.types.size(); ++id) {
            if (data.houseTypes.types[id].market && !data.houseTypes.sight && id < units.houseSight.size()) {
                units.houseSight[id] = look.look.sight;
            }
        }
        data.marketLook = std::move(look.look);
        if (const std::string problem = data::checkUnitReferences(types.table, data.wares);
            !problem.empty()) {
            out.error = "cannot load '" + typesPath.string() + "': " + problem;
            return out;
        }
        if (const std::string problem = data::checkHouseReferences(data.houseTypes, data.wares, types.table);
            !problem.empty()) {
            out.error = "cannot load '" + houseTypesPath.string() + "': " + problem;
            return out;
        }
        const auto distributionPath = dataDir / "houses" / "ware_distribution.json";
        auto distribution = data::readWareDistribution(distributionPath);
        if (!distribution.ok()) {
            out.error = distribution.error.toString();
            return out;
        }
        if (const std::string problem =
                data::resolveWareDistribution(distribution.table, data.wares, data.houseTypes);
            !problem.empty()) {
            out.error = "cannot load '" + distributionPath.string() + "': " + problem;
            return out;
        }
        data.wareDistribution = std::move(distribution.table);

        const auto plansPath = dataDir / "houses" / "work_plans.json";
        auto plans = data::readWorkPlans(plansPath);
        if (!plans.ok()) {
            out.error = plans.error.toString();
            return out;
        }
        data.workPlans = std::move(plans.table);
        if (const std::string problem =
                data::checkWorkPlanReferences(data.workPlans, data.houseTypes, data.wares);
            !problem.empty()) {
            out.error = "cannot load '" + plansPath.string() + "': " + problem;
            return out;
        }
        auto economy =
            data::houseEconomyTable(data.houseTypes, data.houseDat, data.wares, types.table, data.workPlans);
        if (!economy.ok()) {
            out.error = economy.error;
            return out;
        }
        data.houseEconomy = std::move(economy.houses);

        // Only the trigger columns reach the sim; the effects and gains are the sound director's.
        const auto houseSoundsPath = dataDir / "sound" / "house_work.json";
        const auto houseSounds = data::readHouseWorkSounds(houseSoundsPath);
        if (!houseSounds.ok()) {
            out.error = houseSounds.error.toString();
            return out;
        }
        for (const auto& [key, sounds] : houseSounds.table.houses) {
            const auto type = std::ranges::find(data.houseTypes.types, key, &data::HouseTypeDefinition::key);
            if (type == data.houseTypes.types.end()) {
                out.error = "cannot load '" + houseSoundsPath.string() + "': unknown house '" + key + "'";
                return out;
            }
            data::HouseEconomy& house = data.houseEconomy[static_cast<std::size_t>(
                std::distance(data.houseTypes.types.begin(), type))];
            for (const data::HouseWorkSound& sound : sounds) {
                for (const std::uint8_t step : sound.steps) {
                    house.soundSteps.push_back({.work = sound.work, .step = step});
                }
            }
        }

        const auto objectRules = data::readMapObjectRules(dataDir / "objects" / "map_objects.json",
                                                          data.terrainKinds.kinds.size());
        if (!objectRules.ok()) {
            out.error = objectRules.error.toString();
            return out;
        }
        data.treeRules =
            sim::TreeRules(objectRules.table.trees, objectRules.table.treeAges, objectRules.table.saplings,
                           data.mapElements, objectRules.table.objects);
        data.fieldStages = objectRules.table.fields;

        auto goalSets =
            data::readGoalSets(dataDir / "missions" / "goal_sets.json", data.houseTypes, types.table);
        if (!goalSets.ok()) {
            out.error = goalSets.error.toString();
            return out;
        }
        data.goalSets = std::move(goalSets.table);

        const auto tactics = data::readAiTactics(dataDir / "ai" / "tactics.json");
        if (!tactics.ok()) {
            out.error = tactics.error.toString();
            return out;
        }
        data.aiTactics = tactics.tactics;

        out.data = std::move(data);
        return out;
    }

    ImportDataResult loadImportData(const std::filesystem::path& dataDir,
                                    const std::filesystem::path& packDir, const SimData& sim) {
        ImportDataResult out;
        ImportData data;

        auto transitions =
            data::readTerrainTransitions(dataDir / "terrain" / "terrain_transitions.json", sim.terrainKinds);
        if (!transitions.ok()) {
            out.error = transitions.error.toString();
            return out;
        }
        data.transitions = std::move(transitions.transitions);

        // Packs are build products, so a missing one is a broken build, not an optional file (ADR-0035).
        const auto definesPath = definesPackPath(packDir);
        const data::PackResult defines = data::readPack(definesPath);
        if (!defines.ok()) {
            out.error = defines.message;
            return out;
        }

        auto tiles = data::readPackValue<std::vector<data::TileDefinition>>(defines.pack, "tiles");
        if (!tiles.ok()) {
            out.error = packFailure(definesPath, tiles);
            return out;
        }
        // The importer resolved the corner kinds against its terrain_kinds.json; a pack built from another
        // table would index past ours.
        const std::size_t kindCount = sim.terrainKinds.kinds.size();
        const bool kindsInRange =
            std::ranges::all_of(tiles.value, [kindCount](const data::TileDefinition& tile) {
                return std::ranges::all_of(tile.cornerKinds,
                                           [kindCount](std::uint8_t kind) { return kind < kindCount; });
            });
        if (!kindsInRange) {
            out.error =
                definesPath.generic_string() + ": entry 'tiles' names a terrain kind past terrain_kinds.json";
            return out;
        }
        data.tileDefinitions = std::move(tiles.value);

        auto objectRules =
            data::readMapObjectRules(dataDir / "objects" / "map_objects.json", sim.terrainKinds.kinds.size());
        if (!objectRules.ok()) {
            out.error = objectRules.error.toString();
            return out;
        }
        data.objectRules = std::move(objectRules.table);

        auto objectGroups =
            data::readObjectGroups(dataDir / "objects" / "object_groups.json", sim.terrainKinds.kinds.size());
        if (!objectGroups.ok()) {
            out.error = objectGroups.error.toString();
            return out;
        }
        data.objectGroups = std::move(objectGroups.groups);

        auto playerColors = data::readPlayerColors(dataDir / "players" / "player_colors.json");
        if (!playerColors.ok()) {
            out.error = playerColors.error.toString();
            return out;
        }
        data.playerColors = std::move(playerColors.colors);

        auto mpPlayerColors = data::readPlayerColors(dataDir / "players" / "mp_player_colors.json");
        if (!mpPlayerColors.ok()) {
            out.error = mpPlayerColors.error.toString();
            return out;
        }
        data.mpPlayerColors = std::move(mpPlayerColors.colors);

        data.unlocksDir = dataDir / "unlocks";
        data.eventsDir = dataDir / "events";

        auto palette = data::readPackValue<data::Palette>(defines.pack, "palette");
        if (!palette.ok()) {
            out.error = definesPath.generic_string() + ": " + palette.message;
            return out;
        }
        data.palette = palette.value;

        out.data = std::move(data);
        return out;
    }

    MissionTerrainRules makeMissionRules(const SimData& sim, const ImportData& importData) {
        return MissionTerrainRules{importData.objectRules,
                                   sim.terrainKinds,
                                   importData.tileDefinitions,
                                   sim.mapElements,
                                   sim.houseTypes,
                                   importData.playerColors,
                                   importData.palette ? &*importData.palette : nullptr,
                                   &sim.unitDefinitions,
                                   &sim.deposits,
                                   importData.unlocksDir,
                                   importData.eventsDir,
                                   &sim.wares};
    }

    sim::World makeRulesWorld(const SimData& data, std::uint64_t seed) {
        return makeWorld(sim::Terrain(1, 1), data, seed);
    }

    sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed, core::Logger& log,
                          PopulatedIds* ids, sim::FogMode fog) {
        sim::World world = makeWorld(std::move(map.terrain), data, matchSeed);
        // ADR-0030: a SET_AI_PLAYER hand is Ai, so its group orders carry OrderSource::Ai; the rest stay
        // Human.
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (map.aiSetups[hand]) {
                world.setHandController(static_cast<std::uint8_t>(hand), sim::HandController::Ai);
            }
        }
        PopulatedIds local;
        PopulatedIds& placed = ids != nullptr ? *ids : local;
        const PopulateFailures failures = populateWorld(world, map, &placed);
        // After populating: which hands the mission gave anything decides which goals count.
        std::vector<MissionGoal> goals = map.goals;
        addDefaultGoals(world, map.defaultGoals, goals);
        setMissionGoals(world, goals, data.goalSets, log);
        // The events' groups are taken once, at start (ADR-0031): by the ids just placed.
        if (!world.setMissionEvents(toSimEvents(map.events, map.groups, placed.groups, data.houseTypes,
                                                data.unitDefinitions.types))) {
            log.log(core::LogLevel::Warning, "the mission's events are invalid, dropped");
        }
        world.setChartPeriod(map.fightMode ? kFightChartPeriod : kBuildChartPeriod);
        world.startFog(fog);
        // ADR-0030 "Fog": Remake's AI never consults fog, so an AI hand knows every house and unit; after
        // startFog, which clears the flag.
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            if (map.aiSetups[hand]) {
                world.setFogKnowsAll(static_cast<std::uint8_t>(hand), true);
            }
        }
        // ADR-0029 start order: the initial stamps (startFog), `!CLEAR_UP`, then the mission's start actions.
        // The discs are not kept: the first-storehouse rule was dropped in S7, as no mission needs it.
        for (const MissionClearUp& clearUp : map.clearUps) {
            if (clearUp.all) {
                world.exploreFogAll(clearUp.hand);
            } else {
                world.exploreFog(clearUp.hand, {clearUp.at.x + 1, clearUp.at.y + 1}, clearUp.radius);
            }
        }
        // The mission's start actions (ADR-0031 E6) go here.
        if (failures != PopulateFailures{}) {
            log.log(core::LogLevel::Warning,
                    "{} houses, {} fields, {} units and {} groups were not inserted, {} "
                    "group orders not given",
                    failures.houses, failures.fields, failures.units, failures.groups, failures.groupOrders);
        }
        return world;
    }

}
