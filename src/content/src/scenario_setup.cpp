#include "scenario_internal.hpp"

#include <array>
#include <cstddef>

namespace kr::content {

    namespace {

        // Sets a placed market's trade, then its In and Out, as plain state: no exchange runs, unlike after
        // SetMarketAmount (economy-g5-market-panel.md §2).
        std::optional<Failure> setUpMarket(const ScenarioHouse& entry, std::size_t i,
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
                for (const ScenarioWareCount& ware : out ? entry.marketOut : entry.marketIn) {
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
        std::optional<Failure> setUpTerms(const ScenarioHouse& entry, std::size_t i,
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

    }

    // Puts the wares of the file's houses into the built ones: a store's stock, another house's input
    // slot or else its output slot; false from the world means the house has no slot for that ware. Sets
    // their beast ages too.
    std::optional<Failure> addHouseWares(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, sim::World& world,
                                         const std::vector<sim::EntityId<sim::House>>& houses) {
        for (std::size_t i = 0; i < file.houses.size(); ++i) {
            const data::HouseTypeDefinition* type = findHouse(sim, file.houses[i].type);
            const bool store = type != nullptr && type->accepts == data::HouseAccepts::Any;
            const bool barracks = type != nullptr && type->accepts == data::HouseAccepts::Arms;
            for (const ScenarioWareCount& ware : file.houses[i].wares) {
                const auto id = sim.wares.idOfKey(ware.ware);
                if (!id) {
                    return fail(source, indexed("houses", i, "wares") + "." + ware.ware,
                                "unknown ware '" + ware.ware + "'");
                }
                const bool added = store || barracks ? world.addStoreWares(houses[i], *id, ware.count)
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

    // Moves the units with an `insideHouse` into their houses (World::placeInside); a refusal is a mistake
    // in the file. The parser has checked that each id names a house.
    std::optional<Failure> placeUnitsInside(const ScenarioFile& file, const std::string& source,
                                            sim::World& world,
                                            const std::vector<sim::EntityId<sim::House>>& houses,
                                            const std::vector<sim::EntityId<sim::Unit>>& units) {
        for (std::size_t i = 0; i < file.units.size(); ++i) {
            if (file.units[i].insideHouse.empty()) {
                continue;
            }
            const auto house = std::ranges::find(file.houses, file.units[i].insideHouse, &ScenarioHouse::id);
            if (house == file.houses.end() ||
                !world.placeInside(units[i], houses[static_cast<std::size_t>(house - file.houses.begin())])) {
                return fail(source, indexed("units", i, "insideHouse"),
                            "not a free serf, or not a finished house of the unit's owner");
            }
        }
        return std::nullopt;
    }

    // Lays the file's fields with their ages (World::placeField); a refused one is a mistake in the file.
    std::optional<Failure> placeFields(const ScenarioFile& file, const std::string& source,
                                       sim::World& world) {
        for (std::size_t i = 0; i < file.fields.size(); ++i) {
            const ScenarioFieldSetup& field = file.fields[i];
            const sim::FieldKind kind =
                field.kind == ScenarioField::Wine ? sim::FieldKind::Wine : sim::FieldKind::Corn;
            if (!world.placeField({field.at.x, field.at.y}, kind, field.age, field.stubble)) {
                return fail(source, indexed("fields", i, "at"),
                            "field refused (off the map, no stage for its age, or a locked tile)");
            }
        }
        return std::nullopt;
    }

}
