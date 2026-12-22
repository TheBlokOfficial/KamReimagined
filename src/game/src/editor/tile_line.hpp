#pragma once

#include <kr/sim/terrain.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace kr::game {

    // Calls `sample` with every point on the line from `last` to `to`, without `last` itself, so a fast drag
    // leaves no gaps; without a `last`, with `to` alone.
    template <class Sample>
    void forEachOnLine(std::optional<sim::TilePos> last, sim::TilePos to, Sample sample) {
        const sim::TilePos from = last.value_or(to);
        const std::int32_t steps = std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
        for (std::int32_t step = std::min(steps, 1); step <= steps; ++step) {
            sample(sim::TilePos{from.x + (to.x - from.x) * step / std::max(steps, 1),
                                from.y + (to.y - from.y) * step / std::max(steps, 1)});
        }
    }

}
