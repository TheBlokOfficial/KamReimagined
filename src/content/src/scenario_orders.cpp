#include "scenario_internal.hpp"
#include "scenario_order_table.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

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
            const auto resolve = orderTable()[static_cast<std::size_t>(order.kind)].resolve;
            if (resolve != nullptr) {
                if (auto failure = resolve(sim, source, i, order)) {
                    return failure;
                }
            }
        }
        return std::nullopt;
    }

    // The commands for one order, none when its group or target is gone (or is of the wrong kind).
    std::array<std::optional<sim::Command>, 2> commandsFor(const sim::World& world,
                                                           const ScenarioOrder& order,
                                                           sim::EntityId<sim::Group> group,
                                                           const ScenarioIds& ids) {
        const OrderDescriptor& row = orderTable()[static_cast<std::size_t>(order.kind)];
        return {row.command(world, order, group, ids),
                row.second != nullptr ? row.second(world, order, group, ids) : std::nullopt};
    }

}
