#pragma once

#include "work.hpp"

#include <kr/mapgen/pencil_plan.hpp>

#include <cstdint>
#include <vector>

// What the terrain passes take from a pencil plan of a square map. Points are in sub-units of a tile, vertex
// grids have size + 1 vertices per row.
namespace kr::mapgen::detail {

    inline constexpr std::uint8_t kNoTown = 255;

    struct River {
        std::vector<Point> points; // from the source to the mouth
        std::int32_t radius = 0;   // mean half width
    };

    // The south foot a player's iron or gold mines are wanted on, both ends on vertices, `west` the western.
    // The two rows differ where the foot follows a slanting range.
    struct MineFoot {
        std::int32_t player = 0;
        bool iron = false;
        Point west;
        Point east;
    };

    struct Layout {
        std::vector<Point> homes;           // by player, on vertices
        std::vector<Point> coal;            // by player, where theirs is wanted; the start where unplanned
        std::vector<Point> stone;           // the same
        std::vector<std::uint8_t> regionOf; // per vertex: the player whose town it is, or kNoTown
        std::vector<River> rivers;
        std::vector<MineFoot> feet;   // in the order of the plan's iron and gold deposits
        VertexMask wood;              // 1 where the plan wants trees
        std::vector<Crossing> strips; // bridges and bare strips over rivers, filled by rasterise
        std::int32_t lost = 0;        // planned bridges and fords that got no strip
    };

    // Everything of a layout but its strips. `plan` must hold the settlements of all `context.players` and be
    // `context.size` tiles each way. Deterministic.
    [[nodiscard]] Layout layoutOf(const Context& context, const pencil::Plan& plan);

    // Makes the barrier, keep-open and stamped masks from the plan's lines, masses, crossings and ways, and
    // lays the river crossings, filling `layout.strips` and `layout.lost`. `layout` must come from `plan`.
    void rasterise(const Context& context, const pencil::Plan& plan, Layout& layout, Masks& masks);

    // A bridge or a bare strip over the river at or near every planned bridge and ford, cut into the masks.
    // The water mask must be final but for this.
    void layCrossings(const Context& context, const pencil::Plan& plan, Layout& layout, Masks& masks);

}
