#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/mapdoc/layers.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <cstdint>

// Flattens a layer stack into the landscape of a document: the terrain's vertices, its objects, deposits,
// base overrides and mine sites, and the look's styles and saved pictures. Roads, dug earth, their owners,
// locks and everything that is not terrain are left alone, and a field's tile keeps its object and picture.
// A tile inside a house plan gets no object.
//
// Every function here writes only what differs, returns or names what it wrote as sim::TerrainDirtyMask
// bits and leaves the terrain's write journals empty. The result depends on the stack and on the houses,
// fields and field tiles of the document only, so composing any rectangles that cover what changed gives
// the same terrain as composing the whole map. Precondition of all of them: the stack has the document's
// map size.
namespace kr::mapdoc {

    // A vertex's two composite heights, 0..255: of the ground and of the surface over it.
    struct HeightSums {
        int ground = 0;
        int surface = 0;
    };

    // The heights of vertex (x, y) as the base and the lowest `layers` layers give them; hidden ones are
    // skipped. Preconditions: (x, y) is a vertex of the stack's map and layers <= stack.layers.size().
    [[nodiscard]] HeightSums composedHeights(const LayerStack& stack, std::int32_t x, std::int32_t y,
                                             std::size_t layers);

    // Composes vertex (x, y), 0 <= x <= width and 0 <= y <= height. A changed kind clears the base override
    // and mine sites of the tiles around it, a field's override apart, so compose those tiles afterwards.
    sim::TerrainDirtyMask composeVertex(const LayerStack& stack, content::MapDocument& document,
                                        std::int32_t x, std::int32_t y);

    // Composes tile (x, y), 0 <= x < width and 0 <= y < height, from the layers and the document's vertex
    // kinds, so its four corners must have been composed.
    sim::TerrainDirtyMask composeTile(const LayerStack& stack, content::MapDocument& document,
                                      const EditRules& rules, std::int32_t x, std::int32_t y);

    // Composes the vertices of `rect` (clipped to the map), then every tile that has one of them as a
    // corner. The change holds the vertex rectangle and mask of what was written.
    [[nodiscard]] Change composeRect(const LayerStack& stack, content::MapDocument& document,
                                     const EditRules& rules, sim::VertexRect rect);

    // composeRect of the whole map.
    [[nodiscard]] Change composeMap(const LayerStack& stack, content::MapDocument& document,
                                    const EditRules& rules);

}
