#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/unit.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // Which unit stands on each tile (ADR-0008 point 2): Pool<Unit> slot + 1, 0 = free. A slot, not an
    // EntityId, because only World changes it, together with the pool. Derived from the units' tiles, so
    // never saved or hashed: World rebuilds it after a load and compares it with a rebuild in debug.
    class UnitOccupancy {
    public:
        UnitOccupancy() = default;
        UnitOccupancy(std::int32_t width, std::int32_t height);

        // Fills the grid from every unit of `units` (Alive and Dying). Returns false when a unit stands
        // outside the grid or on another unit's tile; the grid is then incomplete.
        bool rebuild(const Pool<Unit>& units);

        [[nodiscard]] bool contains(TilePos tile) const noexcept {
            return tile.x >= 0 && tile.y >= 0 && tile.x < m_width && tile.y < m_height;
        }

        // Precondition for the accessors below: contains(tile).
        [[nodiscard]] bool isFree(TilePos tile) const noexcept { return m_slots[index(tile)] == 0; }
        // Pool<Unit> slot + 1 of the unit on `tile`, 0 when free.
        [[nodiscard]] std::uint32_t occupantAt(TilePos tile) const noexcept { return m_slots[index(tile)]; }
        void place(TilePos tile, std::uint32_t slot) noexcept { m_slots[index(tile)] = slot + 1; }
        void clear(TilePos tile) noexcept { m_slots[index(tile)] = 0; }

        friend bool operator==(const UnitOccupancy&, const UnitOccupancy&) = default;

    private:
        [[nodiscard]] std::size_t index(TilePos tile) const noexcept {
            return static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(m_width) +
                   static_cast<std::size_t>(tile.x);
        }

        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        std::vector<std::uint32_t> m_slots;
    };

}
