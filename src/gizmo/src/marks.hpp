#pragma once

#include <kr/render/map_draw_list.hpp>

#include <cstdint>

namespace kr::gizmo {

    // Adds a mark on vertex (x, y) with a dark rim, which keeps any colour apart from the ground under it.
    // `size` is the edge of the whole mark in map points.
    inline void addMark(render::MapDrawList& out, std::int32_t x, std::int32_t y, std::uint16_t size,
                        render::Rgba8 colour) {
        const render::MapPoint at{x * render::kMapPointsPerTile, y * render::kMapPointsPerTile};
        out.marks.push_back({at, size, {0, 0, 0, 220}});
        out.marks.push_back({at, static_cast<std::uint16_t>(size * 3 / 5), colour});
    }

}
