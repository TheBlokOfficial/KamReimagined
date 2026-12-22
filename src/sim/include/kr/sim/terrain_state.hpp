#pragma once

#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>
#include <kr/sim/walk_connect.hpp>

#include <cstdint>
#include <span>

namespace kr::sim {

    class World;

    // The terrain with what derives from it. Every write goes through a mutator, which records what consumers
    // must redo. Two rects: `pending` holds changes the passability cache does not cover yet, `report` holds
    // changes not yet published to consumers. Deterministic; only the Terrain is saved state.
    // Mutators have the coordinate and value preconditions of the Terrain setter, return whether the stored
    // value changed, and do nothing when it is equal (markField is the exception). Vertex mutators mark
    // vertex (x, y), tile mutators mark the tile's top-left vertex (x, y).
    class TerrainState {
    public:
        // The cache is empty until rebuild(); settle(), settleNow() and setCropField() require it.
        TerrainState(Terrain terrain, PassabilityRules rules);

        [[nodiscard]] const Terrain& terrain() const noexcept { return m_terrain; }
        [[nodiscard]] TerrainView view() const noexcept { return m_terrain.view(); }
        [[nodiscard]] const PassabilityRules& rules() const noexcept { return m_rules; }
        [[nodiscard]] const PassabilityCache& passability() const noexcept { return m_passability; }
        [[nodiscard]] const TerrainDirty& pending() const noexcept { return m_pending; }
        // Settled and report-only changes, not yet published.
        [[nodiscard]] const TerrainDirty& report() const noexcept { return m_report; }
        // The changes published last.
        [[nodiscard]] const TerrainDirty& reported() const noexcept { return m_reported; }

        // Each marks `pending`.
        bool setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;
        bool setKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept;
        bool setOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept;
        bool setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept;
        // Marks no dirty rect: nothing derived from the terrain reads the owner.
        bool setRoadOwner(std::int32_t x, std::int32_t y, std::uint8_t owner) noexcept;
        // The ground under the surface (Terrain::groundAt, targetAt). Neither marks a dirty rect: nothing
        // derived from the terrain reads them.
        bool setGround(std::int32_t x, std::int32_t y, TerrainKind ground) noexcept;
        bool setTarget(std::int32_t x, std::int32_t y, std::uint8_t target) noexcept;
        // Marks `pending` with Field whether or not anything changed.
        void markField(std::int32_t x, std::int32_t y) noexcept;
        // Sets a cache input only and marks nothing. `tile` is row-major.
        void setCropField(std::uint32_t tile, bool crop) noexcept;
        // Marks `pending` with Object only when allBlocked or diagonalBlocked differs between the two
        // objects.
        bool setTreeObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept;
        // Marks `report` with Object; the caller updates the cache with settleNow().
        bool setObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept;
        // Each marks `report` with Lock. After setLock and setTileBase the caller updates the cache with
        // settleNow() over the written tiles; settle() does not cover these writes.
        bool setLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept;
        bool setTileBase(std::int32_t x, std::int32_t y, std::uint8_t base) noexcept;
        bool setMineSite(std::int32_t x, std::int32_t y, std::uint8_t site) noexcept;

        // False when `pending` is empty. Else updates the cache over the tiles around the pending vertices,
        // moves `pending` into `report` and returns true, whether or not passability changed.
        bool settle();
        // Updates the cache over the tiles of `rect`; touches no dirty rect.
        void settleNow(TileRect rect);
        // Full cache rebuild with the terrain's heights; `cropTiles` are the row-major crop-field tiles.
        void rebuild(std::span<const std::uint32_t> cropTiles);
        // Drops the terrain's tile and vertex change journals.
        void clearJournals() noexcept;
        // Publishes `report` as reported() and empties it. Precondition: `pending` is empty.
        void publishReport() noexcept;
        // Publishes the whole map with Height, Kind and Overlay, as after a load; `report` is untouched.
        void publishAll() noexcept;
        // publishReport() and clearJournals(); returns reported(). Precondition: `pending` is empty.
        TerrainDirty commit() noexcept;

    private:
        friend class World;
        // Save and load.
        [[nodiscard]] Terrain& archiveTerrain() noexcept { return m_terrain; }
        [[nodiscard]] const Terrain& archiveTerrain() const noexcept { return m_terrain; }

        Terrain m_terrain;
        PassabilityRules m_rules;
        PassabilityCache m_passability;
        TerrainDirty m_pending;
        TerrainDirty m_report;
        TerrainDirty m_reported;
    };

}
