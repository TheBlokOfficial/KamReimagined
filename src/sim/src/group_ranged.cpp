#include <kr/sim/combat_detect.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/pathfinder.hpp>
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

    bool World::rangedStationReaches(TilePos station, const Unit& target) const noexcept {
        const std::int32_t range100 = m_unitDefinitions.combat.ranged.maxRange100;
        // The route's goal test (GetLengthDiag) for a walked-to station, Euclid for the leader's own tile.
        if (routeGoalReached(station, {.target = target.next, .distance100 = range100})) {
            return true;
        }
        const std::int64_t dx = std::int64_t{target.next.x} - station.x;
        const std::int64_t dy = std::int64_t{target.next.y} - station.y;
        return 10000 * (dx * dx + dy * dy) <= std::int64_t{range100} * range100;
    }

}
