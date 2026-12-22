#pragma once

#include <kr/mapdoc/editor_document.hpp>

#include <cstdint>
#include <optional>

namespace kr::mapdoc {

    // What a new map is made of.
    struct NewMap {
        std::int32_t width = 0;  // tiles, 1..sim::Terrain::kMaxEdge
        std::int32_t height = 0; // tiles, 1..sim::Terrain::kMaxEdge
        // None: flat grass with nothing on it. A value: the same ground with low hills, patches of moss and
        // pale grass and scattered full-grown trees, decided by the size and this seed alone. Every tile
        // without a tree stays walkable and connected to the others, and no slope is too steep for a house.
        // A map narrower than two tiles gets no trees.
        std::optional<std::uint64_t> varietySeed;
    };

    // The document of a new map, with no players, nothing to undo and nothing unsaved. What `rules` refers to
    // must outlive the document. Takes noticeable time on a large map with variety.
    [[nodiscard]] EditorDocument newMap(const NewMap& spec, const EditRules& rules);

}
