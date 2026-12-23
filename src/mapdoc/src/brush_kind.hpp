#pragma once

#include <kr/mapdoc/brush.hpp>

namespace kr::mapdoc {

    // Whether the brush's mask lets a sample change what lies on `tile`: with a mask, all four corners
    // had its kind before the stroke. Precondition: `tile` is a tile of the map.
    [[nodiscard]] bool maskAllowsTile(const Stroke& stroke, const KindBrush& brush, sim::TilePos tile);

    // Whether ground of `kind` is where ore of `resource` lies.
    [[nodiscard]] bool isGroundOf(sim::TerrainKind kind, data::DepositResource resource);

    // paint() for a KindBrush.
    void paintKind(Stroke& stroke, const sim::World& display, const KindBrush& brush, BrushArea area,
                   sim::TilePos centre);

}
