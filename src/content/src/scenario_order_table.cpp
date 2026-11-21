#include "scenario_order_table.hpp"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <variant>

namespace kr::content {

    namespace {

        using data::JsonValue;
        using scenario_parse::IdKind;
        using scenario_parse::kFacingNames;
        using scenario_parse::memberPath;
        using scenario_parse::Parser;
        using Cmd = std::optional<sim::Command>;
        using GroupId = sim::EntityId<sim::Group>;
        using Keys = std::initializer_list<std::string_view>;

        // Parse helpers: the body is an object that names its house, optionally with more keys.

        bool houseBody(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order,
                       Keys allowed) {
            return p.isObject(body, path) && p.keys(body, path, allowed) &&
                   p.stringMember(body, "house", path, order.target) &&
                   p.checkId(body.find("house"), memberPath(path, "house"), order.target, {IdKind::House});
        }

        bool requiredBool(Parser& p, const JsonValue& body, std::string_view key, const std::string& path,
                          bool& out) {
            JsonValue member;
            return p.required(body, key, path, member) &&
                   data::json_fields::readBool(member, memberPath(path, key), out, p.m_error);
        }

        bool requiredPoint(Parser& p, const JsonValue& body, const std::string& path, ScenarioPoint& out) {
            JsonValue member;
            return p.required(body, "at", path, member) && p.point(member, memberPath(path, "at"), out);
        }

        template <typename Enum, std::size_t N>
        bool modeBody(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order,
                      const std::array<std::string_view, N>& names, Enum& out) {
            JsonValue mode;
            return houseBody(p, body, path, order, {"house", "mode"}) &&
                   p.required(body, "mode", path, mode) &&
                   data::json_fields::readName(mode, memberPath(path, "mode"), names, out, p.m_error);
        }

        bool parseWalk(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            return p.point(body, path, order.walkTo);
        }

        // Halt, Storm and Feed: `true`, the order has no other content.
        bool parseFlag(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder&) {
            bool flag = false;
            if (!data::json_fields::readBool(body, path, flag, p.m_error)) {
                return false;
            }
            return flag || p.fail(body, path, "must be true; leave the order out instead");
        }

        bool parseFormation(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            if (!p.isObject(body, path) || !p.keys(body, path, {"turn", "rows"})) {
                return false;
            }
            if (const JsonValue turn = body.find("turn");
                turn.valid() &&
                !p.integer(turn, memberPath(path, "turn"), order.turn, std::int8_t{-127}, std::int8_t{127})) {
                return false;
            }
            if (const JsonValue rows = body.find("rows");
                rows.valid() && !p.integer(rows, memberPath(path, "rows"), order.rows, std::int16_t{-32767},
                                           std::int16_t{32767})) {
                return false;
            }
            return true;
        }

        bool targetBody(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order,
                        std::initializer_list<IdKind> allowed) {
            std::string_view target;
            if (!data::json_fields::readString(body, path, target, p.m_error)) {
                return false;
            }
            order.target = std::string(target);
            return p.checkId(body, path, order.target, allowed);
        }

        bool parseAttackUnit(Parser& p, const JsonValue& body, const std::string& path,
                             ScenarioOrder& order) {
            return targetBody(p, body, path, order, {IdKind::Unit, IdKind::Group});
        }

        bool parseAttackHouse(Parser& p, const JsonValue& body, const std::string& path,
                              ScenarioOrder& order) {
            return targetBody(p, body, path, order, {IdKind::House});
        }

        bool parseHousePlan(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            return p.isObject(body, path) && p.keys(body, path, {"type", "at"}) &&
                   p.stringMember(body, "type", path, order.houseType) &&
                   requiredPoint(p, body, path, order.at);
        }

        bool parseFieldPlan(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            static constexpr std::array<std::string_view, 3> kFieldNames{"road", "corn", "wine"};
            JsonValue kind;
            return p.isObject(body, path) && p.keys(body, path, {"kind", "at"}) &&
                   p.required(body, "kind", path, kind) &&
                   data::json_fields::readName(kind, memberPath(path, "kind"), kFieldNames, order.field,
                                               p.m_error) &&
                   requiredPoint(p, body, path, order.at);
        }

        bool parsePlanRemoval(Parser& p, const JsonValue& body, const std::string& path,
                              ScenarioOrder& order) {
            return p.isObject(body, path) && p.keys(body, path, {"at"}) &&
                   requiredPoint(p, body, path, order.at);
        }

        bool parseRepair(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house", "on"}) &&
                   requiredBool(p, body, "on", path, order.on);
        }

        bool parseHouseOnly(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house"});
        }

        bool parseSchoolEnqueue(Parser& p, const JsonValue& body, const std::string& path,
                                ScenarioOrder& order) {
            if (!houseBody(p, body, path, order, {"house", "type", "count", "moveTo"}) ||
                !p.stringMember(body, "type", path, order.unitType) ||
                !p.integerMember(body, "count", path, order.count, std::uint8_t{1}, std::uint8_t{6}) ||
                !p.optionalInteger(body, "moveTo", path, order.moveTo, std::uint8_t{0}, std::uint8_t{1})) {
                return false;
            }
            return !(order.moveTo && order.count != 1) ||
                   p.fail(body.find("moveTo"), memberPath(path, "moveTo"), "needs count 1");
        }

        bool parseSchoolRemove(Parser& p, const JsonValue& body, const std::string& path,
                               ScenarioOrder& order) {
            JsonValue slot;
            if (!houseBody(p, body, path, order, {"house", "slot", "following"}) ||
                !p.required(body, "slot", path, slot) ||
                !p.integer(slot, memberPath(path, "slot"), order.slot, std::uint8_t{0}, std::uint8_t{5})) {
                return false;
            }
            const JsonValue flag = body.find("following");
            return !flag.valid() || data::json_fields::readBool(flag, memberPath(path, "following"),
                                                                order.following, p.m_error);
        }

        bool parseSchoolMove(Parser& p, const JsonValue& body, const std::string& path,
                             ScenarioOrder& order) {
            JsonValue from;
            JsonValue to;
            if (!houseBody(p, body, path, order, {"house", "from", "to"}) ||
                !p.required(body, "from", path, from) ||
                !p.integer(from, memberPath(path, "from"), order.from, std::uint8_t{1}, std::uint8_t{5}) ||
                !p.required(body, "to", path, to) ||
                !p.integer(to, memberPath(path, "to"), order.to, std::uint8_t{0}, std::uint8_t{4})) {
                return false;
            }
            return order.to < order.from || p.fail(to, memberPath(path, "to"), "must be below from");
        }

        bool parseEquip(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house", "type", "count"}) &&
                   p.stringMember(body, "type", path, order.unitType) &&
                   p.integerMember(body, "count", path, order.count, std::uint8_t{1}, std::uint8_t{100});
        }

        bool parseRallyPoint(Parser& p, const JsonValue& body, const std::string& path,
                             ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house", "at"}) && requiredPoint(p, body, path, order.at);
        }

        bool parseMarketWares(Parser& p, const JsonValue& body, const std::string& path,
                              ScenarioOrder& order) {
            std::optional<std::string> from;
            std::optional<std::string> to;
            if (!houseBody(p, body, path, order, {"house", "from", "to"}) ||
                !p.optionalString(body, "from", path, from) || !p.optionalString(body, "to", path, to)) {
                return false;
            }
            if (!from && !to) {
                return p.fail(body, path, "needs from, to or both");
            }
            if (from && to && *from == *to) {
                return p.fail(body.find("to"), memberPath(path, "to"), "must differ from from");
            }
            order.fromWare = from.value_or("");
            order.toWare = to.value_or("");
            return true;
        }

        bool parseMarketAmount(Parser& p, const JsonValue& body, const std::string& path,
                               ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house", "delta"}) &&
                   p.integerMember(body, "delta", path, order.delta, std::int16_t{-999}, std::int16_t{999});
        }

        bool parseDeliveryMode(Parser& p, const JsonValue& body, const std::string& path,
                               ScenarioOrder& order) {
            static constexpr std::array<std::string_view, 3> kModeNames{"delivery", "closed", "takeOut"};
            return modeBody(p, body, path, order, kModeNames, order.mode);
        }

        bool parseWoodcutterMode(Parser& p, const JsonValue& body, const std::string& path,
                                 ScenarioOrder& order) {
            static constexpr std::array<std::string_view, 3> kModeNames{"plantAndFell", "fellOnly",
                                                                        "plantOnly"};
            return modeBody(p, body, path, order, kModeNames, order.woodcutterMode);
        }

        // SetHouseAccept and SetHouseTakeOut: a ware with a flag, for one ware or all (`all`).
        bool wareFlagBody(Parser& p, const JsonValue& body, const std::string& path, ScenarioOrder& order,
                          Keys allowed, std::string_view flagKey, bool& flag) {
            std::optional<bool> all;
            if (!houseBody(p, body, path, order, allowed) ||
                !p.stringMember(body, "ware", path, order.fromWare) ||
                !requiredBool(p, body, flagKey, path, flag) || !p.optionalBool(body, "all", path, all)) {
                return false;
            }
            order.all = all.value_or(false);
            return true;
        }

        bool parseHouseAccept(Parser& p, const JsonValue& body, const std::string& path,
                              ScenarioOrder& order) {
            return wareFlagBody(p, body, path, order, {"house", "ware", "accept", "all"}, "accept",
                                order.accept);
        }

        bool parseHouseTakeOut(Parser& p, const JsonValue& body, const std::string& path,
                               ScenarioOrder& order) {
            return wareFlagBody(p, body, path, order, {"house", "ware", "allow", "all"}, "allow",
                                order.allow);
        }

        bool parseRecruitAccept(Parser& p, const JsonValue& body, const std::string& path,
                                ScenarioOrder& order) {
            return houseBody(p, body, path, order, {"house", "accept"}) &&
                   requiredBool(p, body, "accept", path, order.accept);
        }

        bool parseWareDistribution(Parser& p, const JsonValue& body, const std::string& path,
                                   ScenarioOrder& order) {
            return p.isObject(body, path) && p.keys(body, path, {"ware", "house", "value"}) &&
                   p.stringMember(body, "ware", path, order.fromWare) &&
                   p.stringMember(body, "house", path, order.houseType) &&
                   p.integerMember(body, "value", path, order.value, std::uint8_t{0}, std::uint8_t{255});
        }

        // Command functions. A house order is dropped when its house is gone.

        template <typename Make>
        Cmd withHouse(const sim::World& world, const ScenarioOrder& order, const ScenarioIds& ids,
                      Make&& make) {
            const auto house = liveHouse(world, ids, order.target);
            return house ? Cmd{make(*house)} : std::nullopt;
        }

        Cmd walkCommand(const sim::World&, const ScenarioOrder& order, GroupId group, const ScenarioIds&) {
            sim::OrderGroupWalk walk{group, {order.walkTo.x, order.walkTo.y}, std::nullopt};
            if (order.facing) {
                walk.direction = static_cast<sim::Direction>(*order.facing);
            }
            return walk;
        }

        Cmd haltCommand(const sim::World&, const ScenarioOrder&, GroupId group, const ScenarioIds&) {
            return sim::OrderGroupHalt{group};
        }

        Cmd formationCommand(const sim::World&, const ScenarioOrder& order, GroupId group,
                             const ScenarioIds&) {
            return sim::OrderGroupFormation{group, order.turn, order.rows};
        }

        Cmd attackUnitCommand(const sim::World& world, const ScenarioOrder& order, GroupId group,
                              const ScenarioIds& ids) {
            const auto found = ids.find(order.target);
            if (found == ids.end()) {
                return std::nullopt;
            }
            sim::EntityId<sim::Unit> target;
            if (const auto* unit = std::get_if<sim::EntityId<sim::Unit>>(&found->second)) {
                target = *unit;
            } else if (const auto* other = std::get_if<GroupId>(&found->second)) {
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

        Cmd attackHouseCommand(const sim::World& world, const ScenarioOrder& order, GroupId group,
                               const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::OrderGroupAttackHouse{group, house};
            });
        }

        Cmd stormCommand(const sim::World&, const ScenarioOrder&, GroupId group, const ScenarioIds&) {
            return sim::OrderGroupStorm{group};
        }

        Cmd feedCommand(const sim::World&, const ScenarioOrder&, GroupId group, const ScenarioIds&) {
            return sim::OrderGroupFeed{group};
        }

        Cmd housePlanCommand(const sim::World&, const ScenarioOrder& order, GroupId, const ScenarioIds&) {
            return sim::PlaceHousePlan{order.houseTypeId, order.at.x, order.at.y};
        }

        Cmd fieldPlanCommand(const sim::World&, const ScenarioOrder& order, GroupId, const ScenarioIds&) {
            // ScenarioFieldKind is Road, Corn, Wine; PlanKind has House before them.
            const auto kind = static_cast<sim::PlanKind>(static_cast<int>(order.field) + 1);
            return sim::AddFieldPlan{kind, sim::TilePos{order.at.x, order.at.y}};
        }

        Cmd removeHousePlanCommand(const sim::World&, const ScenarioOrder& order, GroupId,
                                   const ScenarioIds&) {
            return sim::RemoveHousePlan{sim::TilePos{order.at.x, order.at.y}};
        }

        Cmd removeFieldPlanCommand(const sim::World&, const ScenarioOrder& order, GroupId,
                                   const ScenarioIds&) {
            return sim::RemoveFieldPlan{sim::TilePos{order.at.x, order.at.y}};
        }

        Cmd repairCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                          const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetRepair{house, order.on};
            });
        }

        Cmd demolishCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                            const ScenarioIds& ids) {
            return withHouse(world, order, ids,
                             [&](sim::EntityId<sim::House> house) { return sim::DemolishHouse{house}; });
        }

        Cmd schoolEnqueueCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                 const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                // The wire value: 0 none, 1 slot 0, 2 slot 1.
                const auto moveTo = static_cast<std::uint8_t>(order.moveTo ? *order.moveTo + 1 : 0);
                return sim::SchoolEnqueue{house, order.unitTypeId, order.count, moveTo};
            });
        }

        Cmd schoolRemoveCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SchoolRemove{house, order.slot, order.following};
            });
        }

        Cmd schoolMoveCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                              const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SchoolMove{house, order.from, order.to};
            });
        }

        Cmd equipCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                         const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::EquipWarriors{house, order.unitTypeId, order.count};
            });
        }

        Cmd rallyPointCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                              const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetRallyPoint{house, sim::TilePos{order.at.x, order.at.y}};
            });
        }

        // SetMarketWares is one command per side, so enqueueMarketWares issues it; no single command.
        Cmd noCommand(const sim::World&, const ScenarioOrder&, GroupId, const ScenarioIds&) {
            return std::nullopt;
        }

        Cmd marketAmountCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetMarketAmount{house, order.delta};
            });
        }

        Cmd deliveryModeCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                const ScenarioIds& ids) {
            static_assert(static_cast<int>(sim::DeliveryMode::TakeOut) ==
                          static_cast<int>(ScenarioDeliveryMode::TakeOut));
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetDeliveryMode{house, static_cast<sim::DeliveryMode>(order.mode)};
            });
        }

        Cmd houseAcceptCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                               const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetHouseAccept{house, order.fromWareId, order.accept, order.all};
            });
        }

        Cmd recruitAcceptCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                 const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetBarracksRecruitAccept{house, order.accept};
            });
        }

        Cmd wareDistributionCommand(const sim::World&, const ScenarioOrder& order, GroupId,
                                    const ScenarioIds&) {
            return sim::SetWareDistribution{order.row, order.slot, order.value};
        }

        Cmd closedForWorkerCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                   const ScenarioIds& ids) {
            return withHouse(world, order, ids,
                             [&](sim::EntityId<sim::House> house) { return sim::SetClosedForWorker{house}; });
        }

        Cmd houseTakeOutCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                const ScenarioIds& ids) {
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetHouseTakeOut{house, order.fromWareId, order.allow, order.all};
            });
        }

        Cmd woodcutterModeCommand(const sim::World& world, const ScenarioOrder& order, GroupId,
                                  const ScenarioIds& ids) {
            static_assert(static_cast<int>(sim::WoodcutterMode::FellOnly) ==
                              static_cast<int>(ScenarioWoodcutterMode::FellOnly) &&
                          static_cast<int>(sim::WoodcutterMode::PlantOnly) ==
                              static_cast<int>(ScenarioWoodcutterMode::PlantOnly));
            return withHouse(world, order, ids, [&](sim::EntityId<sim::House> house) {
                return sim::SetWoodcutterMode{house, static_cast<sim::WoodcutterMode>(order.woodcutterMode)};
            });
        }

        using Kind = ScenarioOrderKind;

        // In ScenarioOrderKind order: the kind is the index. Messages list the keys in this order.
        constexpr std::array<OrderDescriptor, 27> kOrders{{
            {"walk", Kind::Walk, false, parseWalk, walkCommand},
            {"halt", Kind::Halt, false, parseFlag, haltCommand},
            {"formation", Kind::Formation, false, parseFormation, formationCommand},
            {"attackUnit", Kind::AttackUnit, false, parseAttackUnit, attackUnitCommand},
            {"attackHouse", Kind::AttackHouse, false, parseAttackHouse, attackHouseCommand},
            {"storm", Kind::Storm, false, parseFlag, stormCommand},
            {"feed", Kind::Feed, false, parseFlag, feedCommand},
            {"housePlan", Kind::PlaceHousePlan, true, parseHousePlan, housePlanCommand},
            {"fieldPlan", Kind::AddFieldPlan, true, parseFieldPlan, fieldPlanCommand},
            {"removeHousePlan", Kind::RemoveHousePlan, true, parsePlanRemoval, removeHousePlanCommand},
            {"removeFieldPlan", Kind::RemoveFieldPlan, true, parsePlanRemoval, removeFieldPlanCommand},
            {"repair", Kind::Repair, true, parseRepair, repairCommand},
            {"demolish", Kind::Demolish, true, parseHouseOnly, demolishCommand},
            {"schoolEnqueue", Kind::SchoolEnqueue, true, parseSchoolEnqueue, schoolEnqueueCommand},
            {"schoolRemove", Kind::SchoolRemove, true, parseSchoolRemove, schoolRemoveCommand},
            {"schoolMove", Kind::SchoolMove, true, parseSchoolMove, schoolMoveCommand},
            {"equip", Kind::EquipWarriors, true, parseEquip, equipCommand},
            {"rallyPoint", Kind::RallyPoint, true, parseRallyPoint, rallyPointCommand},
            {"setMarketWares", Kind::SetMarketWares, true, parseMarketWares, noCommand},
            {"setMarketAmount", Kind::SetMarketAmount, true, parseMarketAmount, marketAmountCommand},
            {"setDeliveryMode", Kind::SetDeliveryMode, true, parseDeliveryMode, deliveryModeCommand},
            {"setHouseAccept", Kind::SetHouseAccept, true, parseHouseAccept, houseAcceptCommand},
            {"setRecruitAccept", Kind::SetRecruitAccept, true, parseRecruitAccept, recruitAcceptCommand},
            {"setWareDistribution", Kind::SetWareDistribution, true, parseWareDistribution,
             wareDistributionCommand},
            {"setClosedForWorker", Kind::SetClosedForWorker, true, parseHouseOnly, closedForWorkerCommand},
            {"setHouseTakeOut", Kind::SetHouseTakeOut, true, parseHouseTakeOut, houseTakeOutCommand},
            {"setWoodcutterMode", Kind::SetWoodcutterMode, true, parseWoodcutterMode, woodcutterModeCommand},
        }};

        constexpr bool kindsAreIndices() {
            for (std::size_t i = 0; i < kOrders.size(); ++i) {
                if (static_cast<std::size_t>(kOrders[i].kind) != i) {
                    return false;
                }
            }
            return true;
        }

        static_assert(kindsAreIndices() &&
                      kOrders.size() == static_cast<std::size_t>(Kind::SetWoodcutterMode) + 1);

    }

    std::span<const OrderDescriptor> orderTable() {
        return kOrders;
    }

}
