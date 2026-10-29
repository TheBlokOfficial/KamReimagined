#include <kr/game/group_attack.hpp>
#include <kr/sim/combat_policy.hpp>

namespace kr::game {

    std::optional<sim::Command> attackTargetAt(const sim::World& world, std::uint8_t hand,
                                               const std::optional<GroupSelection>& selection,
                                               sim::EntityId<sim::Unit> unit, sim::TilePos tile) {
        if (!selection || !selectionHolds(world, *selection) ||
            world.groups().get(selection->group)->owner != hand || !sim::fullyRevealed(world, hand, tile)) {
            return std::nullopt;
        }
        if (isPickableUnit(world, unit) && sim::isEnemy(world, hand, world.units().get(unit)->owner)) {
            return sim::OrderGroupAttackUnit{selection->group, unit};
        }
        const sim::EntityId<sim::House> house = world.houseAt(tile);
        if (!house.empty() && sim::isEnemy(world, hand, world.houses().get(house)->owner)) {
            return sim::OrderGroupAttackHouse{selection->group, house};
        }
        return std::nullopt;
    }

}
