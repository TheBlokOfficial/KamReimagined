#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/sim/house.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace kr::sim {

    class World;

    // What a finished house's work animations show after the last tick (house-render.md §3.1, §3.2), for
    // the renderer: Work and Idle draw from `step`; Smoke, Flagpole and the flags from the global tick.
    struct HouseAnimation {
        HouseWorkState state = HouseWorkState::Empty;
        // Work1..Work5 of the worker's current house step, kept through the 1-tick wait after the last one;
        // none outside Work and for a Work state without a house step (a woodcutter back from the field).
        std::optional<data::HouseAction> work;
        // KaM Remake WorkAnimStep: tickCount() - House::workAnimStart, 1 after the tick a house step starts.
        std::uint32_t step = 0;

        friend bool operator==(const HouseAnimation&, const HouseAnimation&) = default;
    };

    // Precondition: `house` is one of world.houses().
    [[nodiscard]] HouseAnimation houseAnimation(const World& world, const House& house) noexcept;

    // Where a school's training stands (economy-g4-people.md S6), shared by its animation and its panel so
    // the two cannot disagree. `phase` indexes the type's trainPhases: the first and the last entries are
    // the idle start and end, the ones between are the work phases drawn as Work1, Work2...; `ticks` counts
    // the ticks since that phase started. A trainee kept past the end (a full unit pool) stays in the last.
    struct TrainingPhase {
        std::size_t phase = 0;
        std::uint32_t ticks = 0;

        friend bool operator==(const TrainingPhase&, const TrainingPhase&) = default;
    };

    // `elapsed`: ticks since the training started (tickCount() - House::trainingStart).
    [[nodiscard]] TrainingPhase trainingPhase(std::span<const std::uint16_t> phases,
                                              std::uint32_t elapsed) noexcept;
    // None while the house does not train or slot 0 of its queue is empty.
    [[nodiscard]] std::optional<TrainingPhase> trainingPhase(const World& world, const House& house) noexcept;

}
