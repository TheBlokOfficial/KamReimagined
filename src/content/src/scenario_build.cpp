#include "scenario_internal.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/map_file.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <set>
#include <utility>

namespace kr::content {

    namespace {

        // The scenario has no heights unless a legend entry gives one: flat ground.
        constexpr std::uint8_t kDefaultHeight = 0;

        struct Cell {
            std::uint16_t tile = 0;
            std::uint8_t kind = 0;
            std::uint8_t height = kDefaultHeight;
            std::uint16_t object = data::kMapObjectNone;
        };

        data::MissionCommand command(std::string name, std::initializer_list<std::int32_t> params) {
            data::MissionCommand result;
            result.name = std::move(name);
            for (const std::int32_t value : params) {
                result.params.emplace_back(value);
            }
            return result;
        }

        // Fills `cell` from a legend entry; the error names the legend path.
        std::optional<Failure> resolveCell(const ScenarioLegendEntry& entry, const std::string& source,
                                           const content::SimData& sim, const content::ImportData& importData,
                                           const data::ScenarioPalette& palette, Cell& cell) {
            const std::string where = std::string("terrain.legend.") + entry.symbol;
            if (entry.tile.isNumber) {
                cell.tile = entry.tile.number;
                if (cell.tile >= importData.tileDefinitions.size()) {
                    return fail(source, where + ".tile",
                                "tile " + std::to_string(cell.tile) + " is not defined");
                }
                cell.kind = importData.tileDefinitions[cell.tile].cornerKinds[0];
            } else {
                const auto found = palette.tiles.find(entry.tile.name);
                if (found == palette.tiles.end()) {
                    return fail(source, where + ".tile", "unknown tile '" + entry.tile.name + "'");
                }
                const auto kind = sim.terrainKinds.findByName(found->second.kind);
                if (!kind) {
                    return fail(source, where + ".tile",
                                "tile '" + entry.tile.name + "' has unknown terrain kind '" +
                                    found->second.kind + "'");
                }
                cell.tile = found->second.tile;
                if (cell.tile >= importData.tileDefinitions.size()) {
                    return fail(source, where + ".tile",
                                "tile " + std::to_string(cell.tile) + " is not defined");
                }
                cell.kind = *kind;
            }
            if (entry.height) {
                cell.height = *entry.height;
            }
            if (entry.object) {
                if (entry.object->isNumber) {
                    cell.object = entry.object->number;
                } else {
                    const auto found = palette.objects.find(entry.object->name);
                    if (found == palette.objects.end()) {
                        return fail(source, where + ".object", "unknown object '" + entry.object->name + "'");
                    }
                    cell.object = found->second.object;
                }
            }
            return std::nullopt;
        }

        // The grid as a .map: vertex (x, y) holds the tile it is the top-left corner of and, like
        // the file format's spare last row and column, copies its neighbour on the far edge.
        std::optional<Failure> buildMapFile(const ScenarioFile& file, const std::string& source,
                                            const content::SimData& sim,
                                            const content::ImportData& importData,
                                            const data::ScenarioPalette& palette, data::MapFile& map) {
            const ScenarioTerrain& terrain = file.terrain;
            std::array<std::optional<Cell>, 256> cells;
            for (const ScenarioLegendEntry& entry : terrain.legend) {
                Cell cell;
                if (auto failure = resolveCell(entry, source, sim, importData, palette, cell)) {
                    return failure;
                }
                cells[static_cast<unsigned char>(entry.symbol)] = cell;
            }
            const std::size_t width = terrain.width();
            const std::size_t height = terrain.height();
            if (width == 0 || height == 0) {
                return fail(source, "terrain.rows", "the grid is empty");
            }
            map.format = data::MapFormat::Remake;
            map.revision = 16000;
            map.verticesX = static_cast<std::int32_t>(width + 1);
            map.verticesY = static_cast<std::int32_t>(height + 1);
            for (std::size_t y = 0; y <= height; ++y) {
                for (std::size_t x = 0; x <= width; ++x) {
                    const char symbol = terrain.rows[std::min(y, height - 1)][std::min(x, width - 1)];
                    const Cell& cell = *cells[static_cast<unsigned char>(symbol)]; // the parser checked it
                    data::MapTile tile;
                    tile.terrain = cell.tile;
                    tile.height = cell.height;
                    tile.object = cell.object;
                    map.tiles.push_back(tile);
                    map.vertexKinds.push_back(cell.kind);
                }
            }
            for (std::size_t i = 0; i < file.roads.size(); ++i) {
                const ScenarioPoint& road = file.roads[i];
                if (road.x >= width || road.y >= height) {
                    return fail(source, "roads[" + std::to_string(i) + "]", "the tile is outside the map");
                }
                map.tiles[road.y * (width + 1) + road.x].overlay =
                    static_cast<std::uint8_t>(sim::TileOverlay::Road);
            }
            return std::nullopt;
        }

        // The mission script of the scenario's alliances, houses, units and groups, in that order: houses
        // first, as in a .dat, so units step aside from them (ADR-0008 point 4). Every placement is
        // preceded by its owner's SET_CURR_PLAYER.
        std::optional<Failure> buildScript(const ScenarioFile& file, const std::string& source,
                                           const content::SimData& sim, data::MissionScript& script) {
            std::set<std::uint8_t> hands;
            for (std::size_t i = 0; i < file.players.size(); ++i) {
                if (file.players[i].hand >= content::kMaxPlayers) {
                    return fail(source, indexed("players", i, "hand"),
                                "the hand must be below " + std::to_string(content::kMaxPlayers));
                }
                hands.insert(file.players[i].hand);
            }
            const auto width = file.terrain.width();
            const auto height = file.terrain.height();
            const auto owner = [&](std::string_view list, std::size_t i,
                                   const ScenarioPlacement& placement) -> std::optional<Failure> {
                if (!hands.contains(placement.owner)) {
                    return fail(source, indexed(list, i, "owner"),
                                "no player has the hand " + std::to_string(placement.owner));
                }
                if (placement.at.x >= width || placement.at.y >= height) {
                    return fail(source, indexed(list, i, "at"), "the place is outside the map");
                }
                script.commands.push_back(command("SET_CURR_PLAYER", {placement.owner}));
                return std::nullopt;
            };

            for (std::size_t i = 0; i < file.players.size(); ++i) {
                const ScenarioPlayer& player = file.players[i];
                for (std::size_t j = 0; j < player.allyOf.size(); ++j) {
                    if (!hands.contains(player.allyOf[j])) {
                        return fail(source,
                                    "players[" + std::to_string(i) + "].allyOf[" + std::to_string(j) + "]",
                                    "no player has the hand " + std::to_string(player.allyOf[j]));
                    }
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    script.commands.push_back(command("SET_ALLIANCE", {player.allyOf[j], 1}));
                }
                for (const ScenarioGoal& goal : player.goals) {
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    script.commands.push_back(
                        command(goal.kind == ScenarioGoalKind::Survive ? "ADD_LOST_GOAL" : "ADD_GOAL",
                                {goal.condition, 0, 0, goal.target}));
                }
                for (std::size_t j = 0; j < player.unitLock.size(); ++j) {
                    const data::UnitTypeTable& units = sim.unitDefinitions.types;
                    const auto type = units.idOfKey(player.unitLock[j]);
                    if (!type || !units.types[*type].scriptGroupId) {
                        return fail(source, indexed("players", i, "unitLock"),
                                    "unknown unit type '" + player.unitLock[j] + "'");
                    }
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    script.commands.push_back(command("BLOCK_UNIT", {*units.types[*type].scriptGroupId, 0}));
                }
                for (std::size_t j = 0; j < player.tradeLock.size(); ++j) {
                    const auto ware =
                        std::ranges::find(sim.wares.types, player.tradeLock[j], &data::WareDefinition::key);
                    if (ware == sim.wares.types.end()) {
                        return fail(source, indexed("players", i, "tradeLock"),
                                    "unknown ware '" + player.tradeLock[j] + "'");
                    }
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    script.commands.push_back(
                        command("BLOCK_TRADE", {static_cast<std::int32_t>(ware - sim.wares.types.begin())}));
                }
                for (std::size_t j = 0; j < player.houseLock.size(); ++j) {
                    const ScenarioHouseLock& lock = player.houseLock[j];
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    if (lock.type == kAllHouses) {
                        script.commands.push_back(command("RELEASE_ALL_HOUSES", {}));
                        continue;
                    }
                    const data::HouseTypeDefinition* type = findHouse(sim, lock.type);
                    if (type == nullptr) {
                        return fail(source, indexed("players", i, "houseLock") + "." + lock.type,
                                    "unknown house type '" + lock.type + "'");
                    }
                    script.commands.push_back(
                        command(lock.mode == ScenarioLockMode::Blocked ? "BLOCK_HOUSE" : "RELEASE_HOUSE",
                                {type->scriptId}));
                }
            }
            for (std::size_t i = 0; i < file.houses.size(); ++i) {
                const ScenarioPlacement& house = file.houses[i];
                const data::HouseTypeDefinition* type = findHouse(sim, house.type);
                if (type == nullptr) {
                    return fail(source, indexed("houses", i, "type"),
                                "unknown house type '" + house.type + "'");
                }
                if (auto failure = owner("houses", i, house)) {
                    return failure;
                }
                script.commands.push_back(command("SET_HOUSE", {type->scriptId, house.at.x, house.at.y}));
            }
            for (std::size_t i = 0; i < file.units.size(); ++i) {
                const ScenarioUnit& unit = file.units[i];
                const data::UnitTypeDefinition* type = findUnit(sim, unit.type);
                if (type == nullptr) {
                    return fail(source, indexed("units", i, "type"), "unknown unit type '" + unit.type + "'");
                }
                if (!type->scriptUnitId || type->kind == data::UnitKind::Warrior) {
                    return fail(source, indexed("units", i, "type"),
                                "'" + unit.type +
                                    "' cannot be placed as a single unit (warriors go in groups)");
                }
                if (auto failure = owner("units", i, unit)) {
                    return failure;
                }
                if (!unit.fishCount) {
                    script.commands.push_back(
                        command("SET_UNIT", {*type->scriptUnitId, unit.at.x, unit.at.y}));
                    continue;
                }
                if (sim.unitDefinitions.types.rules.fishType != type->id) {
                    return fail(source, indexed("units", i, "fishCount"),
                                "only a fish has a fish count, '" + unit.type + "' is not one");
                }
                script.commands.push_back(
                    command("SET_UNIT", {*type->scriptUnitId, unit.at.x, unit.at.y, *unit.fishCount}));
            }
            for (std::size_t i = 0; i < file.groups.size(); ++i) {
                const ScenarioGroup& group = file.groups[i];
                const data::UnitTypeDefinition* type = findUnit(sim, group.type);
                if (type == nullptr) {
                    return fail(source, indexed("groups", i, "type"),
                                "unknown unit type '" + group.type + "'");
                }
                if (!type->scriptGroupId || type->kind != data::UnitKind::Warrior) {
                    return fail(source, indexed("groups", i, "type"),
                                "'" + group.type + "' is not a warrior");
                }
                if (group.count == 0 || group.columns == 0) {
                    return fail(source, indexed("groups", i, group.count == 0 ? "count" : "columns"),
                                "must be at least 1");
                }
                if (auto failure = owner("groups", i, group)) {
                    return failure;
                }
                script.commands.push_back(command("SET_GROUP", {*type->scriptGroupId, group.at.x, group.at.y,
                                                                static_cast<std::int32_t>(group.facing),
                                                                group.columns, group.count}));
            }
            return std::nullopt;
        }

        // The importer's warnings and rejections are mistakes in a scenario, never a quiet loss.
        std::optional<Failure> checkImport(const content::OriginalMapResult& imported,
                                           const ScenarioFile& file, const std::string& source) {
            if (!imported.ok()) {
                return fail(source, "import", imported.error);
            }
            const content::MissionTerrainStats& stats = imported.mission;
            if (!stats.warnings.empty()) {
                return fail(source, "import", stats.warnings.front());
            }
            if (stats.housesRejected != 0) {
                return fail(source, "houses", "the importer rejects a house (the place is not buildable)");
            }
            if (stats.unitsRejected != 0) {
                return fail(source, "units", "the importer found no free tile for a unit");
            }
            const content::OriginalMap& map = *imported.map;
            if (map.houses.size() != file.houses.size() || map.units.size() != file.units.size() ||
                map.groups.size() != file.groups.size()) {
                return fail(source, "import",
                            "the importer placed another number of houses, units or groups");
            }
            for (std::size_t i = 0; i < file.groups.size(); ++i) {
                if (map.groups[i].members.size() != file.groups[i].count) {
                    return fail(source, indexed("groups", i, "count"),
                                "the group did not get all its members");
                }
            }
            return std::nullopt;
        }

        // Overrides the drawn start conditions of the importer's units and group members with the file's.
        // Group members are in placement order; the importer checked the counts (checkImport).
        std::optional<Failure> applyConditions(const ScenarioFile& file, const std::string& source,
                                               const content::SimData& sim, content::OriginalMap& map) {
            const std::int32_t most = sim.unitDefinitions.types.rules.maxCondition;
            const auto within = [&](std::int32_t condition,
                                    const std::string& where) -> std::optional<Failure> {
                if (condition > most) {
                    return fail(source, where, "above the maximum condition " + std::to_string(most));
                }
                return std::nullopt;
            };
            for (std::size_t i = 0; i < file.units.size(); ++i) {
                if (!file.units[i].condition) {
                    continue;
                }
                if (auto failure = within(*file.units[i].condition, indexed("units", i, "condition"))) {
                    return failure;
                }
                map.units[i].condition = *file.units[i].condition;
            }
            for (std::size_t i = 0; i < file.groups.size(); ++i) {
                const ScenarioGroup& group = file.groups[i];
                auto& members = map.groups[i].members;
                for (std::size_t j = 0; j < members.size(); ++j) {
                    const bool each = !group.conditions.empty();
                    if (!each && !group.condition) {
                        break;
                    }
                    const std::int32_t condition = each ? group.conditions[j] : *group.condition;
                    if (auto failure =
                            within(condition, indexed("groups", i, each ? "conditions" : "condition"))) {
                        return failure;
                    }
                    members[j].condition = condition;
                }
            }
            return std::nullopt;
        }

        // No .dat command carries an unlock rule, so the players' rules go straight into the map, with
        // house type ids as populateWorld wants them (ADR-0026).
        std::optional<Failure> applyUnlockRules(const ScenarioFile& file, const std::string& source,
                                                const content::SimData& sim, content::OriginalMap& map) {
            for (std::size_t i = 0; i < file.players.size(); ++i) {
                const ScenarioPlayer& player = file.players[i];
                for (std::size_t j = 0; j < player.unlockRule.size(); ++j) {
                    const ScenarioUnlockRule& rule = player.unlockRule[j];
                    const data::HouseTypeDefinition* when = findHouse(sim, rule.when);
                    const data::HouseTypeDefinition* type = findHouse(sim, rule.type);
                    const std::string where =
                        indexed("players", i, "unlockRule") + "[" + std::to_string(j) + "]";
                    if (when == nullptr || type == nullptr) {
                        return fail(source, where + (when == nullptr ? ".when" : ".type"),
                                    "unknown house type '" + (when == nullptr ? rule.when : rule.type) + "'");
                    }
                    map.unlockRules.push_back(
                        {.hand = player.hand,
                         .when = static_cast<std::uint8_t>(when - sim.houseTypes.types.data()),
                         .type = static_cast<std::uint8_t>(type - sim.houseTypes.types.data()),
                         .mode = rule.mode == ScenarioRuleMode::Granted ? sim::HouseLock::Granted
                                                                        : sim::HouseLock::Default});
                }
            }
            return std::nullopt;
        }

        // The computer hands go straight into the map, as readAiSetups would from SET_AI_* lines, so
        // buildWorld makes them HandController::Ai.
        std::optional<Failure> applyAiSetups(const ScenarioFile& file, const std::string& source,
                                             content::OriginalMap& map) {
            const auto inside = [&](std::uint16_t x, std::uint16_t y) {
                return x < file.terrain.width() && y < file.terrain.height();
            };
            for (std::size_t i = 0; i < file.players.size(); ++i) {
                const ScenarioPlayer& player = file.players[i];
                if (!player.ai) {
                    continue;
                }
                if (!inside(player.ai->startX, player.ai->startY)) {
                    return fail(source, indexed("players", i, "ai") + ".startPosition",
                                "the place is outside the map");
                }
                for (std::size_t j = 0; j < player.ai->defence.size(); ++j) {
                    const data::AiDefencePosition& position = player.ai->defence[j];
                    if (!inside(position.x, position.y)) {
                        return fail(source,
                                    indexed("players", i, "ai") + ".defence[" + std::to_string(j) + "].at",
                                    "the place is outside the map");
                    }
                }
                for (std::size_t j = 0; j < player.ai->attacks.size(); ++j) {
                    const data::AiAttack& attack = player.ai->attacks[j];
                    if (!inside(attack.x, attack.y)) {
                        return fail(source,
                                    indexed("players", i, "ai") + ".attacks[" + std::to_string(j) +
                                        "].position",
                                    "the place is outside the map");
                    }
                }
                map.aiSetups[player.hand] = *player.ai;
            }
            return std::nullopt;
        }

    }

    ScenarioLoadResult buildScenario(const ScenarioFile& file, const std::string& source,
                                     const content::SimData& sim, const content::ImportData& importData,
                                     const data::ScenarioPalette& palette, core::Logger& log) {
        ScenarioLoadResult result;
        data::MapFile mapFile;
        data::MissionScript script;
        std::optional<Failure> failure = buildMapFile(file, source, sim, importData, palette, mapFile);
        if (!failure) {
            failure = buildScript(file, source, sim, script);
        }
        std::vector<ScenarioExpect> expect = file.expect;
        if (!failure) {
            failure = resolveExpect(file, source, sim, expect);
        }
        std::vector<ScenarioOrder> orders = file.orders;
        if (!failure) {
            failure = resolveOrders(file, source, sim, orders);
        }
        if (failure) {
            result.error = std::move(failure->text);
            return result;
        }
        const content::MissionTerrainRules rules = makeMissionRules(sim, importData);
        content::OriginalMapResult imported = loadOriginalMap(mapFile, importData.transitions, script, rules);
        if ((failure = checkImport(imported, file, source))) {
            result.error = std::move(failure->text);
            return result;
        }

        if ((failure = applyConditions(file, source, sim, *imported.map)) ||
            (failure = applyUnlockRules(file, source, sim, *imported.map)) ||
            (failure = applyAiSetups(file, source, *imported.map))) {
            result.error = std::move(failure->text);
            return result;
        }

        imported.map->events = {.events = file.events};
        if (const std::string error = content::checkEventConditions(imported.map->events, sim.houseTypes,
                                                                    sim.unitDefinitions.types);
            !error.empty()) {
            result.error = fail(source, "events", error).text;
            return result;
        }
        if (const std::string error = checkEventGroups(imported.map->events, imported.map->groups);
            !error.empty()) {
            result.error = fail(source, "events", error).text;
            return result;
        }
        imported.map->defaultGoals = file.defaultGoals;
        imported.map->fightMode = file.defaultGoals == DefaultGoals::Fight;
        if (file.exploredAll) {
            for (std::size_t i = 0; i < file.players.size(); ++i) {
                imported.map->clearUps.push_back(
                    {.hand = static_cast<std::uint8_t>(i), .all = true, .at = {}, .radius = 0});
            }
        }
        content::PopulatedIds placed;
        sim::World world = buildWorld(*imported.map, sim, file.seed, log, &placed, file.fog);
        const auto missing = [](const auto& list) {
            return std::ranges::any_of(list, [](const auto& id) { return id.empty(); });
        };
        if (missing(placed.houses) || missing(placed.units) || missing(placed.groups)) {
            result.error = fail(source, "world", "a house, unit or group could not be inserted").text;
            return result;
        }
        if ((failure = addHouseWares(file, source, sim, world, placed.houses))) {
            result.error = std::move(failure->text);
            return result;
        }
        if ((failure = placeUnitsInside(file, source, world, placed.houses, placed.units))) {
            result.error = std::move(failure->text);
            return result;
        }
        if ((failure = placeFields(file, source, world))) {
            result.error = std::move(failure->text);
            return result;
        }
        // The expectations of tick 0 and the start snapshot read the world as a load of it would rebuild it.
        world.finishSetup();

        Scenario scenario{file.description,
                          std::move(world),
                          std::move(imported.map->look),
                          file.seed,
                          file.localHand,
                          std::move(orders),
                          {},
                          std::move(expect),
                          file.checks,
                          file.slow,
                          file.knownBug,
                          file.saveAt,
                          imported.map->aiSetups};
        const auto name = [&](const std::string& id, ScenarioEntity entity) {
            if (!id.empty()) {
                scenario.ids.emplace(id, entity);
            }
        };
        for (std::size_t i = 0; i < file.houses.size(); ++i) {
            name(file.houses[i].id, placed.houses[i]);
        }
        for (std::size_t i = 0; i < file.units.size(); ++i) {
            name(file.units[i].id, placed.units[i]);
        }
        for (std::size_t i = 0; i < file.groups.size(); ++i) {
            name(file.groups[i].id, placed.groups[i]);
        }
        result.scenario.emplace(std::move(scenario));
        return result;
    }

    ScenarioLoadResult loadScenario(const std::filesystem::path& path, const content::SimData& sim,
                                    const content::ImportData& importData,
                                    const data::ScenarioPalette& palette, core::Logger& log,
                                    std::optional<std::uint64_t> seed) {
        ScenarioResult parsed = readScenario(path);
        if (!parsed.ok()) {
            ScenarioLoadResult result;
            result.error = parsed.error.toString();
            return result;
        }
        if (seed) {
            parsed.scenario.seed = *seed;
        }
        return buildScenario(parsed.scenario, path.string(), sim, importData, palette, log);
    }

}
