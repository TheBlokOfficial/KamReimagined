#include "scenario_internal.hpp"

#include <cstddef>
#include <span>
#include <utility>

namespace kr::content {

    void issueDueOrders(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids,
                        std::size_t& cursor) {
        for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
            const ScenarioOrder& order = orders[cursor];
            if (order.tick < world.tickCount()) {
                continue;
            }
            if (order.hand) {
                for (const auto& command : commandsFor(world, order, {}, ids)) {
                    if (command) {
                        world.enqueue(*order.hand, *command);
                    }
                }
                continue;
            }
            const auto group = idOf<sim::EntityId<sim::Group>>(ids, order.group);
            const sim::Group* state = group ? world.groups().get(*group) : nullptr;
            if (state == nullptr) {
                continue; // the group is gone (an empty pool slot), like a click on nothing
            }
            for (const auto& command : commandsFor(world, order, *group, ids)) {
                if (command) {
                    world.enqueue(state->owner, *command);
                }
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

    ScenarioRun::ScenarioRun(Scenario& scenario, CommandSource controllers, std::vector<CommandLogEntry>* log)
        : m_scenario(scenario), m_cursor(firstDueOrder(scenario.orders, scenario.world.tickCount())),
          m_controllers(std::move(controllers)), m_log(log) {
    }

    void ScenarioRun::start() {
        startCommandLoop(m_scenario.world, m_controllers);
    }

    void ScenarioRun::advance(std::uint32_t ticks, const CommandSource& observe) {
        const CommandTick sources{.preTick = [this](sim::World& world) { issueDue(world); },
                                  .log = m_log,
                                  .observe = observe,
                                  .controllers = m_controllers};
        for (std::uint32_t i = 0; i < ticks; ++i) {
            runCommandTick(m_scenario.world, sources);
        }
    }

    void ScenarioRun::issueDue(sim::World& world) {
        issueDueOrders(world, m_scenario.orders, m_scenario.ids, m_cursor);
    }

}
