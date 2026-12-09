#pragma once

#include <kr/sim/direction.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace kr::render {

    // A point in screen pixels, y down.
    struct OutlinePoint {
        float x = 0.0F;
        float y = 0.0F;
    };

    // One mesh vertex. `distance` is the signed pixel distance of the vertex from the centre line of the
    // stroke it belongs to: +(halfWidth + 1) on the outer side of a boundary ring (the side away from the
    // tiles), -(halfWidth + 1) on the inner side, and +/-(halfWidth + 1) on the two sides of an inner edge. A
    // fragment shader turns it into the soft edge of the line. A bevel's pivot vertex (the point on the
    // centre line) has distance 0.
    struct OutlineVertex {
        float x = 0.0F;
        float y = 0.0F;
        float distance = 0.0F;
    };

    // Screen position of the map vertex (vertexX, vertexY), the tile corner shared by the tiles (vertexX - 1
    // .. vertexX, vertexY - 1 .. vertexY). Tile (x, y) has the corners (x, y), (x + 1, y), (x + 1, y + 1),
    // (x, y + 1).
    using OutlineCorner = std::function<OutlinePoint(std::int32_t vertexX, std::int32_t vertexY)>;

    // How a stroke wider than the miter limit is cut: when the mitre of a corner would reach further than
    // kOutlineMiterLimit times the stroke's half width + 1 from the corner, the outer side is bevelled and
    // the inner side is clamped to that distance.
    inline constexpr float kOutlineMiterLimit = 4.0F;

    // Builds the triangle list (GL_TRIANGLES, no particular winding) of the outline of a set of tiles.
    //
    // `tiles` may be unsorted and hold duplicates; the result does not depend on their order. Every edge
    // between a tile of the set and a tile outside it is on the boundary; the boundary edges are chained into
    // closed rings (one ring per outer perimeter or hole) and each ring is stroked as one band with mitred
    // corners: the band's offset lines meet exactly at the corners, so quads of neighbouring segments share
    // their edges and do not overlap. Where two tiles touch only at a corner, the ring turns right (as seen
    // on screen, the tiles on its right), so the result is the same on every run. Every ring vertex stays,
    // including the collinear ones: the corners follow the terrain, so a straight tile edge is not straight
    // on screen.
    //
    // With `innerEdges` an edge shared by two tiles of the set is added once, as a plain quad centred on its
    // line and ending on the corner points (butt ends, no mitre). Its ends overlap the strokes it meets
    // within the half width, which is invisible with an opaque line colour.
    //
    // `corner` supplies the screen position of every tile corner (terrain height and camera included); it is
    // called only for corners of the given tiles. `halfWidth` is half the line width in pixels. Ring segments
    // of zero screen length are treated as pointing right so the output stays finite. The function is pure
    // and holds no state.
    [[nodiscard]] std::vector<OutlineVertex> buildTileOutline(std::span<const sim::TilePos> tiles,
                                                              const OutlineCorner& corner, float halfWidth,
                                                              bool innerEdges);

} // namespace kr::render
