#include "scenario_internal.hpp"

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace kr::content {

    void applyScriptedKills(sim::World& world, std::span<const ScenarioOrder> orders,
                            const ScenarioIds& ids) {
        for (const ScenarioOrder& order : orders) {
            if (order.kind != ScenarioOrderKind::Kill || order.tick != world.tickCount()) {
                continue;
            }
            const auto unit = idOf<sim::EntityId<sim::Unit>>(ids, order.target);
            if (unit) {
                world.kill(*unit, sim::kNoHand);
            }
        }
    }

    std::vector<sim::IssuedCommand> dueOrderCommands(const sim::World& world,
                                                     std::span<const ScenarioOrder> orders,
                                                     const ScenarioIds& ids, std::size_t& cursor) {
        std::vector<sim::IssuedCommand> due;
        for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
            const ScenarioOrder& order = orders[cursor];
            if (order.tick < world.tickCount() || order.kind == ScenarioOrderKind::Kill) {
                continue; // a kill is applied by applyScriptedKills
            }
            // A departure or an absence has no issuing hand: the match host issues it with none.
            const bool left =
                order.kind == ScenarioOrderKind::HandLeft || order.kind == ScenarioOrderKind::HandAbsent;
            if (order.hand || left) {
                for (const auto& command : commandsFor(world, order, {}, ids)) {
                    if (command) {
                        due.push_back({.hand = left ? sim::kNoHand : *order.hand, .command = *command});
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
                    due.push_back({.hand = state->owner, .command = *command});
                }
            }
        }
        return due;
    }

    void issueDueOrders(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids,
                        std::size_t& cursor) {
        for (const sim::IssuedCommand& issued : dueOrderCommands(world, orders, ids, cursor)) {
            world.enqueue(issued.hand, issued.command);
        }
        applyScriptedKills(world, orders, ids);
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
