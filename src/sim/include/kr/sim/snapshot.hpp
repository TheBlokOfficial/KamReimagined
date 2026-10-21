#pragma once

#include <kr/data/unit_dat.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/unit.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // Snapshot flags.
    inline constexpr std::uint8_t kNoInterpolate = 1U << 0U; // draw `current` as is: spawn, teleport
    // Swapping tiles with another unit (Unit::exchanging): game adds the sideways slide.
    inline constexpr std::uint8_t kExchanging = 1U << 1U;

    // Position drawn for `unit`: `step / stepTotal` of the way from tile to next, in raw core::Fixed tiles.
    [[nodiscard]] std::int32_t unitPositionX(const Unit& unit) noexcept;
    [[nodiscard]] std::int32_t unitPositionY(const Unit& unit) noexcept;

    // Presentation copy of every unit (ADR-0002 point 8), dense by Pool<Unit> slot (SoA). Not state: neither
    // saved nor hashed. A free slot has generation 0.
    struct UnitSnapshot {
        std::vector<std::uint32_t> generation;
        std::vector<std::int32_t> posX; // raw core::Fixed, tiles
        std::vector<std::int32_t> posY;
        std::vector<Direction> direction;
        std::vector<data::UnitAction> animId;
        std::vector<std::uint32_t> animStep;
        std::vector<std::uint8_t> owner;
        std::vector<std::uint8_t> flags;

        [[nodiscard]] std::size_t size() const noexcept { return generation.size(); }

        // Grows every array to `slots` entries; new entries are free (generation 0, kNoInterpolate).
        void resize(std::size_t slots);
        // Writes slot `id.slot`, growing the arrays if needed; kExchanging is added to `entryFlags` from the
        // unit.
        void write(EntityId<Unit> id, const Unit& unit, std::uint8_t entryFlags);
        // Rewrites every slot from `units`, giving each unit `entryFlags`.
        void capture(const Pool<Unit>& units, std::uint8_t entryFlags);
    };

    // Read-only view for game: `previous[slot]` interpolates towards `current[slot]` when both generations
    // match and `current` lacks kNoInterpolate; otherwise `current` is drawn as is. Both always have the
    // same size(), so any slot of `current` indexes `previous`; a slot `previous` did not know yet is free
    // there (generation 0).
    struct UnitSnapshotView {
        const UnitSnapshot& previous;
        const UnitSnapshot& current;
    };

}
