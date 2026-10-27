#pragma once

#include <kr/core/fixed.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/sim/snapshot.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace kr::game {

    // Where and how a projectile of the snapshot is drawn (combat-projectiles.md §11). Floats are fine here:
    // this is presentation only. Positions are screen tiles; the sprite is anchored by its frame's pivot.
    struct ProjectilePlacement {
        float x = 0.0F;
        float y = 0.0F;     // the track point lifted by the arc and the fixed 0.4
        float tileX = 0.0F; // the track between the shot's own tile positions, for clipping
        float tileY = 0.0F;
        float sortY = 0.0F; // the key in tiles: tileY plus the flight term, -0.5 at the ends and 0 mid-flight
        float phase = 0.0F; // min(travelled / maxRange, 1): how far through the Special loop
        data::UnitDirection direction = data::UnitDirection::N; // one per flight, from start to end
    };

    // `maxRange100` is the shooter type's maximum range (data::RangedRules::maxRange100). A flight with no
    // length between its screen points has no direction, so nothing is drawn for it.
    [[nodiscard]] std::optional<ProjectilePlacement>
    placeProjectile(const sim::ProjectileSnapshot& snapshot, std::size_t slot, std::uint16_t maxRange100);

    // Frame of a Special loop of `count` steps: Trunc(phase * (count - 1)), 0 for an empty loop.
    [[nodiscard]] std::size_t projectileFrame(float phase, std::size_t count) noexcept;

}
