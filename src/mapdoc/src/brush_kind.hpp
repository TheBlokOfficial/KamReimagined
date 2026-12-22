#pragma once

#include <kr/mapdoc/brush.hpp>

namespace kr::mapdoc {

    // paint() for a KindBrush.
    void paintKind(Stroke& stroke, const sim::World& display, const KindBrush& brush, BrushArea area,
                   sim::TilePos centre, bool erase);

}
