#pragma once

#include <kr/gizmo/registry.hpp>

namespace kr::gizmo {

    // Adds the layers that read the terrain: the flags of tiles, then grid, height and terrain kind.
    void addTerrainLayers(Registry& registry);

}
