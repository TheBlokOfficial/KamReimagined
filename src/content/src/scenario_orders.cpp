#include "scenario_internal.hpp"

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
        switch (order.kind) {
        case ScenarioOrderKind::Walk: {
            sim::OrderGroupWalk walk{group, {order.walkTo.x, order.walkTo.y}, std::nullopt};
            if (order.facing) {
                walk.direction = static_cast<sim::Direction>(*order.facing);
            }
            return walk;
        }
        case ScenarioOrderKind::Halt:
            return sim::OrderGroupHalt{group};
        case ScenarioOrderKind::Formation:
            return sim::OrderGroupFormation{group, order.turn, order.rows};
        case ScenarioOrderKind::Storm:
            return sim::OrderGroupStorm{group};
        case ScenarioOrderKind::Feed:
            return sim::OrderGroupFeed{group};
        case ScenarioOrderKind::AttackUnit: {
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
        case ScenarioOrderKind::AttackHouse: {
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
    std::optional<sim::Command> handCommandFor(const sim::World& world, const ScenarioOrder& order,
                                               const ScenarioIds& ids) {
        const sim::TilePos tile{order.at.x, order.at.y};
        switch (order.kind) {
        case ScenarioOrderKind::PlaceHousePlan:
            return sim::PlaceHousePlan{order.houseTypeId, tile.x, tile.y};
        case ScenarioOrderKind::AddFieldPlan: {
            // ScenarioFieldKind is Road, Corn, Wine; PlanKind has House before them.
            const auto kind = static_cast<sim::PlanKind>(static_cast<int>(order.field) + 1);
            return sim::AddFieldPlan{kind, tile};
        }
        case ScenarioOrderKind::RemoveHousePlan:
            return sim::RemoveHousePlan{tile};
        case ScenarioOrderKind::RemoveFieldPlan:
            return sim::RemoveFieldPlan{tile};
        case ScenarioOrderKind::Repair: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetRepair{*house, order.on};
        }
        case ScenarioOrderKind::Demolish: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::DemolishHouse{*house};
        }
        case ScenarioOrderKind::SchoolEnqueue:
        case ScenarioOrderKind::SchoolRemove:
        case ScenarioOrderKind::SchoolMove: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            if (order.kind == ScenarioOrderKind::SchoolRemove) {
                return sim::SchoolRemove{*house, order.slot, order.following};
            }
            if (order.kind == ScenarioOrderKind::SchoolMove) {
                return sim::SchoolMove{*house, order.from, order.to};
            }
            // The wire value: 0 none, 1 slot 0, 2 slot 1.
            const auto moveTo = static_cast<std::uint8_t>(order.moveTo ? *order.moveTo + 1 : 0);
            return sim::SchoolEnqueue{*house, order.unitTypeId, order.count, moveTo};
        }
        case ScenarioOrderKind::EquipWarriors: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::EquipWarriors{*house, order.unitTypeId, order.count};
        }
        case ScenarioOrderKind::RallyPoint: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetRallyPoint{*house, tile};
        }
        case ScenarioOrderKind::SetMarketAmount: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetMarketAmount{*house, order.delta};
        }
        case ScenarioOrderKind::SetDeliveryMode: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            static_assert(static_cast<int>(sim::DeliveryMode::TakeOut) ==
                          static_cast<int>(ScenarioDeliveryMode::TakeOut));
            return sim::SetDeliveryMode{*house, static_cast<sim::DeliveryMode>(order.mode)};
        }
        case ScenarioOrderKind::SetHouseAccept: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetHouseAccept{*house, order.fromWareId, order.accept, order.all};
        }
        case ScenarioOrderKind::SetHouseTakeOut: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetHouseTakeOut{*house, order.fromWareId, order.allow, order.all};
        }
        case ScenarioOrderKind::SetRecruitAccept: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetBarracksRecruitAccept{*house, order.accept};
        }
        case ScenarioOrderKind::SetClosedForWorker: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            return sim::SetClosedForWorker{*house};
        }
        case ScenarioOrderKind::SetWoodcutterMode: {
            const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
            if (!house || world.houses().get(*house) == nullptr) {
                return std::nullopt;
            }
            static_assert(static_cast<int>(sim::WoodcutterMode::FellOnly) ==
                              static_cast<int>(ScenarioWoodcutterMode::FellOnly) &&
                          static_cast<int>(sim::WoodcutterMode::PlantOnly) ==
                              static_cast<int>(ScenarioWoodcutterMode::PlantOnly));
            return sim::SetWoodcutterMode{*house, static_cast<sim::WoodcutterMode>(order.woodcutterMode)};
        }
        case ScenarioOrderKind::SetWareDistribution:
            return sim::SetWareDistribution{order.row, order.slot, order.value};
        default:
            break;
        }
        return std::nullopt;
    }

    // SetMarketWares is one command per side, as two clicks in the panel: From first, so a swap of the
    // two wares ends with both set.
    void enqueueMarketWares(sim::World& world, const ScenarioOrder& order, const ScenarioIds& ids) {
        const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
        if (!house || world.houses().get(*house) == nullptr) {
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
