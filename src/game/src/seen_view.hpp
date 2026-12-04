#pragma once

#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace kr::game {

    // The tiles whose entry differs between two sorted memories: in one only, or in both with other content.
    // Ascending, appended to `out`.
    void changedSeenTiles(std::span<const sim::SeenTile> before, std::span<const sim::SeenTile> after,
                          std::vector<std::uint32_t>& out);

    // The same for vertex memories.
    void changedSeenVertices(std::span<const sim::SeenVertex> before, std::span<const sim::SeenVertex> after,
                             std::vector<std::uint32_t>& out);

    // What the viewing hand sees of the map objects, overlays, locks, deposits and fields (ADR-0029
    // seenTiles): the live planes patched by the hand's memory entries. It exists only while the hand has
    // entries (dynamic fog); otherwise view() and fields() are the live ones and nothing is copied. Once
    // built it stays in step by patching only what changed: the entries that appeared, changed or went
    // (update), the tiles of a tick's dirty area (syncDirty) and the tiles on screen (syncRect), since object
    // and lock changes that keep passability are not in the dirty area. Vertex heights and kinds are patched
    // the same way from the vertex memory. Tile bases stay live.
    class SeenTerrainView {
    public:
        // What an update changed: the tiles and the vertices, each empty for none.
        struct Change {
            render::TileRect tiles;
            sim::VertexRect vertices;

            [[nodiscard]] bool empty() const noexcept { return tiles.empty() && vertices.empty(); }
        };

        // Follows `hand`'s entries since the last call.
        Change update(const sim::World& world, std::uint8_t hand);
        // Takes the live state of the tiles `dirty` covers (and a tile around), under the entries.
        void syncDirty(const sim::World& world, const sim::TerrainDirty& dirty);
        // Takes the live state of the tiles of `rect` under the entries.
        void syncRect(const sim::World& world, render::TileRect rect);

        [[nodiscard]] sim::TerrainView view(const sim::World& world) const;
        // The field registry as the hand sees it, by ascending tile.
        [[nodiscard]] std::span<const sim::FieldEntry> fields(const sim::World& world) const;

    private:
        void rebuildFields(const sim::World& world);
        void syncVertices(const sim::World& world, const sim::VertexRect& rect);

        bool m_active = false;
        std::vector<sim::SeenTile> m_entries; // the memory the planes are patched with
        std::vector<sim::SeenVertex> m_vertexEntries;
        std::vector<std::uint8_t> m_heights;
        std::vector<std::uint8_t> m_kinds;
        std::vector<std::uint8_t> m_objects;
        std::vector<std::uint8_t> m_overlays;
        std::vector<std::uint8_t> m_locks;
        std::vector<std::uint8_t> m_deposits;
        std::vector<sim::FieldEntry> m_fields;
    };

}
