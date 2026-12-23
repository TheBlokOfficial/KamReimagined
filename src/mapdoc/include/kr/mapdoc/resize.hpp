#pragma once

#include <kr/content/map_document.hpp>
#include <kr/data/house_types.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/mapdoc/layers.hpp>

#include <cstdint>

namespace kr::mapdoc {

    // Tiles added on each side of a map; a negative number cuts them off.
    struct MapResize {
        std::int32_t left = 0;
        std::int32_t top = 0;
        std::int32_t right = 0;
        std::int32_t bottom = 0;

        friend bool operator==(const MapResize&, const MapResize&) = default;
    };

    // What a cut takes off a map, and what it moves to another place.
    struct ResizeLoss {
        std::int32_t houses = 0;
        std::int32_t units = 0;  // members of groups and animals included
        std::int32_t starts = 0; // start positions of the map's players
        std::int32_t fields = 0;
        std::int32_t reveals = 0;
        std::int32_t marchOrders = 0; // of groups at the start, those of groups that are cut included
        std::int32_t defencePositions = 0;
        std::int32_t flags = 0; // flag points of barracks that stay
        // Start and attack positions of computer players that are moved onto the new edge.
        std::int32_t movedAiPositions = 0;

        friend bool operator==(const ResizeLoss&, const ResizeLoss&) = default;
    };

    // `houses` is the table the map's house types index. The new sides need not be valid ones.
    [[nodiscard]] ResizeLoss resizeLoss(const content::MapDocument& document, const MapResize& by,
                                        const data::HouseTypeTable& houses);

    // The map with its sides moved. Everything keeps its place on the ground, so positions change by
    // (by.left, by.top). Added ground continues the ground kind and height of the nearest tile of the old
    // edge (under a mountain or coal, the ground beneath it) with nothing on it. A house of which a tile
    // is cut off goes whole; units, fields, start positions, defence positions, march orders and reveals
    // go with their tile (a reveal's centre), a group with its last member; players stay. The computer
    // players' start and attack positions move onto the nearest place left instead. Start positions, march
    // targets, reveal centres and computer start positions may lie on the last vertex column or row, and
    // stay there. Actions of events that name a cut tile are dropped. Growing and then cutting the same
    // tiles gives the map back.
    // Precondition: both new sides are within 1..sim::Terrain::kMaxEdge.
    [[nodiscard]] content::MapDocument resizedMap(const content::MapDocument& document, const MapResize& by,
                                                  const EditRules& rules);

    // The base and every layer with their sides moved as resizedMap() moves a map's, so that the result
    // composes to the resized map. Precondition: `by` leaves sides within 1..sim::Terrain::kMaxEdge.
    [[nodiscard]] LayerStack resizedLayers(const LayerStack& stack, const MapResize& by);

}
