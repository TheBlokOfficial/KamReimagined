#pragma once

#include <kr/content/map_document.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace kr::mapdoc {

    // The bytes of one tile of the document's terrain, as sim::Terrain stores them.
    struct TileState {
        std::uint8_t object = sim::Terrain::kNoObject;
        std::uint8_t overlay = 0; // sim::TileOverlay
        std::uint8_t lock = 0;    // sim::TileLock
        std::uint8_t tileBase = sim::kTileBaseNone;
        std::uint8_t mineSite = 0;
        std::uint8_t deposit = sim::kDepositNone;

        friend bool operator==(const TileState&, const TileState&) = default;
    };

    // A tile a stroke wrote, with its state before the stroke's first write and after its last one.
    struct TileChange {
        std::uint32_t tile = 0; // row-major
        TileState before;
        TileState after;
    };

    // What a consumer of the document must redo after an edit.
    struct Change {
        sim::TerrainDirty terrain;    // vertex rect and mask, not widened; a tile marks its top left vertex
        bool removedEntities = false; // the display world must be rebuilt
    };

    // One press-to-release of editing, and the only way to write the document. Made by
    // EditorDocument::beginStroke().
    class Stroke {
    public:
        Stroke(const Stroke&) = delete;
        Stroke& operator=(const Stroke&) = delete;
        Stroke(Stroke&&) = default;
        Stroke& operator=(Stroke&&) = default;
        ~Stroke() = default;

        [[nodiscard]] const content::MapDocument& data() const noexcept { return *m_data; }
        [[nodiscard]] const EditRules& rules() const noexcept { return *m_rules; }
        // Precondition: (x, y) is a tile of the map.
        [[nodiscard]] TileState tile(std::int32_t x, std::int32_t y) const noexcept;
        // Writes the tile. Preconditions: (x, y) is a tile of the map and every byte is valid for the
        // sim::Terrain setter that takes it.
        void setTile(std::int32_t x, std::int32_t y, const TileState& state);
        // The changes since the last call. Also clears the document terrain's write journals.
        [[nodiscard]] Change takeChange();

    private:
        friend class EditorDocument;

        Stroke(content::MapDocument& data, const EditRules& rules) : m_data(&data), m_rules(&rules) {}

        void write(std::int32_t x, std::int32_t y, const TileState& state);
        // Gives every written tile its state from before the stroke.
        void revert();

        content::MapDocument* m_data;
        const EditRules* m_rules;
        std::vector<TileChange> m_tiles;                        // in order of first write
        std::unordered_map<std::uint32_t, std::size_t> m_index; // tile -> place in m_tiles
        Change m_change;
    };

}
