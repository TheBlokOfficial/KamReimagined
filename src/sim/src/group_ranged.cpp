#include <kr/sim/combat_detect.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>
#include <vector>

// The approach of a ranged group's AttackUnit order (ADR-0011 pkt 12).

namespace kr::sim {

    std::optional<TilePos> World::rangedAttackStation(const Group& group, const Unit& target) {
        const Unit* leader = group.members.empty() ? nullptr : m_units.get(group.members.front());
        if (leader == nullptr) {
            return std::nullopt;
        }
        if (withinRangedRange(*this, *leader, target.logicalTile())) {
            return leader->next;
        }
        // KaM Remake walks the leader to within range of the target's next tile; the station is where that
        // walk would end, so the members form around it rather than around the target.
        const std::optional<std::vector<std::uint8_t>> route =
            planRoute(*leader, leader->next,
                      {.target = target.next, .distance100 = m_unitDefinitions.combat.ranged.maxRange100});
        if (!route) {
            return std::nullopt;
        }
        TilePos station = leader->next;
        for (const std::uint8_t code : *route) {
            station = neighbour(station, static_cast<Direction>(code));
        }
        return station;
    }

}
