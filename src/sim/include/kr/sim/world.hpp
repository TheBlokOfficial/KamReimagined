#pragma once

#include <kr/sim/command.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_dirty.hpp>

#include <cstdint>
#include <vector>

namespace kr::core {
    class StateHasher;
}

namespace kr::sim {

    // Owns the simulation state and advances it one tick at a time. Commands enqueued between ticks are
    // applied at the end of the next tick, in enqueue order (ADR-0002, point 3); their effect is visible
    // right after tick().
    class World {
    public:
        explicit World(Terrain terrain);

        // Collected for the next tick().
        void enqueue(const Command& command);

        void tick();

        // Number of completed ticks; ticks are numbered from 1, so this is also the number of the last tick.
        [[nodiscard]] std::uint32_t tickCount() const noexcept { return m_tick; }

        [[nodiscard]] const Terrain& terrain() const noexcept { return m_terrain; }
        [[nodiscard]] TerrainView terrainView() const noexcept { return m_terrain.view(); }

        // Terrain changes of the last tick(); empty before the first tick and after a tick that changed
        // nothing.
        [[nodiscard]] const TerrainDirty& lastTerrainDirty() const noexcept { return m_lastTerrainDirty; }

        // Archive description (core/archive.hpp), instantiated in world.cpp for SaveArchive, LoadArchive and
        // HashArchive: the tick count and the terrain. Queued commands and the last dirty report are not
        // state: a successful load drops the queue and reports the whole map dirty (every vertex, every mask
        // bit), so consumers rebuild through the usual dirty path. A failed load leaves `self` unchanged.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self);

        // Same as visit() with a HashArchive.
        void hashState(core::StateHasher& hasher) const noexcept;

    private:
        template <class Ar, class Self> static void visitFields(Ar& ar, Self& self);

        void apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept;
        void apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept;
        void apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept;

        void writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height, TerrainDirty& dirty) noexcept;

        Terrain m_terrain;
        std::uint32_t m_tick = 0;
        std::vector<Command> m_pending;
        TerrainDirty m_lastTerrainDirty;
    };

}
