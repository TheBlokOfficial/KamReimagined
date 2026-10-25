#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/unit.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kr::sim {

    // Which unit holds each tile (ADR-0008 point 2, as changed by ADR-0009 pkt 1): Pool<Unit> slot + 1,
    // 0 = free. A unit holds its reserved tile Unit::next, so the tile a stepping unit leaves is free at
    // once. A slot, not an EntityId, because only World changes it, together with the pool. Derived from
    // the units, so never saved or hashed: World rebuilds it after a load and compares it with a rebuild in
    // debug.
    class UnitOccupancy {
    public:
        UnitOccupancy() = default;
        UnitOccupancy(std::int32_t width, std::int32_t height);

        // Fills the grid from every unit of `units` (Alive and Dying). Returns false when a unit's next tile
        // is outside the grid or another unit's; the grid is then incomplete.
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

    // Map vertices crossed by diagonal steps (ADR-0009 pkt 1): a step between two diagonal tiles crosses
    // their shared corner, and a step along the other diagonal of that corner must wait, or the two units
    // would pass through each other. In use from the start of the step until its arrival is processed
    // (tile != next), except while an animal's U-turn has only reserved its tile (step == 0, Unit). A melee
    // fighter holds the vertex towards a diagonal opponent the same way (ADR-0011 pkt 5), from its
    // FightAction's vertex fields. Derived like UnitOccupancy: never saved or hashed.
    class VertexOccupancy {
    public:
        // The two diagonals through a vertex.
        enum class Diagonal : std::uint8_t {
            NwSe,
            NeSw,
        };

        VertexOccupancy() = default;
        // Vertices of a width x height tile map.
        VertexOccupancy(std::int32_t width, std::int32_t height);

        // Fills the grid from every stepping unit and every melee fighter holding a vertex of `units` (Alive
        // and Dying). Returns false when a step or a hold leaves the grid or two of them use one vertex along
        // different diagonals.
        bool rebuild(const Pool<Unit>& units);

        // Precondition for the members below: `from` and `to` are diagonal neighbours inside the map.
        // False when a step along the other diagonal crosses their shared vertex.
        [[nodiscard]] bool canCross(TilePos from, TilePos to) const noexcept;
        void enter(TilePos from, TilePos to) noexcept;
        void leave(TilePos from, TilePos to) noexcept;

        // The shared corner of two diagonal tiles: vertex (x, y) is the top-left corner of tile (x, y).
        [[nodiscard]] static TilePos vertexOf(TilePos from, TilePos to) noexcept;
        [[nodiscard]] static Diagonal diagonalOf(TilePos from, TilePos to) noexcept;
        // A use of `vertex` without a step, a fighter's (precondition: a vertex of the map). False when the
        // vertex is in use along the other diagonal.
        [[nodiscard]] bool canHold(TilePos vertex, Diagonal diagonal) const noexcept;
        void hold(TilePos vertex, Diagonal diagonal) noexcept;
        void release(TilePos vertex, Diagonal diagonal) noexcept;

        friend bool operator==(const VertexOccupancy&, const VertexOccupancy&) = default;

    private:
        // Steps crossing one vertex, by diagonal; only steps along the same diagonal share a vertex (two
        // units swapping tiles).
        struct Uses {
            std::uint8_t nwSe = 0;
            std::uint8_t neSw = 0;

            friend bool operator==(const Uses&, const Uses&) = default;
        };

        [[nodiscard]] std::size_t indexOf(TilePos vertex) const noexcept {
            return static_cast<std::size_t>(vertex.y) * static_cast<std::size_t>(m_vertexWidth) +
                   static_cast<std::size_t>(vertex.x);
        }

        std::int32_t m_vertexWidth = 0;
        std::vector<Uses> m_uses;
    };

}
