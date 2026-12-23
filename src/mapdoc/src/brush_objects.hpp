#pragma once

#include <kr/mapdoc/brush.hpp>

namespace kr::mapdoc {

    // Strews what `brush.scatter` asks for over the area of a KindBrush sample, after its kinds and
    // deposits are written. Nothing without a scatter.
    void scatterPainted(Stroke& stroke, const sim::World& display, const KindBrush& brush, BrushArea area,
                        sim::TilePos centre);

}
