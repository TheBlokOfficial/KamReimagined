#pragma once

#include <kr/data/house_types.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/pool.hpp>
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
        // Far above any KaM map: a house covers at least 2 tiles plus a free ring.
        static constexpr std::uint32_t kMaxHouses = 65535;

        // `houseTypes` defines every house type this world can hold (plans, entrances); without it the
        // world holds no houses.
        explicit World(Terrain terrain, data::HouseTypeTable houseTypes = {});

        // Collected for the next tick().
        void enqueue(const Command& command);

        void tick();

        // Number of completed ticks; ticks are numbered from 1, so this is also the number of the last tick.
        [[nodiscard]] std::uint32_t tickCount() const noexcept { return m_tick; }

        [[nodiscard]] const Terrain& terrain() const noexcept { return m_terrain; }
        [[nodiscard]] TerrainView terrainView() const noexcept { return m_terrain.view(); }

        [[nodiscard]] const data::HouseTypeTable& houseTypes() const noexcept { return m_houseTypes; }
        // Iterated by slot (Pool::forEach), so the order never depends on addresses.
        [[nodiscard]] const Pool<House>& houses() const noexcept { return m_houses; }

        // The only way a finished house enters the world (ADR-0007 point 2): locks its plan tiles inside the
        // map as House and adds it, keeping "tile locked House <=> a house covers it". Does not check the
        // place, change heights or overlays: callers (mission import, later construction) do. Returns the
        // empty id for an unknown type or a full pool, and then changes nothing.
        EntityId<House> insertBuiltHouse(std::uint8_t type, std::uint8_t owner, std::int32_t x,
                                         std::int32_t y);

        // Terrain changes of the last tick(); empty before the first tick and after a tick that changed
        // nothing.
        [[nodiscard]] const TerrainDirty& lastTerrainDirty() const noexcept { return m_lastTerrainDirty; }

        // Archive description (core/archive.hpp), instantiated in world.cpp for SaveArchive, LoadArchive and
        // HashArchive: the tick count, the terrain and the houses. Queued commands and the last dirty report
        // are not state: a successful load drops the queue and reports the whole map dirty (every vertex,
        // every mask bit), so consumers rebuild through the usual dirty path. A failed load leaves `self`
        // unchanged.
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
        data::HouseTypeTable m_houseTypes; // definitions, not state: neither saved nor hashed
        Pool<House> m_houses{kMaxHouses};
        std::uint32_t m_tick = 0;
        std::vector<Command> m_pending;
        TerrainDirty m_lastTerrainDirty;
    };

}
