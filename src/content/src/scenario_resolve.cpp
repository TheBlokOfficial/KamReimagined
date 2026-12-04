#include "scenario_internal.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace kr::content {

    namespace {

        // Gives each ware its id from wares.json; an unknown key names `where`.
        std::optional<Failure> resolveWares(std::vector<ScenarioWareCount>& wares, const std::string& source,
                                            const content::SimData& sim, const std::string& where) {
            for (std::size_t i = 0; i < wares.size(); ++i) {
                const auto id = sim.wares.idOfKey(wares[i].ware);
                if (!id) {
                    return fail(source, where + "." + wares[i].ware, "unknown ware '" + wares[i].ware + "'");
                }
                wares[i].id = static_cast<std::uint8_t>(*id);
            }
            return std::nullopt;
        }

    }

    // `expect` is a copy of the file's; the house conditions get their ware ids, and every ware must be
    // one the house type holds in that place (a store holds any).
    std::optional<Failure> resolveExpect(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, std::vector<ScenarioExpect>& expect) {
        for (std::size_t i = 0; i < expect.size(); ++i) {
            ScenarioExpect& entry = expect[i];
            if (entry.subject == ScenarioSubjectKind::Tile && entry.tile.kind) {
                const auto kind = sim.terrainKinds.findByName(*entry.tile.kind);
                if (!kind) {
                    return fail(source, indexed("expect", i, "kind"),
                                "unknown terrain kind '" + *entry.tile.kind + "'");
                }
                entry.tile.kindId = *kind;
            }
            if (entry.subject == ScenarioSubjectKind::Tile && entry.tile.seenVertexKind) {
                const auto kind = sim.terrainKinds.findByName(*entry.tile.seenVertexKind);
                if (!kind) {
                    return fail(source, indexed("expect", i, "seenVertexKind"),
                                "unknown terrain kind '" + *entry.tile.seenVertexKind + "'");
                }
                entry.tile.seenVertexKindId = *kind;
            }
            if (entry.subject == ScenarioSubjectKind::Unit && entry.unit.carrying &&
                *entry.unit.carrying != "none") {
                const auto ware = sim.wares.idOfKey(*entry.unit.carrying);
                if (!ware) {
                    return fail(source, indexed("expect", i, "carrying"),
                                "unknown ware '" + *entry.unit.carrying + "'");
                }
                entry.unit.carryingId = static_cast<std::uint8_t>(*ware);
            }
            if (entry.subject == ScenarioSubjectKind::Hand) {
                for (const bool houses : {true, false}) {
                    const char* key = houses ? "statsHouses" : "statsUnits";
                    for (ScenarioStatCount& stat : houses ? entry.hand.houses : entry.hand.units) {
                        const data::HouseTypeDefinition* house = houses ? findHouse(sim, stat.type) : nullptr;
                        const data::UnitTypeDefinition* unit = houses ? nullptr : findUnit(sim, stat.type);
                        if (house == nullptr && unit == nullptr) {
                            return fail(source, indexed("expect", i, key) + "." + stat.type,
                                        std::string("unknown ") + (houses ? "house" : "unit") + " type '" +
                                            stat.type + "'");
                        }
                        stat.typeId = static_cast<std::uint8_t>(houses ? house - sim.houseTypes.types.data()
                                                                       : unit->id);
                    }
                }
                for (ScenarioUnlockedExpect& expected : entry.hand.unlocked) {
                    const data::HouseTypeDefinition* house = findHouse(sim, expected.type);
                    if (house == nullptr) {
                        return fail(source, indexed("expect", i, "houseUnlocked") + "." + expected.type,
                                    "unknown house type '" + expected.type + "'");
                    }
                    expected.typeId = static_cast<std::uint8_t>(house - sim.houseTypes.types.data());
                }
                continue;
            }
            if (entry.subject == ScenarioSubjectKind::Units || entry.subject == ScenarioSubjectKind::Groups) {
                const bool groups = entry.subject == ScenarioSubjectKind::Groups;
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
            if (entry.subject != ScenarioSubjectKind::House) {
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
                    if (auto failure = unitId((*entry.house.schoolQueue)[q], entry.house.schoolQueueIds[q],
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
            const auto house = std::ranges::find(file.houses, entry.id, &ScenarioHouse::id);
            const data::HouseTypeDefinition* type =
                house == file.houses.end() ? nullptr : findHouse(sim, house->type);
            if (type == nullptr) {
                continue; // the parser checked the id; an unknown type was reported with the houses
            }
            const bool store = type->accepts != data::HouseAccepts::None; // its stock, any ware
            const std::size_t typeIndex = static_cast<std::size_t>(type - sim.houseTypes.types.data());
            const data::HouseEconomy* economy =
                typeIndex < sim.houseEconomy.size() ? &sim.houseEconomy[typeIndex] : nullptr;
            const auto resolve = [&](std::string_view key, std::vector<ScenarioWareCount>& wares,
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
                for (const ScenarioWareCount& ware : wares) {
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
                std::vector<ScenarioWareCount>& wares = out ? entry.house.marketOut : entry.house.marketIn;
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

}
