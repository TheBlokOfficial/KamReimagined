#include <kr/sim/occupancy.hpp>

#include <algorithm>

namespace kr::sim {

    UnitOccupancy::UnitOccupancy(std::int32_t width, std::int32_t height)
        : m_width(width), m_height(height),
          m_slots(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0) {
    }

    bool UnitOccupancy::rebuild(const Pool<Unit>& units) {
        std::fill(m_slots.begin(), m_slots.end(), 0U);
        bool valid = true;
        units.forEach([&](EntityId<Unit> id, const Unit& unit) {
            if (!contains(unit.next) || !isFree(unit.next)) {
                valid = false;
                return;
            }
            place(unit.next, id.slot);
        });
        return valid;
    }

    VertexOccupancy::VertexOccupancy(std::int32_t width, std::int32_t height)
        : m_vertexWidth(width + 1),
          m_uses(static_cast<std::size_t>(width + 1) * static_cast<std::size_t>(height + 1)) {
    }

    bool VertexOccupancy::rebuild(const Pool<Unit>& units) {
        std::fill(m_uses.begin(), m_uses.end(), Uses{});
        bool valid = true;
        units.forEach([&](EntityId<Unit> /*id*/, const Unit& unit) {
            if (!valid || unit.step == 0 || unit.tile.x == unit.next.x || unit.tile.y == unit.next.y) {
                return;
            }
            const TilePos low{std::min(unit.tile.x, unit.next.x), std::min(unit.tile.y, unit.next.y)};
            const TilePos high{std::max(unit.tile.x, unit.next.x), std::max(unit.tile.y, unit.next.y)};
            const bool inside = low.x >= 0 && low.y >= 0 && high.x < m_vertexWidth - 1 &&
                                vertexIndex(unit.tile, unit.next) < m_uses.size();
            if (!inside || !canCross(unit.tile, unit.next)) {
                valid = false;
                return;
            }
            enter(unit.tile, unit.next);
        });
        return valid;
    }

    bool VertexOccupancy::canCross(TilePos from, TilePos to) const noexcept {
        const Uses& uses = m_uses[vertexIndex(from, to)];
        return (diagonalOf(from, to) == Diagonal::NwSe ? uses.neSw : uses.nwSe) == 0;
    }

    void VertexOccupancy::enter(TilePos from, TilePos to) noexcept {
        Uses& uses = m_uses[vertexIndex(from, to)];
        ++(diagonalOf(from, to) == Diagonal::NwSe ? uses.nwSe : uses.neSw);
    }

    void VertexOccupancy::leave(TilePos from, TilePos to) noexcept {
        Uses& uses = m_uses[vertexIndex(from, to)];
        --(diagonalOf(from, to) == Diagonal::NwSe ? uses.nwSe : uses.neSw);
    }

    // Vertex (x, y) is the top-left corner of tile (x, y), so two diagonal tiles share the corner at the
    // larger of their coordinates.
    std::size_t VertexOccupancy::vertexIndex(TilePos from, TilePos to) const noexcept {
        return static_cast<std::size_t>(std::max(from.y, to.y)) * static_cast<std::size_t>(m_vertexWidth) +
               static_cast<std::size_t>(std::max(from.x, to.x));
    }

    VertexOccupancy::Diagonal VertexOccupancy::diagonalOf(TilePos from, TilePos to) noexcept {
        return (to.x - from.x) == (to.y - from.y) ? Diagonal::NwSe : Diagonal::NeSw;
    }

}
