#pragma once

#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::game {

    // Appends the ground decals of `hand` inside `visible`: field plan markups and the rope round each house
    // plan (economy-g2-build-ui.md W3). `guiBase` and `guiCount` locate the GUI.rxx archive in the sprite
    // atlas.
    void appendGroundDecals(const sim::World& world, std::uint8_t hand, const render::TileRect& visible,
                            std::uint32_t guiBase, std::size_t guiCount,
                            std::vector<render::GroundDecal>& out);

}
