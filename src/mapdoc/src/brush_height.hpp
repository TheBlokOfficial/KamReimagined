#pragma once

#include <kr/mapdoc/brush.hpp>

namespace kr::mapdoc {

    // paint() for a HeightBrush.
    void paintHeight(Stroke& stroke, const sim::World& display, const HeightBrush& brush, BrushArea area,
                     sim::TilePos centre, std::int32_t elapsedMs, bool erase);

}
