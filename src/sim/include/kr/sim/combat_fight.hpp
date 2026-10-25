#pragma once

#include <kr/data/combat_rules.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/direction.hpp>

#include <cstdint>

namespace kr::sim {

    // ADR-0011 pkt 5 (combat.md E6): a melee strike's damage%, which hits when it is at least
    // below(hitRoll). (attack + attackHorse against a mounted target) times the multiplier of the facings,
    // divided by the target's defence (at least 1). The multiplier's index is how far the attacker's facing
    // is from facing the target's own: 0 face to face, 4 (the largest) from behind.
    [[nodiscard]] std::int32_t meleeDamage(const data::UnitStats& attacker, const data::UnitStats& target,
                                           bool targetMounted, Direction attackerDirection,
                                           Direction targetDirection, const data::MeleeRules& rules) noexcept;

    // The one of 8 directions closest to the vector from `from` to `to` (KaM Remake KMGetDirection: 45°
    // sectors centred on N = (0, -1), E = (1, 0) and so on), exact in integers; `unchanged` when the two
    // positions are equal.
    [[nodiscard]] Direction directionTowards(PositionF from, PositionF to, Direction unchanged) noexcept;

}
