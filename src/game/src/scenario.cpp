#include <kr/content/original_map.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/game/scenario.hpp>
#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <set>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

namespace kr::game {

    namespace {

        // The scenario has no heights unless a legend entry gives one: flat ground.
        constexpr std::uint8_t kDefaultHeight = 0;

        struct Cell {
            std::uint16_t tile = 0;
            std::uint8_t kind = 0;
            std::uint8_t height = kDefaultHeight;
            std::uint16_t object = data::kMapObjectNone;
        };

        // One failed translation: "<file>: <where>: <what>".
        struct Failure {
            std::string text;
        };

        Failure fail(const std::string& source, const std::string& where, const std::string& what) {
            return Failure{source + ": " + where + ": " + what};
        }

        std::string indexed(std::string_view list, std::size_t index, std::string_view field) {
            return std::string(list) + "[" + std::to_string(index) + "]." + std::string(field);
        }

        data::MissionCommand command(std::string name, std::initializer_list<std::int32_t> params) {
            data::MissionCommand result;
            result.name = std::move(name);
            for (const std::int32_t value : params) {
                result.params.emplace_back(value);
            }
            return result;
        }

        // Fills `cell` from a legend entry; the error names the legend path.
        std::optional<Failure> resolveCell(const data::ScenarioLegendEntry& entry, const std::string& source,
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
        std::optional<Failure> buildMapFile(const data::ScenarioFile& file, const std::string& source,
                                            const content::SimData& sim,
                                            const content::ImportData& importData,
                                            const data::ScenarioPalette& palette, data::MapFile& map) {
            const data::ScenarioTerrain& terrain = file.terrain;
            std::array<std::optional<Cell>, 256> cells;
            for (const data::ScenarioLegendEntry& entry : terrain.legend) {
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
                const data::ScenarioPoint& road = file.roads[i];
                if (road.x >= width || road.y >= height) {
                    return fail(source, "roads[" + std::to_string(i) + "]", "the tile is outside the map");
                }
                map.tiles[road.y * (width + 1) + road.x].overlay =
                    static_cast<std::uint8_t>(sim::TileOverlay::Road);
            }
            return std::nullopt;
        }

        const data::HouseTypeDefinition* findHouse(const content::SimData& sim, std::string_view key) {
            const auto& types = sim.houseTypes.types;
            const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
            return found == types.end() ? nullptr : &*found;
        }

        const data::UnitTypeDefinition* findUnit(const content::SimData& sim, std::string_view key) {
            const auto& types = sim.unitDefinitions.types.types;
            const auto found = std::ranges::find(types, key, &data::UnitTypeDefinition::key);
            return found == types.end() ? nullptr : &*found;
        }

        // The mission script of the scenario's alliances, houses, units and groups, in that order: houses
        // first, as in a .dat, so units step aside from them (ADR-0008 point 4). Every placement is
        // preceded by its owner's SET_CURR_PLAYER.
        std::optional<Failure> buildScript(const data::ScenarioFile& file, const std::string& source,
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
                                   const data::ScenarioPlacement& placement) -> std::optional<Failure> {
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
                const data::ScenarioPlayer& player = file.players[i];
                for (std::size_t j = 0; j < player.allyOf.size(); ++j) {
                    if (!hands.contains(player.allyOf[j])) {
                        return fail(source,
                                    "players[" + std::to_string(i) + "].allyOf[" + std::to_string(j) + "]",
                                    "no player has the hand " + std::to_string(player.allyOf[j]));
                    }
                    script.commands.push_back(command("SET_CURR_PLAYER", {player.hand}));
                    script.commands.push_back(command("SET_ALLIANCE", {player.allyOf[j], 1}));
                }
            }
            for (std::size_t i = 0; i < file.houses.size(); ++i) {
                const data::ScenarioPlacement& house = file.houses[i];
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
                const data::ScenarioUnit& unit = file.units[i];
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
                const data::ScenarioGroup& group = file.groups[i];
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

        // Gives each ware its id from wares.json; an unknown key names `where`.
        std::optional<Failure> resolveWares(std::vector<data::ScenarioWareCount>& wares,
                                            const std::string& source, const content::SimData& sim,
                                            const std::string& where) {
            for (std::size_t i = 0; i < wares.size(); ++i) {
                const auto id = sim.wares.idOfKey(wares[i].ware);
                if (!id) {
                    return fail(source, where + "." + wares[i].ware, "unknown ware '" + wares[i].ware + "'");
                }
                wares[i].id = static_cast<std::uint8_t>(*id);
            }
            return std::nullopt;
        }

        // `expect` is a copy of the file's; the house conditions get their ware ids, and every ware must be
        // one the house type holds in that place (a store holds any).
        std::optional<Failure> resolveExpect(const data::ScenarioFile& file, const std::string& source,
                                             const content::SimData& sim,
                                             std::vector<data::ScenarioExpect>& expect) {
            for (std::size_t i = 0; i < expect.size(); ++i) {
                data::ScenarioExpect& entry = expect[i];
                if (entry.subject == data::ScenarioSubjectKind::Tile && entry.tile.kind) {
                    const auto kind = sim.terrainKinds.findByName(*entry.tile.kind);
                    if (!kind) {
                        return fail(source, indexed("expect", i, "kind"),
                                    "unknown terrain kind '" + *entry.tile.kind + "'");
                    }
                    entry.tile.kindId = *kind;
                }
                if (entry.subject == data::ScenarioSubjectKind::Unit && entry.unit.carrying &&
                    *entry.unit.carrying != "none") {
                    const auto ware = sim.wares.idOfKey(*entry.unit.carrying);
                    if (!ware) {
                        return fail(source, indexed("expect", i, "carrying"),
                                    "unknown ware '" + *entry.unit.carrying + "'");
                    }
                    entry.unit.carryingId = static_cast<std::uint8_t>(*ware);
                }
                if (entry.subject == data::ScenarioSubjectKind::Hand) {
                    for (const bool houses : {true, false}) {
                        const char* key = houses ? "statsHouses" : "statsUnits";
                        for (data::ScenarioStatCount& stat : houses ? entry.hand.houses : entry.hand.units) {
                            const data::HouseTypeDefinition* house =
                                houses ? findHouse(sim, stat.type) : nullptr;
                            const data::UnitTypeDefinition* unit =
                                houses ? nullptr : findUnit(sim, stat.type);
                            if (house == nullptr && unit == nullptr) {
                                return fail(source, indexed("expect", i, key) + "." + stat.type,
                                            std::string("unknown ") + (houses ? "house" : "unit") +
                                                " type '" + stat.type + "'");
                            }
                            stat.typeId = static_cast<std::uint8_t>(
                                houses ? house - sim.houseTypes.types.data() : unit->id);
                        }
                    }
                    continue;
                }
                if (entry.subject == data::ScenarioSubjectKind::Units ||
                    entry.subject == data::ScenarioSubjectKind::Groups) {
                    const bool groups = entry.subject == data::ScenarioSubjectKind::Groups;
                    const data::UnitTypeDefinition* type = findUnit(sim, entry.count.type);
                    if (type == nullptr) {
                        return fail(source, indexed("expect", i, groups ? "groups" : "units"),
                                    "unknown unit type '" + entry.count.type + "'");
                    }
                    if (groups && type->kind != data::UnitKind::Warrior) {
                        return fail(source, indexed("expect", i, "groups"),
                                    "'" + entry.count.type + "' is not a warrior");
                    }
                    entry.count.typeId = static_cast<std::uint8_t>(type->id);
                    continue;
                }
                if (entry.subject != data::ScenarioSubjectKind::House) {
                    continue;
                }
                const auto unitId = [&](const std::string& key, std::uint8_t& id,
                                        const std::string& where) -> std::optional<Failure> {
                    const data::UnitTypeDefinition* unit = findUnit(sim, key);
                    if (unit == nullptr) {
                        return fail(source, where, "unknown unit type '" + key + "'");
                    }
                    id = static_cast<std::uint8_t>(unit->id);
                    return std::nullopt;
                };
                if (entry.house.training && !entry.house.training->empty()) {
                    if (auto failure = unitId(*entry.house.training, entry.house.trainingId,
                                              indexed("expect", i, "training"))) {
                        return failure;
                    }
                }
                if (entry.house.schoolQueue) {
                    entry.house.schoolQueueIds.assign(entry.house.schoolQueue->size(), 0);
                    for (std::size_t q = 0; q < entry.house.schoolQueue->size(); ++q) {
                        if (auto failure =
                                unitId((*entry.house.schoolQueue)[q], entry.house.schoolQueueIds[q],
                                       indexed("expect", i, "schoolQueue"))) {
                            return failure;
                        }
                    }
                }
                if (entry.house.noTakeOut) {
                    entry.house.noTakeOutIds.assign(entry.house.noTakeOut->size(), 0);
                    for (std::size_t w = 0; w < entry.house.noTakeOut->size(); ++w) {
                        const auto id = sim.wares.idOfKey((*entry.house.noTakeOut)[w]);
                        if (!id) {
                            return fail(source, indexed("expect", i, "noTakeOut"),
                                        "unknown ware '" + (*entry.house.noTakeOut)[w] + "'");
                        }
                        entry.house.noTakeOutIds[w] = static_cast<std::uint8_t>(*id);
                    }
                }
                const auto house = std::ranges::find(file.houses, entry.id, &data::ScenarioHouse::id);
                const data::HouseTypeDefinition* type =
                    house == file.houses.end() ? nullptr : findHouse(sim, house->type);
                if (type == nullptr) {
                    continue; // the parser checked the id; an unknown type was reported with the houses
                }
                const bool store = type->accepts != data::HouseAccepts::None; // its stock, any ware
                const std::size_t typeIndex = static_cast<std::size_t>(type - sim.houseTypes.types.data());
                const data::HouseEconomy* economy =
                    typeIndex < sim.houseEconomy.size() ? &sim.houseEconomy[typeIndex] : nullptr;
                const auto resolve = [&](std::string_view key, std::vector<data::ScenarioWareCount>& wares,
                                         bool output) -> std::optional<Failure> {
                    const std::string where = indexed("expect", i, key);
                    if (auto failure = resolveWares(wares, source, sim, where)) {
                        return failure;
                    }
                    if (store) {
                        return std::nullopt;
                    }
                    const std::vector<std::uint8_t> empty;
                    const std::vector<std::uint8_t>& slots =
                        economy == nullptr ? empty : (output ? economy->outputs : economy->inputs);
                    for (const data::ScenarioWareCount& ware : wares) {
                        if (std::ranges::find(slots, ware.id) == slots.end()) {
                            return fail(source, where + "." + ware.ware,
                                        "'" + ware.ware + "' is not an " + (output ? "output" : "input") +
                                            " slot of '" + type->key + "'");
                        }
                    }
                    return std::nullopt;
                };
                if (auto failure = resolve("outputMin", entry.house.outputMin, true)) {
                    return failure;
                }
                if (auto failure = resolve("outputMax", entry.house.outputMax, true)) {
                    return failure;
                }
                if (auto failure = resolve("inputMin", entry.house.inputMin, false)) {
                    return failure;
                }
                if (auto failure = resolve("inputMax", entry.house.inputMax, false)) {
                    return failure;
                }
                for (const bool out : {false, true}) {
                    const char* key = out ? "marketOut" : "marketIn";
                    std::vector<data::ScenarioWareCount>& wares =
                        out ? entry.house.marketOut : entry.house.marketIn;
                    if (wares.empty()) {
                        continue;
                    }
                    if (!type->market) {
                        return fail(source, indexed("expect", i, key), "'" + type->key + "' is no market");
                    }
                    if (auto failure = resolveWares(wares, source, sim, indexed("expect", i, key))) {
                        return failure;
                    }
                }
            }
            return std::nullopt;
        }

        // Sets a placed market's trade, then its In and Out, as plain state: no exchange runs, unlike after
        // SetMarketAmount (economy-g5-market-panel.md §2).
        std::optional<Failure> setUpMarket(const data::ScenarioHouse& entry, std::size_t i,
                                           const std::string& source, const content::SimData& sim,
                                           sim::World& world, sim::EntityId<sim::House> house) {
            const auto wareId = [&](const std::string& key) -> std::optional<std::uint8_t> {
                if (key.empty()) {
                    return sim::kNoWare;
                }
                const auto id = sim.wares.idOfKey(key);
                return id ? std::optional<std::uint8_t>(static_cast<std::uint8_t>(*id)) : std::nullopt;
            };
            if (entry.market) {
                const auto from = wareId(entry.market->from);
                const auto to = wareId(entry.market->to);
                if (!from || !to) {
                    return fail(source, indexed("houses", i, "market"),
                                "unknown ware '" + (from ? entry.market->to : entry.market->from) + "'");
                }
                if (!world.setMarketTrade(house, *from, *to, entry.market->amount)) {
                    return fail(
                        source, indexed("houses", i, "market"),
                        "house is not a finished market, the wares are the same, or an amount above 0 "
                        "has no ratio");
                }
            }
            for (const bool out : {false, true}) {
                const char* key = out ? "marketOut" : "marketIn";
                for (const data::ScenarioWareCount& ware : out ? entry.marketOut : entry.marketIn) {
                    const auto id = sim.wares.idOfKey(ware.ware);
                    if (!id) {
                        return fail(source, indexed("houses", i, key) + "." + ware.ware,
                                    "unknown ware '" + ware.ware + "'");
                    }
                    if (!world.addMarketWares(house, static_cast<std::uint8_t>(*id), ware.count, out)) {
                        return fail(
                            source, indexed("houses", i, key) + "." + ware.ware,
                            out ? "house is not a finished market"
                                : "house is not a finished market, or the ware is not From of a running "
                                  "trade");
                    }
                }
            }
            return std::nullopt;
        }

        // Sets a placed house's starting delivery mode and accept flags (World::setHouseTerms); a house the
        // fields do not fit is a mistake in the file.
        std::optional<Failure> setUpTerms(const data::ScenarioHouse& entry, std::size_t i,
                                          const std::string& source, const content::SimData& sim,
                                          sim::World& world, sim::EntityId<sim::House> house) {
            if (!entry.deliveryMode && entry.refuse.empty() && !entry.refuseRecruits) {
                return std::nullopt;
            }
            const data::HouseTypeDefinition* type = findHouse(sim, entry.type);
            if (type == nullptr) {
                return std::nullopt; // an unknown type was reported with the houses
            }
            const bool store = type->accepts == data::HouseAccepts::Any;
            const bool barracks = type->accepts == data::HouseAccepts::Arms;
            if (entry.deliveryMode && !type->acceptsWares()) {
                return fail(source, indexed("houses", i, "deliveryMode"),
                            "'" + type->key + "' accepts no wares, so has no delivery mode");
            }
            if (entry.refuseRecruits && !barracks) {
                return fail(source, indexed("houses", i, "refuseRecruits"),
                            "'" + type->key + "' is not a barracks");
            }
            std::array<bool, sim::kWareCount> notAccept{};
            for (const std::string& key : entry.refuse) {
                const std::string where = indexed("houses", i, "refuse") + "." + key;
                const auto id = sim.wares.idOfKey(key);
                if (!id) {
                    return fail(source, where, "unknown ware '" + key + "'");
                }
                // An armor workshop refuses its own inputs only (D8).
                if (type->inputToggle && std::ranges::find(type->inputs, key) == type->inputs.end()) {
                    return fail(source, where, "'" + type->key + "' takes no '" + key + "'");
                }
                if (!store && !barracks && !type->inputToggle) {
                    return fail(source, where, "'" + type->key + "' is no store, barracks or armor workshop");
                }
                // A barracks takes only arms wares, so only they carry a flag.
                if (barracks && sim.wares.types[*id].group != data::WareGroup::Arms) {
                    return fail(source, where, "a barracks takes only arms wares");
                }
                notAccept[*id] = true;
            }
            const auto mode = entry.deliveryMode ? static_cast<sim::DeliveryMode>(*entry.deliveryMode)
                                                 : sim::DeliveryMode::Delivery;
            if (!world.setHouseTerms(house, mode, notAccept, entry.refuseRecruits)) {
                return fail(source, indexed("houses", i, "deliveryMode"), "house is not alive");
            }
            return std::nullopt;
        }

        // Puts the wares of the file's houses into the built ones: a store's stock, another house's input
        // slot or else its output slot; false from the world means the house has no slot for that ware. Sets
        // their beast ages too.
        std::optional<Failure> addHouseWares(const data::ScenarioFile& file, const std::string& source,
                                             const content::SimData& sim, sim::World& world,
                                             const std::vector<sim::EntityId<sim::House>>& houses) {
            for (std::size_t i = 0; i < file.houses.size(); ++i) {
                const data::HouseTypeDefinition* type = findHouse(sim, file.houses[i].type);
                const bool store = type != nullptr && type->accepts == data::HouseAccepts::Any;
                const bool barracks = type != nullptr && type->accepts == data::HouseAccepts::Arms;
                for (const data::ScenarioWareCount& ware : file.houses[i].wares) {
                    const auto id = sim.wares.idOfKey(ware.ware);
                    if (!id) {
                        return fail(source, indexed("houses", i, "wares") + "." + ware.ware,
                                    "unknown ware '" + ware.ware + "'");
                    }
                    const bool added = store || barracks
                                           ? world.addStoreWares(houses[i], *id, ware.count)
                                           : world.addInputWares(houses[i], *id, ware.count) ||
                                                 world.addOutputWares(houses[i], *id, ware.count);
                    if (!added) {
                        return fail(source, indexed("houses", i, "wares") + "." + ware.ware,
                                    "house does not accept " + ware.ware);
                    }
                }
                // The parser keeps ages at 0..3, so a refusal means a house that breeds no beasts.
                if (file.houses[i].beastAges && !world.setBeastAges(houses[i], *file.houses[i].beastAges)) {
                    return fail(source, indexed("houses", i, "beastAges"), "house breeds no beasts");
                }
                if (file.houses[i].recruits) {
                    for (std::uint8_t n = 0; n < *file.houses[i].recruits; ++n) {
                        if (!world.placeRecruit(houses[i])) {
                            return fail(source, indexed("houses", i, "recruits"),
                                        "house is not a finished barracks, or the unit pool is full");
                        }
                    }
                }
                if (auto failure = setUpMarket(file.houses[i], i, source, sim, world, houses[i])) {
                    return failure;
                }
                if (auto failure = setUpTerms(file.houses[i], i, source, sim, world, houses[i])) {
                    return failure;
                }
            }
            return std::nullopt;
        }

        // Lays the file's fields with their ages (World::placeField); a refused one is a mistake in the file.
        std::optional<Failure> placeFields(const data::ScenarioFile& file, const std::string& source,
                                           sim::World& world) {
            for (std::size_t i = 0; i < file.fields.size(); ++i) {
                const data::ScenarioFieldSetup& field = file.fields[i];
                const sim::FieldKind kind =
                    field.kind == data::ScenarioField::Wine ? sim::FieldKind::Wine : sim::FieldKind::Corn;
                if (!world.placeField({field.at.x, field.at.y}, kind, field.age, field.stubble)) {
                    return fail(source, indexed("fields", i, "at"),
                                "field refused (off the map, no stage for its age, or a locked tile)");
                }
            }
            return std::nullopt;
        }

        // The importer's warnings and rejections are mistakes in a scenario, never a quiet loss.
        std::optional<Failure> checkImport(const content::OriginalMapResult& imported,
                                           const data::ScenarioFile& file, const std::string& source) {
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
        std::optional<Failure> applyConditions(const data::ScenarioFile& file, const std::string& source,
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
                const data::ScenarioGroup& group = file.groups[i];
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

        // `orders` is a copy of the file's; a hand order needs a player with that hand, and a house plan
        // gets its type id.
        std::optional<Failure> resolveOrders(const data::ScenarioFile& file, const std::string& source,
                                             const content::SimData& sim,
                                             std::vector<data::ScenarioOrder>& orders) {
            for (std::size_t i = 0; i < orders.size(); ++i) {
                data::ScenarioOrder& order = orders[i];
                if (order.hand) {
                    if (*order.hand >= content::kMaxPlayers) {
                        return fail(source, indexed("orders", i, "hand"),
                                    "the hand must be below " + std::to_string(content::kMaxPlayers));
                    }
                    const bool known = std::ranges::any_of(
                        file.players, [&](const data::ScenarioPlayer& p) { return p.hand == *order.hand; });
                    if (!known) {
                        return fail(source, indexed("orders", i, "hand"),
                                    "no player has the hand " + std::to_string(*order.hand));
                    }
                }
                if (order.kind == data::ScenarioOrderKind::PlaceHousePlan) {
                    const data::HouseTypeDefinition* type = findHouse(sim, order.houseType);
                    if (type == nullptr) {
                        return fail(source, indexed("orders", i, "housePlan.type"),
                                    "unknown house type '" + order.houseType + "'");
                    }
                    order.houseTypeId = type->id;
                }
                if (order.kind == data::ScenarioOrderKind::SchoolEnqueue ||
                    order.kind == data::ScenarioOrderKind::EquipWarriors) {
                    const data::UnitTypeDefinition* type = findUnit(sim, order.unitType);
                    if (type == nullptr) {
                        return fail(source,
                                    indexed("orders", i,
                                            order.kind == data::ScenarioOrderKind::EquipWarriors
                                                ? "equip.type"
                                                : "schoolEnqueue.type"),
                                    "unknown unit type '" + order.unitType + "'");
                    }
                    order.unitTypeId = static_cast<std::uint8_t>(type->id);
                }
                if (order.kind == data::ScenarioOrderKind::SetHouseAccept) {
                    const auto id = sim.wares.idOfKey(order.fromWare);
                    if (!id) {
                        return fail(source, indexed("orders", i, "setHouseAccept.ware"),
                                    "unknown ware '" + order.fromWare + "'");
                    }
                    order.fromWareId = static_cast<std::uint8_t>(*id);
                }
                if (order.kind == data::ScenarioOrderKind::SetHouseTakeOut) {
                    const auto id = sim.wares.idOfKey(order.fromWare);
                    if (!id) {
                        return fail(source, indexed("orders", i, "setHouseTakeOut.ware"),
                                    "unknown ware '" + order.fromWare + "'");
                    }
                    order.fromWareId = static_cast<std::uint8_t>(*id);
                }
                if (order.kind == data::ScenarioOrderKind::SetWareDistribution) {
                    const auto& rows = sim.wareDistribution.rows;
                    const auto row = std::ranges::find_if(
                        rows, [&](const data::DistributionRow& r) { return r.ware == order.fromWare; });
                    const auto slots = row == rows.end()
                                           ? std::span<const data::DistributionSlot>{}
                                           : std::span<const data::DistributionSlot>{row->slots};
                    const auto slot = std::ranges::find_if(
                        slots, [&](const data::DistributionSlot& s) { return s.house == order.houseType; });
                    if (slot == slots.end()) {
                        return fail(source, indexed("orders", i, "setWareDistribution"),
                                    "no distribution for ware '" + order.fromWare + "' and house '" +
                                        order.houseType + "'");
                    }
                    order.row = static_cast<std::uint8_t>(row - rows.begin());
                    order.slot = static_cast<std::uint8_t>(slot - slots.begin());
                }
                if (order.kind == data::ScenarioOrderKind::SetMarketWares) {
                    for (const bool to : {false, true}) {
                        const std::string& key = to ? order.toWare : order.fromWare;
                        if (key.empty()) {
                            continue;
                        }
                        const auto id = sim.wares.idOfKey(key);
                        if (!id) {
                            return fail(
                                source,
                                indexed("orders", i, to ? "setMarketWares.to" : "setMarketWares.from"),
                                "unknown ware '" + key + "'");
                        }
                        (to ? order.toWareId : order.fromWareId) = static_cast<std::uint8_t>(*id);
                    }
                }
            }
            return std::nullopt;
        }

    }

    ScenarioLoadResult buildScenario(const data::ScenarioFile& file, const std::string& source,
                                     const content::SimData& sim, const content::ImportData& importData,
                                     const data::ScenarioPalette& palette) {
        ScenarioLoadResult result;
        data::MapFile mapFile;
        data::MissionScript script;
        std::optional<Failure> failure = buildMapFile(file, source, sim, importData, palette, mapFile);
        if (!failure) {
            failure = buildScript(file, source, sim, script);
        }
        std::vector<data::ScenarioExpect> expect = file.expect;
        if (!failure) {
            failure = resolveExpect(file, source, sim, expect);
        }
        std::vector<data::ScenarioOrder> orders = file.orders;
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

        if ((failure = applyConditions(file, source, sim, *imported.map))) {
            result.error = std::move(failure->text);
            return result;
        }

        content::PopulatedIds placed;
        sim::World world = buildWorld(*imported.map, sim, file.seed, &placed);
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
        if ((failure = placeFields(file, source, world))) {
            result.error = std::move(failure->text);
            return result;
        }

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
                          file.knownBug};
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
                                    const data::ScenarioPalette& palette, std::optional<std::uint64_t> seed) {
        data::ScenarioResult parsed = data::readScenario(path);
        if (!parsed.ok()) {
            ScenarioLoadResult result;
            result.error = parsed.error.toString();
            return result;
        }
        if (seed) {
            parsed.scenario.seed = *seed;
        }
        return buildScenario(parsed.scenario, path.string(), sim, importData, palette);
    }

    namespace {

        template <typename Id> std::optional<Id> idOf(const ScenarioIds& ids, const std::string& name) {
            const auto found = ids.find(name);
            if (found == ids.end() || !std::holds_alternative<Id>(found->second)) {
                return std::nullopt;
            }
            return std::get<Id>(found->second);
        }

        // The command for one order, or nothing when its group or target is gone (or is of the wrong kind).
        std::optional<sim::Command> commandFor(const sim::World& world, const data::ScenarioOrder& order,
                                               sim::EntityId<sim::Group> group, const ScenarioIds& ids) {
            switch (order.kind) {
            case data::ScenarioOrderKind::Walk: {
                sim::OrderGroupWalk walk{group, {order.walkTo.x, order.walkTo.y}, std::nullopt};
                if (order.facing) {
                    walk.direction = static_cast<sim::Direction>(*order.facing);
                }
                return walk;
            }
            case data::ScenarioOrderKind::Halt:
                return sim::OrderGroupHalt{group};
            case data::ScenarioOrderKind::Formation:
                return sim::OrderGroupFormation{group, order.turn, order.rows};
            case data::ScenarioOrderKind::Storm:
                return sim::OrderGroupStorm{group};
            case data::ScenarioOrderKind::Feed:
                return sim::OrderGroupFeed{group};
            case data::ScenarioOrderKind::AttackUnit: {
                const auto found = ids.find(order.target);
                if (found == ids.end()) {
                    return std::nullopt;
                }
                sim::EntityId<sim::Unit> target;
                if (const auto* unit = std::get_if<sim::EntityId<sim::Unit>>(&found->second)) {
                    target = *unit;
                } else if (const auto* other = std::get_if<sim::EntityId<sim::Group>>(&found->second)) {
                    // A group is attacked through its leader as of now, like a click on the group's flag.
                    const sim::Group* targetGroup = world.groups().get(*other);
                    if (targetGroup == nullptr || targetGroup->members.empty()) {
                        return std::nullopt;
                    }
                    target = targetGroup->members.front();
                } else {
                    return std::nullopt;
                }
                if (world.units().get(target) == nullptr) {
                    return std::nullopt;
                }
                return sim::OrderGroupAttackUnit{group, target};
            }
            case data::ScenarioOrderKind::AttackHouse: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::OrderGroupAttackHouse{group, *house};
            }
            default:
                break;
            }
            return std::nullopt;
        }

        // The command for a hand order, or nothing when its house (Repair, Demolish) is gone.
        std::optional<sim::Command> handCommandFor(const sim::World& world, const data::ScenarioOrder& order,
                                                   const ScenarioIds& ids) {
            const sim::TilePos tile{order.at.x, order.at.y};
            switch (order.kind) {
            case data::ScenarioOrderKind::PlaceHousePlan:
                return sim::PlaceHousePlan{order.houseTypeId, tile.x, tile.y};
            case data::ScenarioOrderKind::AddFieldPlan: {
                // ScenarioFieldKind is Road, Corn, Wine; PlanKind has House before them.
                const auto kind = static_cast<sim::PlanKind>(static_cast<int>(order.field) + 1);
                return sim::AddFieldPlan{kind, tile};
            }
            case data::ScenarioOrderKind::RemoveHousePlan:
                return sim::RemoveHousePlan{tile};
            case data::ScenarioOrderKind::RemoveFieldPlan:
                return sim::RemoveFieldPlan{tile};
            case data::ScenarioOrderKind::Repair: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetRepair{*house, order.on};
            }
            case data::ScenarioOrderKind::Demolish: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::DemolishHouse{*house};
            }
            case data::ScenarioOrderKind::SchoolEnqueue:
            case data::ScenarioOrderKind::SchoolRemove:
            case data::ScenarioOrderKind::SchoolMove: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                if (order.kind == data::ScenarioOrderKind::SchoolRemove) {
                    return sim::SchoolRemove{*house, order.slot, order.following};
                }
                if (order.kind == data::ScenarioOrderKind::SchoolMove) {
                    return sim::SchoolMove{*house, order.from, order.to};
                }
                // The wire value: 0 none, 1 slot 0, 2 slot 1.
                const auto moveTo = static_cast<std::uint8_t>(order.moveTo ? *order.moveTo + 1 : 0);
                return sim::SchoolEnqueue{*house, order.unitTypeId, order.count, moveTo};
            }
            case data::ScenarioOrderKind::EquipWarriors: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::EquipWarriors{*house, order.unitTypeId, order.count};
            }
            case data::ScenarioOrderKind::RallyPoint: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetRallyPoint{*house, tile};
            }
            case data::ScenarioOrderKind::SetMarketAmount: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetMarketAmount{*house, order.delta};
            }
            case data::ScenarioOrderKind::SetDeliveryMode: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                static_assert(static_cast<int>(sim::DeliveryMode::TakeOut) ==
                              static_cast<int>(data::ScenarioDeliveryMode::TakeOut));
                return sim::SetDeliveryMode{*house, static_cast<sim::DeliveryMode>(order.mode)};
            }
            case data::ScenarioOrderKind::SetHouseAccept: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetHouseAccept{*house, order.fromWareId, order.accept, order.all};
            }
            case data::ScenarioOrderKind::SetHouseTakeOut: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetHouseTakeOut{*house, order.fromWareId, order.allow, order.all};
            }
            case data::ScenarioOrderKind::SetRecruitAccept: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetBarracksRecruitAccept{*house, order.accept};
            }
            case data::ScenarioOrderKind::SetClosedForWorker: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetClosedForWorker{*house};
            }
            case data::ScenarioOrderKind::SetWoodcutterMode: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                static_assert(static_cast<int>(sim::WoodcutterMode::FellOnly) ==
                                  static_cast<int>(data::ScenarioWoodcutterMode::FellOnly) &&
                              static_cast<int>(sim::WoodcutterMode::PlantOnly) ==
                                  static_cast<int>(data::ScenarioWoodcutterMode::PlantOnly));
                return sim::SetWoodcutterMode{*house, static_cast<sim::WoodcutterMode>(order.woodcutterMode)};
            }
            case data::ScenarioOrderKind::SetWareDistribution:
                return sim::SetWareDistribution{order.row, order.slot, order.value};
            default:
                break;
            }
            return std::nullopt;
        }

        // SetMarketWares is one command per side, as two clicks in the panel: From first, so a swap of the
        // two wares ends with both set.
        void enqueueMarketWares(sim::World& world, const data::ScenarioOrder& order, const ScenarioIds& ids) {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return;
            }
            if (!order.fromWare.empty()) {
                world.enqueue(*order.hand,
                              sim::SetMarketWares{*house, sim::MarketSide::From, order.fromWareId});
            }
            if (!order.toWare.empty()) {
                world.enqueue(*order.hand, sim::SetMarketWares{*house, sim::MarketSide::To, order.toWareId});
            }
        }

    }

    void issueDueOrders(sim::World& world, std::span<const data::ScenarioOrder> orders,
                        const ScenarioIds& ids, std::size_t& cursor) {
        for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
            const data::ScenarioOrder& order = orders[cursor];
            if (order.tick < world.tickCount()) {
                continue;
            }
            if (order.hand && order.kind == data::ScenarioOrderKind::SetMarketWares) {
                enqueueMarketWares(world, order, ids);
                continue;
            }
            if (order.hand) {
                if (const auto command = handCommandFor(world, order, ids)) {
                    world.enqueue(*order.hand, *command);
                }
                continue;
            }
            const auto group = idOf<sim::EntityId<sim::Group>>(ids, order.group);
            const sim::Group* state = group ? world.groups().get(*group) : nullptr;
            if (state == nullptr) {
                continue; // the group is gone (an empty pool slot), like a click on nothing
            }
            if (const auto command = commandFor(world, order, *group, ids)) {
                world.enqueue(state->owner, *command);
            }
        }
    }

    std::size_t firstDueOrder(std::span<const data::ScenarioOrder> orders, std::uint32_t tickCount) noexcept {
        std::size_t index = 0;
        while (index < orders.size() && orders[index].tick < tickCount) {
            ++index;
        }
        return index;
    }

    ScenarioRun::ScenarioRun(Scenario& scenario)
        : m_scenario(scenario), m_cursor(firstDueOrder(scenario.orders, scenario.world.tickCount())) {
    }

    void ScenarioRun::advance(std::uint32_t ticks) {
        for (std::uint32_t i = 0; i < ticks; ++i) {
            issueDueOrders(m_scenario.world, m_scenario.orders, m_scenario.ids, m_cursor);
            m_scenario.world.tick();
        }
    }

}
