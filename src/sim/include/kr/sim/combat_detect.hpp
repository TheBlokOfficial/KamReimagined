#pragma once

#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/unit.hpp>

#include <optional>

namespace kr::sim {

    class World;

    // Where a unit is drawn between its tiles (KaM Remake PositionF): tile moved towards next by
    // step / stepTotal, so it is derived from the step and never saved. Rounded toward negative infinity
    // (core::Fixed), the same on every platform.
    struct PositionF {
        core::Fixed x;
        core::Fixed y;

        friend constexpr bool operator==(const PositionF&, const PositionF&) = default;
    };

    [[nodiscard]] PositionF positionF(const Unit& unit) noexcept;

    // The enemy `seeker` would fight now (ADR-0011 pkt 4, combat.md E4), or none. Scans the tiles of the
    // square Round(r + 1) around the seeker's tile, clipped to the map, row by row (y, then x), each target
    // on the tile it holds (Unit::next). Melee: the target's PositionF within the search range of the
    // seeker's tile (the diagonal range when that tile is a diagonal neighbour). Ranged: the target's tile
    // within the ranged range and inside the sector the seeker faces. Every candidate passes the
    // combat_policy filters. Warriors are chosen before civilians, always with one below(n) draw from `rng`
    // (S8), so a scan without candidates draws nothing.
    [[nodiscard]] std::optional<EntityId<Unit>> findEnemy(const World& world, EntityId<Unit> seeker,
                                                          const data::CombatRules& rules,
                                                          core::RandomStream& rng);

}
