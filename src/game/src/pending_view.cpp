#include <kr/game/pending_view.hpp>

#include <variant>

namespace kr::game {

    namespace {

        // The last queued command of type T from `hand` that `matches` and the sim accepts, folded over
        // `value`: these commands set one value each, so the last one wins.
        template <class T, class Value, class Match, class Read>
        Value lastAccepted(const sim::World& world, std::uint8_t hand, Value value, Match matches,
                           Read read) {
            for (const sim::IssuedCommand& issued : world.pendingCommands()) {
                const T* command = std::get_if<T>(&issued.command);
                if (command != nullptr && issued.hand == hand && matches(*command) &&
                    world.accepts(hand, *command)) {
                    value = read(*command);
                }
            }
            return value;
        }

    }

    std::optional<sim::House> pendingHouse(const sim::World& world, sim::EntityId<sim::House> id) {
        if (!world.houses().isAlive(id)) {
            return std::nullopt;
        }
        std::optional<sim::House> view = *world.houses().get(id);
        // The sim's own rule per command (World::applyToHouse), so the view and the tick cannot disagree;
        // it drops another hand's command, as World::apply does.
        for (const sim::IssuedCommand& issued : world.pendingCommands()) {
            static_cast<void>(world.applyToHouse(issued.hand, id, *view, issued.command));
        }
        return view;
    }

    sim::UnitType pendingUnitChoice(const sim::World& world, std::uint8_t hand, sim::UnitChooser chooser) {
        return lastAccepted<sim::SetUnitChoice>(
            world, hand, world.unitChoice(hand, chooser),
            [chooser](const sim::SetUnitChoice& command) { return command.building == chooser; },
            [](const sim::SetUnitChoice& command) { return command.unitType; });
    }

    std::uint8_t pendingWareDistribution(const sim::World& world, std::uint8_t hand, std::size_t row,
                                         std::size_t slot) {
        return lastAccepted<sim::SetWareDistribution>(
            world, hand, world.wareDistribution(hand, row, slot),
            [row, slot](const sim::SetWareDistribution& command) {
                return std::size_t{command.ware} == row && std::size_t{command.house} == slot;
            },
            [](const sim::SetWareDistribution& command) { return command.value; });
    }

}
