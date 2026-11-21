#include "scenario_internal.hpp"
#include "scenario_order_table.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

namespace kr::content {

    // `orders` is a copy of the file's; a hand order needs a player with that hand, and a house plan
    // gets its type id.
    std::optional<Failure> resolveOrders(const ScenarioFile& file, const std::string& source,
                                         const content::SimData& sim, std::vector<ScenarioOrder>& orders) {
        for (std::size_t i = 0; i < orders.size(); ++i) {
            ScenarioOrder& order = orders[i];
            if (order.hand) {
                if (*order.hand >= content::kMaxPlayers) {
                    return fail(source, indexed("orders", i, "hand"),
                                "the hand must be below " + std::to_string(content::kMaxPlayers));
                }
                const bool known = std::ranges::any_of(
                    file.players, [&](const ScenarioPlayer& p) { return p.hand == *order.hand; });
                if (!known) {
                    return fail(source, indexed("orders", i, "hand"),
                                "no player has the hand " + std::to_string(*order.hand));
                }
            }
            if (order.kind == ScenarioOrderKind::PlaceHousePlan) {
                const data::HouseTypeDefinition* type = findHouse(sim, order.houseType);
                if (type == nullptr) {
                    return fail(source, indexed("orders", i, "housePlan.type"),
                                "unknown house type '" + order.houseType + "'");
                }
                order.houseTypeId = type->id;
            }
            if (order.kind == ScenarioOrderKind::SchoolEnqueue ||
                order.kind == ScenarioOrderKind::EquipWarriors) {
                const data::UnitTypeDefinition* type = findUnit(sim, order.unitType);
                if (type == nullptr) {
                    return fail(source,
                                indexed("orders", i,
                                        order.kind == ScenarioOrderKind::EquipWarriors
                                            ? "equip.type"
                                            : "schoolEnqueue.type"),
                                "unknown unit type '" + order.unitType + "'");
                }
                order.unitTypeId = static_cast<std::uint8_t>(type->id);
            }
            if (order.kind == ScenarioOrderKind::SetHouseAccept) {
                const auto id = sim.wares.idOfKey(order.fromWare);
                if (!id) {
                    return fail(source, indexed("orders", i, "setHouseAccept.ware"),
                                "unknown ware '" + order.fromWare + "'");
                }
                order.fromWareId = static_cast<std::uint8_t>(*id);
            }
            if (order.kind == ScenarioOrderKind::SetHouseTakeOut) {
                const auto id = sim.wares.idOfKey(order.fromWare);
                if (!id) {
                    return fail(source, indexed("orders", i, "setHouseTakeOut.ware"),
                                "unknown ware '" + order.fromWare + "'");
                }
                order.fromWareId = static_cast<std::uint8_t>(*id);
            }
            if (order.kind == ScenarioOrderKind::SetWareDistribution) {
                const auto& rows = sim.wareDistribution.rows;
                const auto row = std::ranges::find_if(
                    rows, [&](const data::DistributionRow& r) { return r.ware == order.fromWare; });
                const auto slots = row == rows.end() ? std::span<const data::DistributionSlot>{}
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
            if (order.kind == ScenarioOrderKind::SetMarketWares) {
                for (const bool to : {false, true}) {
                    const std::string& key = to ? order.toWare : order.fromWare;
                    if (key.empty()) {
                        continue;
                    }
                    const auto id = sim.wares.idOfKey(key);
                    if (!id) {
                        return fail(source,
                                    indexed("orders", i, to ? "setMarketWares.to" : "setMarketWares.from"),
                                    "unknown ware '" + key + "'");
                    }
                    (to ? order.toWareId : order.fromWareId) = static_cast<std::uint8_t>(*id);
                }
            }
        }
        return std::nullopt;
    }

    // The command for one order, or nothing when its group or target is gone (or is of the wrong kind).
    std::optional<sim::Command> commandFor(const sim::World& world, const ScenarioOrder& order,
                                           sim::EntityId<sim::Group> group, const ScenarioIds& ids) {
        return orderTable()[static_cast<std::size_t>(order.kind)].command(world, order, group, ids);
    }

    // SetMarketWares is one command per side, as two clicks in the panel: From first, so a swap of the
    // two wares ends with both set.
    void enqueueMarketWares(sim::World& world, const ScenarioOrder& order, const ScenarioIds& ids) {
        const auto house = liveHouse(world, ids, order.target);
        if (!house) {
            return;
        }
        if (!order.fromWare.empty()) {
            world.enqueue(*order.hand, sim::SetMarketWares{*house, sim::MarketSide::From, order.fromWareId});
        }
        if (!order.toWare.empty()) {
            world.enqueue(*order.hand, sim::SetMarketWares{*house, sim::MarketSide::To, order.toWareId});
        }
    }

}
