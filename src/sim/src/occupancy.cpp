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
            if (!contains(unit.tile) || !isFree(unit.tile)) {
                valid = false;
                return;
            }
            place(unit.tile, id.slot);
        });
        return valid;
    }

}
