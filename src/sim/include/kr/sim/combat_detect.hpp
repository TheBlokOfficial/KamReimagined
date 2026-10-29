#pragma once

#include <kr/core/fixed.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/unit.hpp>

#include <cstdint>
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
    // (S8), so a scan without candidates draws nothing. The ranges are the world's
    // UnitDefinitions::combat.
    [[nodiscard]] std::optional<EntityId<Unit>> findEnemy(const World& world, EntityId<Unit> seeker,
                                                          core::RandomStream& rng);

    // findEnemy of a storm run on a node (ADR-0011 pkt 14, combat.md E15): a melee scan with the storm's
    // range (melee stormSearchRange100) in every direction, past the run's lock. None with range 0.
    [[nodiscard]] std::optional<EntityId<Unit>> findStormEnemy(const World& world, EntityId<Unit> seeker,
                                                               core::RandomStream& rng);

    // KaM Remake WithinFightRange of a ranged unit: `tile` within the ranged ranges of the unit's next tile,
    // in any direction.
    [[nodiscard]] bool withinRangedRange(const World& world, const Unit& unit, TilePos tile) noexcept;

    // ADR-0011 pkt 4 (Q2): a standing unit looks for an enemy in the ticks where (tick + slot) mod `every`
    // is 0, so units placed together react in different ticks. Never with `every` 0 (no data).
    [[nodiscard]] bool enemyCheckDue(std::uint32_t tick, EntityId<Unit> id, std::uint32_t every) noexcept;

}
