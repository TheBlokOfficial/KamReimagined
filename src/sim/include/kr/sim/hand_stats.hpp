#pragma once

#include <cstdint>
#include <vector>

namespace kr::sim {

    // A hand's counters of one house type (economy-g5-market-panel.md ST1, ST2, ST6): completed houses,
    // plans and sites, and completed houses not closed for a worker.
    struct HouseStats {
        std::uint16_t quantity = 0;
        std::uint16_t wip = 0;
        std::uint16_t open = 0;

        friend bool operator==(const HouseStats&, const HouseStats&) = default;
    };

    // A hand's counters of one unit type (ST1, ST3, ST6): alive units, and units queued in its schools.
    struct UnitStats {
        std::uint16_t quantity = 0;
        std::uint16_t training = 0;

        friend bool operator==(const UnitStats&, const UnitStats&) = default;
    };

    // One hand's statistics (ST1), kept by World at the events they follow rather than by scanning.
    struct HandStats {
        std::vector<HouseStats> houses; // by house type id, one per type of the world
        std::vector<UnitStats> units;   // by unit type id, one per type of the world

        friend bool operator==(const HandStats&, const HandStats&) = default;

        // The sizes are the world's type counts, written once by World::visit, not here.
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            for (auto& house : self.houses) {
                ar.value(house.quantity);
                ar.value(house.wip);
                ar.value(house.open);
                ar.check(house.open <= house.quantity);
            }
            for (auto& unit : self.units) {
                ar.value(unit.quantity);
                ar.value(unit.training);
            }
        }
    };

}
