#include <kr/sim/occupancy.hpp>

#include <algorithm>
#include <variant>

namespace kr::sim {

    UnitOccupancy::UnitOccupancy(std::int32_t width, std::int32_t height)
        : m_width(width), m_height(height),
          m_slots(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0) {
    }

    bool UnitOccupancy::rebuild(const Pool<Unit>& units) {
        std::fill(m_slots.begin(), m_slots.end(), 0U);
        bool valid = true;
        units.forEach([&](EntityId<Unit> id, const Unit& unit) {
            // A unit inside a house holds no tile (World::enterHouse).
            if (unit.insideHouse) {
                return;
            }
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
            if (!valid || unit.insideHouse) {
                return;
            }
            const auto* fight = std::get_if<FightAction>(&unit.action);
            if (fight != nullptr && fight->vertexKind != 0) {
                const TilePos vertex = fight->vertex;
                const auto diagonal = static_cast<Diagonal>(fight->vertexKind - 1);
                // An inner vertex, the corner of two diagonal tiles of the map.
                if (vertex.x < 1 || vertex.y < 1 || vertex.x >= m_vertexWidth - 1 ||
                    indexOf(vertex) + static_cast<std::size_t>(m_vertexWidth) >= m_uses.size() ||
                    !canHold(vertex, diagonal)) {
                    valid = false;
                    return;
                }
                hold(vertex, diagonal);
            }
            if (unit.step == 0 || unit.tile.x == unit.next.x || unit.tile.y == unit.next.y) {
                return;
            }
            const TilePos low{std::min(unit.tile.x, unit.next.x), std::min(unit.tile.y, unit.next.y)};
            const TilePos high{std::max(unit.tile.x, unit.next.x), std::max(unit.tile.y, unit.next.y)};
            const bool inside = low.x >= 0 && low.y >= 0 && high.x < m_vertexWidth - 1 &&
                                indexOf(vertexOf(unit.tile, unit.next)) < m_uses.size();
            if (!inside || !canCross(unit.tile, unit.next)) {
                valid = false;
                return;
            }
            enter(unit.tile, unit.next);
        });
        return valid;
    }

    bool VertexOccupancy::canCross(TilePos from, TilePos to) const noexcept {
        return canHold(vertexOf(from, to), diagonalOf(from, to));
    }

    void VertexOccupancy::enter(TilePos from, TilePos to) noexcept {
        hold(vertexOf(from, to), diagonalOf(from, to));
    }

    void VertexOccupancy::leave(TilePos from, TilePos to) noexcept {
        release(vertexOf(from, to), diagonalOf(from, to));
    }

    bool VertexOccupancy::canHold(TilePos vertex, Diagonal diagonal) const noexcept {
        const Uses& uses = m_uses[indexOf(vertex)];
        return (diagonal == Diagonal::NwSe ? uses.neSw : uses.nwSe) == 0;
    }

    void VertexOccupancy::hold(TilePos vertex, Diagonal diagonal) noexcept {
        Uses& uses = m_uses[indexOf(vertex)];
        ++(diagonal == Diagonal::NwSe ? uses.nwSe : uses.neSw);
    }

    void VertexOccupancy::release(TilePos vertex, Diagonal diagonal) noexcept {
        Uses& uses = m_uses[indexOf(vertex)];
        --(diagonal == Diagonal::NwSe ? uses.nwSe : uses.neSw);
    }

    // Two diagonal tiles share the corner at the larger of their coordinates.
    TilePos VertexOccupancy::vertexOf(TilePos from, TilePos to) noexcept {
        return {std::max(from.x, to.x), std::max(from.y, to.y)};
    }

    VertexOccupancy::Diagonal VertexOccupancy::diagonalOf(TilePos from, TilePos to) noexcept {
        return (to.x - from.x) == (to.y - from.y) ? Diagonal::NwSe : Diagonal::NeSw;
    }

}
