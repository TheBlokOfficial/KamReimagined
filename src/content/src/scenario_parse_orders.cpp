#include "scenario_order_table.hpp"

#include <limits>

namespace kr::content::scenario_parse {

    bool Parser::readOrder(const JsonValue& value, const std::string& path) {
        const std::span<const OrderDescriptor> table = orderTable();
        std::vector<std::string_view> allowed{"tick", "group", "hand", "facing"};
        std::string kindKeys;
        for (const OrderDescriptor& descriptor : table) {
            allowed.push_back(descriptor.key);
            kindKeys += (kindKeys.empty() ? "" : ", ") + std::string(descriptor.key);
        }
        if (!isObject(value, path) || !keys(value, path, allowed)) {
            return false;
        }
        ScenarioOrder order;
        std::size_t kindIndex = table.size();
        std::size_t kindCount = 0;
        for (std::size_t i = 0; i < table.size(); ++i) {
            if (value.find(table[i].key).valid()) {
                kindIndex = i;
                ++kindCount;
            }
        }
        if (kindCount != 1) {
            return fail(value, path,
                        "needs exactly one of " + kindKeys + " (found " + std::to_string(kindCount) + ")");
        }
        const OrderDescriptor& descriptor = table[kindIndex];
        const JsonValue groupValue = value.find("group");
        const JsonValue handValue = value.find("hand");
        // A scripted kill, a departure and an absence are the scenario's own actions, given to no group and
        // no hand.
        const bool scripted = descriptor.kind == ScenarioOrderKind::Kill ||
                              descriptor.kind == ScenarioOrderKind::HandLeft ||
                              descriptor.kind == ScenarioOrderKind::HandAbsent;
        if (scripted ? (groupValue.valid() || handValue.valid()) : groupValue.valid() == handValue.valid()) {
            return fail(value, path,
                        scripted ? "a " + std::string(descriptor.key) +
                                       " order is given with neither group nor hand"
                                 : std::string("needs exactly one of group, hand (found ") +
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
        const JsonValue body = value.find(descriptor.key);
        const std::string bodyPath = memberPath(path, descriptor.key);
        if (!scripted && descriptor.handOnly != handValue.valid()) {
            return fail(body, bodyPath,
                        descriptor.handOnly ? "a plan order is given with hand, not group"
                                            : "a group order is given with group, not hand");
        }
        order.kind = descriptor.kind;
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
        if (!descriptor.parse(*this, body, bodyPath, order)) {
            return false;
        }
        m_file.orders.push_back(std::move(order));
        return true;
    }

}
