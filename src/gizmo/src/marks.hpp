#pragma once

#include <kr/render/map_draw_list.hpp>

#include <cstdint>

namespace kr::gizmo {

    // The second line of a doubled stroke lies this far from the first, in map points: about a screen pixel
    // at the default zoom. It is in map points because primitives are not composed again for every zoom.
    inline constexpr std::int32_t kStrokeStep = 7;

    // Diagonal stripes, bottom left to top right, across tile (x, y). They join those of the
    // neighbouring tiles into unbroken lines.
    inline void addHatch(render::MapDrawList& out, std::int32_t x, std::int32_t y, render::Rgba8 colour) {
        constexpr std::int32_t kUnit = render::kMapPointsPerTile;
        const std::int32_t left = x * kUnit;
        const std::int32_t top = y * kUnit;
        for (const std::int32_t stripe : {kUnit / 4, kUnit * 3 / 4, kUnit * 5 / 4, kUnit * 7 / 4}) {
            for (const std::int32_t c : {stripe, stripe + kStrokeStep}) {
                // The part of the line x + y == c, in tile coordinates, that lies in the tile.
                const std::int32_t from = c > kUnit ? c - kUnit : 0;
                const std::int32_t to = c - from;
                out.lines.push_back({{left + from, top + to}, {left + to, top + from}, colour});
            }
        }
    }

    // A frame just inside the edges of tile (x, y), with a dark line around it.
    inline void addOutline(render::MapDrawList& out, std::int32_t x, std::int32_t y, render::Rgba8 colour) {
        constexpr std::int32_t kUnit = render::kMapPointsPerTile;
        std::int32_t inset = 2 * kStrokeStep;
        for (const render::Rgba8 line : {render::Rgba8{0, 0, 0, 220}, colour, colour, colour}) {
            const std::int32_t x0 = x * kUnit + inset;
            const std::int32_t y0 = y * kUnit + inset;
            const std::int32_t x1 = (x + 1) * kUnit - inset;
            const std::int32_t y1 = (y + 1) * kUnit - inset;
            out.lines.push_back({{x0, y0}, {x1, y0}, line});
            out.lines.push_back({{x1, y0}, {x1, y1}, line});
            out.lines.push_back({{x1, y1}, {x0, y1}, line});
            out.lines.push_back({{x0, y1}, {x0, y0}, line});
            inset += kStrokeStep;
        }
    }

    // Adds a mark on vertex (x, y) with a dark rim, which keeps any colour apart from the ground under it.
    // `size` is the edge of the whole mark in map points.
    inline void addMark(render::MapDrawList& out, std::int32_t x, std::int32_t y, std::uint16_t size,
                        render::Rgba8 colour) {
        const render::MapPoint at{x * render::kMapPointsPerTile, y * render::kMapPointsPerTile};
        out.marks.push_back({at, size, {0, 0, 0, 220}});
        out.marks.push_back({at, static_cast<std::uint16_t>(size * 3 / 5), colour});
    }

}
