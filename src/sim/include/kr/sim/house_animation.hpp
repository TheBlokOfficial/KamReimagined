#pragma once

#include <kr/data/house_dat.hpp>
#include <kr/sim/house.hpp>

#include <cstdint>
#include <optional>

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

}
