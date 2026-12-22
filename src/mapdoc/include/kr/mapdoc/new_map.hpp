#pragma once

#include <kr/mapdoc/editor_document.hpp>

#include <cstdint>

namespace kr::mapdoc {

    // What a new map is made of.
    struct NewMap {
        std::int32_t width = 0;  // tiles, 1..sim::Terrain::kMaxEdge
        std::int32_t height = 0; // tiles, 1..sim::Terrain::kMaxEdge
        std::uint64_t seed;      // of the uneven ground
    };

    // The document of a new map: grass with nothing on it, its vertices at slightly different low heights
    // that the size and seed alone decide. It has one player, nothing to undo and nothing unsaved. What
    // `rules` refers to must outlive the document.
    [[nodiscard]] EditorDocument newMap(const NewMap& spec, const EditRules& rules);

}
