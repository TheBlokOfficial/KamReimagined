#pragma once

#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/delivery.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/projectile.hpp>
#include <kr/sim/unit.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::sim {

    // Snapshot flags.
    inline constexpr std::uint8_t kNoInterpolate = 1U << 0U; // draw `current` as is: spawn, teleport
    // Swapping tiles with another unit (Unit::exchanging): game adds the sideways slide.
    inline constexpr std::uint8_t kExchanging = 1U << 1U;

    // Position drawn for `unit`: `step / stepTotal` of the way from tile to next, in raw core::Fixed tiles.
    [[nodiscard]] std::int32_t unitPositionX(const Unit& unit) noexcept;
    [[nodiscard]] std::int32_t unitPositionY(const Unit& unit) noexcept;

    // The hand layer drawn over a citizen's Walk body (KaM Remake: WalkArm, or the walk's own
    // WalkArm..WalkBooty2 action; economy-woodcutter-render.md Q3): in field work the layers of `fieldWork`,
    // the plan's entry in the home's economy (the woodcutter's axe, trunk or sapling), the empty hand
    // otherwise when `type.walkArm` holds. None over another body, for a warrior (his WalkArm is the flag),
    // an animal or a citizen without the empty hand (his unit.dat WalkArm slot holds another unit's frames).
    [[nodiscard]] std::optional<data::UnitAction> handLayerOf(const Unit& unit,
                                                              const data::UnitTypeDefinition& type,
                                                              const data::FieldWork* fieldWork) noexcept;

    // The ware a carrier holds (economy-g1-logistics.md L18): its delivery's ware from the pickup at the
    // source until the hand-over at the target, none otherwise. Drawn in place of the hand layer.
    [[nodiscard]] std::optional<std::uint8_t> carriedWareOf(const Unit& unit,
                                                            const Pool<Delivery>& deliveries) noexcept;

    // Presentation copy of every unit (ADR-0002 point 8), dense by Pool<Unit> slot (SoA). Not state: neither
    // saved nor hashed. A free slot has generation 0.
    struct UnitSnapshot {
        std::vector<std::uint32_t> generation;
        std::vector<std::int32_t> posX; // raw core::Fixed, tiles
        std::vector<std::int32_t> posY;
        std::vector<Direction> direction;
        std::vector<data::UnitAction> animId;
        std::vector<std::uint32_t> animStep;
        std::vector<std::optional<data::UnitAction>> hand; // handLayerOf, drawn with animStep and direction
        std::vector<std::optional<std::uint8_t>> carry;    // carriedWareOf, a ware id
        std::vector<std::uint8_t> owner;
        std::vector<std::uint8_t> flags;

        [[nodiscard]] std::size_t size() const noexcept { return generation.size(); }

        // Grows every array to `slots` entries; new entries are free (generation 0, kNoInterpolate).
        void resize(std::size_t slots);
        // Writes slot `id.slot`, growing the arrays if needed; kExchanging is added to `entryFlags` from the
        // unit. `types` gives the unit's kind, `deliveries` its carried ware, `houses` and `economy` its
        // field work's hand layers.
        void write(EntityId<Unit> id, const Unit& unit, const data::UnitTypeTable& types,
                   const Pool<Delivery>& deliveries, const Pool<House>& houses,
                   std::span<const data::HouseEconomy> economy, std::uint8_t entryFlags);
        // Rewrites every slot from `units`, giving each unit `entryFlags`.
        void capture(const Pool<Unit>& units, const data::UnitTypeTable& types,
                     const Pool<Delivery>& deliveries, const Pool<House>& houses,
                     std::span<const data::HouseEconomy> economy, std::uint8_t entryFlags);
    };

    // Read-only view for game: `previous[slot]` interpolates towards `current[slot]` when both generations
    // match and `current` lacks kNoInterpolate; otherwise `current` is drawn as is. Both always have the
    // same size(), so any slot of `current` indexes `previous`; a slot `previous` did not know yet is free
    // there (generation 0).
    struct UnitSnapshotView {
        const UnitSnapshot& previous;
        const UnitSnapshot& current;
    };

    // Presentation copy of every projectile (combat.md E16), dense by Pool<Projectile> slot (SoA), one
    // buffer: a projectile is drawn from its progress, not interpolated. Not state. A free slot has
    // generation 0.
    struct ProjectileSnapshot {
        std::vector<std::uint32_t> generation;
        std::vector<data::ProjectileKind> type;
        std::vector<std::int32_t> startX; // raw core::Fixed, screen tiles; the start offset included
        std::vector<std::int32_t> startY;
        std::vector<std::int32_t> endX;
        std::vector<std::int32_t> endY;
        std::vector<std::int32_t> arc;      // raw core::Fixed
        std::vector<std::int32_t> progress; // raw core::Fixed: elapsed * speed / length, at most 1
        // The shot's own tile positions (no terrain height, no start offset): the sort key of the drawing.
        std::vector<std::int32_t> fromX; // raw core::Fixed, tiles
        std::vector<std::int32_t> fromY;
        std::vector<std::int32_t> targetX;
        std::vector<std::int32_t> targetY;
        std::vector<std::int32_t> travelled; // raw core::Fixed, screen tiles: elapsed * speed, at most length

        [[nodiscard]] std::size_t size() const noexcept { return generation.size(); }

        // Rewrites every slot from `projectiles` as of `tick`, the last completed one.
        void capture(const Pool<Projectile>& projectiles, std::uint32_t tick);
    };

}
