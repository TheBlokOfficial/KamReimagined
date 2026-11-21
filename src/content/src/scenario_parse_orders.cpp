#include "scenario_parse_internal.hpp"

#include <limits>

namespace kr::content::scenario_parse {

    bool Parser::readOrder(const JsonValue& value, const std::string& path) {
        static constexpr std::array<std::string_view, 27> kKindKeys{"walk",
                                                                    "halt",
                                                                    "formation",
                                                                    "attackUnit",
                                                                    "attackHouse",
                                                                    "storm",
                                                                    "feed",
                                                                    "housePlan",
                                                                    "fieldPlan",
                                                                    "removeHousePlan",
                                                                    "removeFieldPlan",
                                                                    "repair",
                                                                    "demolish",
                                                                    "schoolEnqueue",
                                                                    "schoolRemove",
                                                                    "schoolMove",
                                                                    "equip",
                                                                    "rallyPoint",
                                                                    "setMarketWares",
                                                                    "setMarketAmount",
                                                                    "setDeliveryMode",
                                                                    "setHouseAccept",
                                                                    "setRecruitAccept",
                                                                    "setWareDistribution",
                                                                    "setClosedForWorker",
                                                                    "setHouseTakeOut",
                                                                    "setWoodcutterMode"};
        static constexpr std::size_t kFirstHandKind = 7;
        static constexpr std::array<std::string_view, 3> kFieldNames{"road", "corn", "wine"};
        if (!isObject(value, path) || !keys(value, path,
                                            {"tick",
                                             "group",
                                             "hand",
                                             "facing",
                                             "walk",
                                             "halt",
                                             "formation",
                                             "attackUnit",
                                             "attackHouse",
                                             "storm",
                                             "feed",
                                             "housePlan",
                                             "fieldPlan",
                                             "removeHousePlan",
                                             "removeFieldPlan",
                                             "repair",
                                             "demolish",
                                             "schoolEnqueue",
                                             "schoolRemove",
                                             "schoolMove",
                                             "equip",
                                             "rallyPoint",
                                             "setMarketWares",
                                             "setMarketAmount",
                                             "setDeliveryMode",
                                             "setHouseAccept",
                                             "setRecruitAccept",
                                             "setWareDistribution",
                                             "setClosedForWorker",
                                             "setHouseTakeOut",
                                             "setWoodcutterMode"})) {
            return false;
        }
        ScenarioOrder order;
        const JsonValue groupValue = value.find("group");
        const JsonValue handValue = value.find("hand");
        if (groupValue.valid() == handValue.valid()) {
            return fail(value, path,
                        std::string("needs exactly one of group, hand (found ") +
                            (groupValue.valid() ? "both" : "neither") + ")");
        }
        if (!integerMember(value, "tick", path, order.tick)) {
            return false;
        }
        if (groupValue.valid()) {
            if (!stringMember(value, "group", path, order.group) ||
                !checkId(groupValue, memberPath(path, "group"), order.group, {IdKind::Group})) {
                return false;
            }
        } else if (!optionalInteger(value, "hand", path, order.hand, std::uint8_t{0}, std::uint8_t{255})) {
            return false;
        }
        if (!m_file.orders.empty() && order.tick < m_file.orders.back().tick) {
            return fail(value.find("tick"), memberPath(path, "tick"),
                        "ticks must not decrease (the previous order is at tick " +
                            std::to_string(m_file.orders.back().tick) + ")");
        }
        std::size_t kindIndex = kKindKeys.size();
        std::size_t kindCount = 0;
        for (std::size_t i = 0; i < kKindKeys.size(); ++i) {
            if (value.find(kKindKeys[i]).valid()) {
                kindIndex = i;
                ++kindCount;
            }
        }
        if (kindCount != 1) {
            return fail(value, path,
                        "needs exactly one of walk, halt, formation, attackUnit, attackHouse, storm, "
                        "feed, housePlan, "
                        "fieldPlan, removeHousePlan, removeFieldPlan, repair, demolish, schoolEnqueue, "
                        "schoolRemove, schoolMove, equip, rallyPoint, setMarketWares, setMarketAmount, "
                        "setDeliveryMode, setHouseAccept, setRecruitAccept, setWareDistribution, "
                        "setClosedForWorker, setHouseTakeOut, setWoodcutterMode (found " +
                            std::to_string(kindCount) + ")");
        }
        const JsonValue body = value.find(kKindKeys[kindIndex]);
        const std::string bodyPath = memberPath(path, kKindKeys[kindIndex]);
        if ((kindIndex >= kFirstHandKind) != handValue.valid()) {
            return fail(body, bodyPath,
                        kindIndex >= kFirstHandKind ? "a plan order is given with hand, not group"
                                                    : "a group order is given with group, not hand");
        }
        order.kind = static_cast<ScenarioOrderKind>(kindIndex);
        if (const JsonValue facing = value.find("facing"); facing.valid()) {
            UnitDirection direction = UnitDirection::N;
            if (order.kind != ScenarioOrderKind::Walk) {
                return fail(facing, memberPath(path, "facing"), "only a walk order has a facing");
            }
            if (!readName(facing, memberPath(path, "facing"), kFacingNames, direction, m_error)) {
                return false;
            }
            order.facing = direction;
        }
        switch (order.kind) {
        case ScenarioOrderKind::Walk:
            if (!point(body, bodyPath, order.walkTo)) {
                return false;
            }
            break;
        case ScenarioOrderKind::Halt:
        case ScenarioOrderKind::Storm:
        case ScenarioOrderKind::Feed: {
            bool flag = false;
            if (!readBool(body, bodyPath, flag, m_error)) {
                return false;
            }
            if (!flag) {
                return fail(body, bodyPath, "must be true; leave the order out instead");
            }
            break;
        }
        case ScenarioOrderKind::Formation:
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"turn", "rows"})) {
                return false;
            }
            if (const JsonValue turn = body.find("turn");
                turn.valid() && !integer(turn, memberPath(bodyPath, "turn"), order.turn, std::int8_t{-127},
                                         std::int8_t{127})) {
                return false;
            }
            if (const JsonValue rows = body.find("rows");
                rows.valid() && !integer(rows, memberPath(bodyPath, "rows"), order.rows, std::int16_t{-32767},
                                         std::int16_t{32767})) {
                return false;
            }
            break;
        case ScenarioOrderKind::AttackUnit:
        case ScenarioOrderKind::AttackHouse: {
            std::string_view target;
            const bool house = order.kind == ScenarioOrderKind::AttackHouse;
            if (!readString(body, bodyPath, target, m_error)) {
                return false;
            }
            order.target = std::string(target);
            if (!checkId(body, bodyPath, order.target,
                         house ? std::initializer_list<IdKind>{IdKind::House}
                               : std::initializer_list<IdKind>{IdKind::Unit, IdKind::Group})) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::PlaceHousePlan:
        case ScenarioOrderKind::AddFieldPlan:
        case ScenarioOrderKind::RemoveHousePlan:
        case ScenarioOrderKind::RemoveFieldPlan:
        case ScenarioOrderKind::Repair:
        case ScenarioOrderKind::Demolish: {
            if (!isObject(body, bodyPath)) {
                return false;
            }
            JsonValue member;
            if (order.kind == ScenarioOrderKind::Repair || order.kind == ScenarioOrderKind::Demolish) {
                const bool repair = order.kind == ScenarioOrderKind::Repair;
                if (!keys(body, bodyPath,
                          repair ? std::initializer_list<std::string_view>{"house", "on"}
                                 : std::initializer_list<std::string_view>{"house"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House})) {
                    return false;
                }
                if (repair && (!required(body, "on", bodyPath, member) ||
                               !readBool(member, memberPath(bodyPath, "on"), order.on, m_error))) {
                    return false;
                }
                break;
            }
            const bool house = order.kind == ScenarioOrderKind::PlaceHousePlan;
            const bool field = order.kind == ScenarioOrderKind::AddFieldPlan;
            if (!keys(body, bodyPath,
                      house   ? std::initializer_list<std::string_view>{"type", "at"}
                      : field ? std::initializer_list<std::string_view>{"kind", "at"}
                              : std::initializer_list<std::string_view>{"at"})) {
                return false;
            }
            if (house && !stringMember(body, "type", bodyPath, order.houseType)) {
                return false;
            }
            if (field &&
                (!required(body, "kind", bodyPath, member) ||
                 !readName(member, memberPath(bodyPath, "kind"), kFieldNames, order.field, m_error))) {
                return false;
            }
            if (!required(body, "at", bodyPath, member) ||
                !point(member, memberPath(bodyPath, "at"), order.at)) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SchoolEnqueue:
        case ScenarioOrderKind::SchoolRemove:
        case ScenarioOrderKind::SchoolMove: {
            const bool enqueue = order.kind == ScenarioOrderKind::SchoolEnqueue;
            const bool remove = order.kind == ScenarioOrderKind::SchoolRemove;
            if (!isObject(body, bodyPath) ||
                !keys(body, bodyPath,
                      enqueue  ? std::initializer_list<std::string_view>{"house", "type", "count", "moveTo"}
                      : remove ? std::initializer_list<std::string_view>{"house", "slot", "following"}
                               : std::initializer_list<std::string_view>{"house", "from", "to"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House})) {
                return false;
            }
            if (enqueue) {
                if (!stringMember(body, "type", bodyPath, order.unitType) ||
                    !integerMember(body, "count", bodyPath, order.count, std::uint8_t{1}, std::uint8_t{6}) ||
                    !optionalInteger(body, "moveTo", bodyPath, order.moveTo, std::uint8_t{0},
                                     std::uint8_t{1})) {
                    return false;
                }
                if (order.moveTo && order.count != 1) {
                    return fail(body.find("moveTo"), memberPath(bodyPath, "moveTo"), "needs count 1");
                }
            } else if (remove) {
                JsonValue member;
                if (!required(body, "slot", bodyPath, member) ||
                    !integer(member, memberPath(bodyPath, "slot"), order.slot, std::uint8_t{0},
                             std::uint8_t{5})) {
                    return false;
                }
                if (const JsonValue flag = body.find("following");
                    flag.valid() &&
                    !readBool(flag, memberPath(bodyPath, "following"), order.following, m_error)) {
                    return false;
                }
            } else {
                JsonValue from;
                JsonValue to;
                if (!required(body, "from", bodyPath, from) ||
                    !integer(from, memberPath(bodyPath, "from"), order.from, std::uint8_t{1},
                             std::uint8_t{5}) ||
                    !required(body, "to", bodyPath, to) ||
                    !integer(to, memberPath(bodyPath, "to"), order.to, std::uint8_t{0}, std::uint8_t{4})) {
                    return false;
                }
                if (order.to >= order.from) {
                    return fail(to, memberPath(bodyPath, "to"), "must be below from");
                }
            }
            break;
        }
        case ScenarioOrderKind::RallyPoint: {
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "at"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House})) {
                return false;
            }
            JsonValue at;
            if (!required(body, "at", bodyPath, at) || !point(at, memberPath(bodyPath, "at"), order.at)) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::EquipWarriors: {
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "type", "count"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !stringMember(body, "type", bodyPath, order.unitType) ||
                !integerMember(body, "count", bodyPath, order.count, std::uint8_t{1}, std::uint8_t{100})) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetMarketWares: {
            std::optional<std::string> from;
            std::optional<std::string> to;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "from", "to"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !optionalString(body, "from", bodyPath, from) || !optionalString(body, "to", bodyPath, to)) {
                return false;
            }
            if (!from && !to) {
                return fail(body, bodyPath, "needs from, to or both");
            }
            if (from && to && *from == *to) {
                return fail(body.find("to"), memberPath(bodyPath, "to"), "must differ from from");
            }
            order.fromWare = from.value_or("");
            order.toWare = to.value_or("");
            break;
        }
        case ScenarioOrderKind::SetMarketAmount: {
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "delta"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !integerMember(body, "delta", bodyPath, order.delta, std::int16_t{-999}, std::int16_t{999})) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetDeliveryMode: {
            static constexpr std::array<std::string_view, 3> kModeNames{"delivery", "closed", "takeOut"};
            JsonValue modeValue;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "mode"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !required(body, "mode", bodyPath, modeValue) ||
                !readName(modeValue, memberPath(bodyPath, "mode"), kModeNames, order.mode, m_error)) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetWoodcutterMode: {
            static constexpr std::array<std::string_view, 3> kModeNames{"plantAndFell", "fellOnly",
                                                                        "plantOnly"};
            JsonValue modeValue;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "mode"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !required(body, "mode", bodyPath, modeValue) ||
                !readName(modeValue, memberPath(bodyPath, "mode"), kModeNames, order.woodcutterMode,
                          m_error)) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetHouseAccept: {
            JsonValue acceptValue;
            std::optional<bool> all;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "ware", "accept", "all"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !stringMember(body, "ware", bodyPath, order.fromWare) ||
                !required(body, "accept", bodyPath, acceptValue) ||
                !readBool(acceptValue, memberPath(bodyPath, "accept"), order.accept, m_error) ||
                !optionalBool(body, "all", bodyPath, all)) {
                return false;
            }
            order.all = all.value_or(false);
            break;
        }
        case ScenarioOrderKind::SetHouseTakeOut: {
            JsonValue allowValue;
            std::optional<bool> all;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "ware", "allow", "all"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !stringMember(body, "ware", bodyPath, order.fromWare) ||
                !required(body, "allow", bodyPath, allowValue) ||
                !readBool(allowValue, memberPath(bodyPath, "allow"), order.allow, m_error) ||
                !optionalBool(body, "all", bodyPath, all)) {
                return false;
            }
            order.all = all.value_or(false);
            break;
        }
        case ScenarioOrderKind::SetRecruitAccept: {
            JsonValue acceptValue;
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "accept"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
                !required(body, "accept", bodyPath, acceptValue) ||
                !readBool(acceptValue, memberPath(bodyPath, "accept"), order.accept, m_error)) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetClosedForWorker: {
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house"}) ||
                !stringMember(body, "house", bodyPath, order.target) ||
                !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House})) {
                return false;
            }
            break;
        }
        case ScenarioOrderKind::SetWareDistribution: {
            if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"ware", "house", "value"}) ||
                !stringMember(body, "ware", bodyPath, order.fromWare) ||
                !stringMember(body, "house", bodyPath, order.houseType) ||
                !integerMember(body, "value", bodyPath, order.value, std::uint8_t{0}, std::uint8_t{255})) {
                return false;
            }
            break;
        }
        }
        m_file.orders.push_back(std::move(order));
        return true;
    }

}
