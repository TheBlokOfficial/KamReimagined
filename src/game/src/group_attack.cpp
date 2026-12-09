#include <kr/game/group_attack.hpp>
#include <kr/sim/combat_policy.hpp>

namespace kr::game {

    std::optional<sim::Command> attackTargetAt(const sim::World& world, std::uint8_t hand,
                                               const std::optional<GroupSelection>& selection,
                                               sim::EntityId<sim::Unit> unit, sim::TilePos tile) {
        if (!selection || !selectionHolds(world, *selection) ||
            world.groups().get(selection->group)->owner != hand) {
            return std::nullopt;
        }
        // A click on never-explored ground is refused as a walk there is, whatever stands on it: a
        // remembered house may reach into the black, as its record follows the view extent, not the tile.
        if (!world.fog().isExplored(hand, tile)) {
            return std::nullopt;
        }
        // ADR-0029 S7: off the visible tiles only a remembered house (a ghost) is a target; the sim's
        // knowledge gate takes the same records.
        if (!world.fog().isVisible(hand, tile)) {
            const sim::SeenHouse* ghost = world.fog().seenHouseAt(hand, tile, world.houseTypes());
            if (ghost == nullptr || !sim::isEnemy(world, hand, ghost->owner)) {
                return std::nullopt;
            }
            return sim::OrderGroupAttackHouse{selection->group,
                                              sim::EntityId<sim::House>{ghost->slot, ghost->generation}};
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
