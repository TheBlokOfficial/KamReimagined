#include "scenario_internal.hpp"

#include <cstddef>
#include <span>

namespace kr::content {

    void issueDueOrders(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids,
                        std::size_t& cursor) {
        for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
            const ScenarioOrder& order = orders[cursor];
            if (order.tick < world.tickCount()) {
                continue;
            }
            if (order.hand && order.kind == ScenarioOrderKind::SetMarketWares) {
                enqueueMarketWares(world, order, ids);
                continue;
            }
            if (order.hand) {
                if (const auto command = commandFor(world, order, {}, ids)) {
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

    std::size_t firstDueOrder(std::span<const ScenarioOrder> orders, std::uint32_t tickCount) noexcept {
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
