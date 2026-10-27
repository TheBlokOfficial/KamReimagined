#pragma once

#include <kr/core/fixed.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/unit.hpp>

#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace kr::sim {

    // A shot in flight (ADR-0011 pkt 1, 7-8, combat.md E1). Enters the world only through
    // World::fireProjectile. Positions are in tiles; the screen points are tiles with the terrain height
    // taken off y. The aim sets `from`, `target`, `speed` and `arc`; the flight fields (`length`,
    // `flightTicks`, the screen points) belong to the flight (ADR-0011 pkt 8) and stay 0 until it comes.
    struct Projectile {
        data::ProjectileKind type = data::ProjectileKind::Arrow;
        EntityId<Unit> shooter; // may be gone by the landing
        std::uint8_t shooterHand = 0;
        PositionF from;   // the shooter's PositionF when it fired
        PositionF target; // the landing point
        core::Fixed speed;
        core::Fixed length{};
        // elapsed = tick - fireTick is derived, so the state does not change until the landing (ADR pkt 1).
        std::uint32_t fireTick = 0;
        std::uint16_t flightTicks = 0;
        core::Fixed arc; // drawing only, but drawn from the shot's stream, so it is state
        PositionF screenStart{};
        PositionF screenEnd{};

        friend bool operator==(const Projectile&, const Projectile&) = default;

        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.type);
            ar.check(static_cast<std::size_t>(self.type) < data::kProjectileKindCount);
            EntityId<Unit>::visit(ar, self.shooter);
            ar.value(self.shooterHand);
            ar.check(self.shooterHand < kMaxPlayers);
            for (auto* point : {&self.from, &self.target, &self.screenStart, &self.screenEnd}) {
                ar.value(point->x);
                ar.value(point->y);
            }
            ar.value(self.speed);
            ar.value(self.length);
            ar.value(self.fireTick);
            ar.value(self.flightTicks);
            ar.value(self.arc);
        }
    };

}
