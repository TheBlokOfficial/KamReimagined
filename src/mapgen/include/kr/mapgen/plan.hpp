#pragma once

#include <kr/mapgen/point.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

// What a generated map's terrain is laid from: river crossings and fields of one byte per vertex.
namespace kr::mapgen {

    // The straight way across a river, along columns or rows of vertices: a stone bridge, or a strip of
    // bare land (a ford through a narrow stream, or where no bridge fits). "Lines" lie side by side across
    // its width, "ends" along its length; all are vertex coordinates, inclusive. A bridge's parapets are
    // walkable and count into its width; its faces stand one tile outside `firstLine` and `lastLine`, except
    // that one running east-west has none on its far side, where the water comes up to the deck.
    struct Crossing {
        bool bridge = false;        // stone bridge; false: bare land
        bool northSouth = false;    // the strip runs north-south: lines are columns, ends are rows
        std::int32_t firstLine = 0; // last - first walkable tiles lie between the lines
        std::int32_t lastLine = 0;  //
        std::int32_t from = 0;      // dry vertex at the north or west end, beyond the water on every line
        std::int32_t to = 0;        // the same at the south or east end
        std::int32_t water = 0;     // longest run of water vertices a line crossed; 0: no strip
        std::int32_t skew = 0;      // most vertices one bank's edge differs between two lines
    };

    // A square field of one byte per vertex, row-major.
    struct VertexMask {
        std::int32_t side = 0; // vertices per row
        std::vector<std::uint8_t> values;

        VertexMask() = default;
        explicit VertexMask(std::int32_t vertices)
            : side(vertices),
              values(static_cast<std::size_t>(vertices) * static_cast<std::size_t>(vertices), 0) {}

        [[nodiscard]] bool contains(std::int32_t x, std::int32_t y) const noexcept {
            return x >= 0 && y >= 0 && x < side && y < side;
        }
        // Precondition: contains(x, y).
        [[nodiscard]] std::uint8_t& at(std::int32_t x, std::int32_t y) noexcept {
            return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(side) +
                          static_cast<std::size_t>(x)];
        }
        [[nodiscard]] std::uint8_t at(std::int32_t x, std::int32_t y) const noexcept {
            return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(side) +
                          static_cast<std::size_t>(x)];
        }
    };

    // Writes `value` to every vertex within `radius` sub-units of the segment from `a` to `b`. With a
    // radius of kSub * 3 / 2 or more along a connected path the marked vertices leave no way across, along
    // the diagonals too, when they are water. Rock closes two tiles less, so it needs 2 * kSub or more.
    void stampSegment(VertexMask& mask, Point a, Point b, std::int32_t radius, std::uint8_t value);

    // stampSegment along every segment of `path`; a single point is a disc.
    void stampPath(VertexMask& mask, std::span<const Point> path, std::int32_t radius, std::uint8_t value);

}
