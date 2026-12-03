#pragma once

#include <kr/game/pending_view.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::game {

    // Appends the ground decals inside `visible`, fences first so plans lie over them (economy-g2-build-ui.md
    // W10): site and field fences of every hand (W7, W9), then the field plan markups and the rope round each
    // house plan of `hand` (W3, W5). The `pending` plan commands the sim has not run yet show their result at
    // once. A decal on a tile that `explored` (one byte per
    // tile, FogBuffers::exploredTiles; empty: all explored) does not mark is dropped. `guiBase` and
    // `guiCount` locate the GUI.rxx archive in the sprite atlas. `terrain` and `fields` are what the viewing
    // hand sees (SeenTerrainView), so a fence on a remembered tile is as last seen.
    void appendGroundDecals(const sim::World& world, const sim::TerrainView& terrain,
                            std::span<const sim::FieldEntry> fields, std::uint8_t hand,
                            const render::TileRect& visible, std::uint32_t guiBase, std::size_t guiCount,
                            const PendingPlans& pending, std::span<const std::uint8_t> explored,
                            std::vector<render::GroundDecal>& out);

}
