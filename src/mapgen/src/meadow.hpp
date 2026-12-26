#pragma once

#include "element.hpp"

#include <kr/mapdoc/editor_document.hpp>

#include <cstdint>
#include <vector>

namespace kr::mapgen {

    // The players' calm ground as layMeadow() lays it for the same input: row-major, size * size, the
    // player's number + 1 on their tiles and 0 elsewhere.
    [[nodiscard]] std::vector<std::uint8_t> meadowCalm(const ElementInput& in);

    // The relief of the whole map: broad swells, folds of many sizes and rough vertices, calm on the
    // players' calm ground and growing to full strength away from it. Writes the height of every vertex.
    void layMeadow(const ElementInput& in, mapdoc::Stroke& map);

}
