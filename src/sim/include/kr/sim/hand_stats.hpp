#pragma once

#include <kr/sim/house.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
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
    //
    // The result-row counters (ADR-0025 G5, mission-goals recon g5-map.md, in git history, "Counting rules")
    // only grow, so unlike houses and units they cannot be recounted from the entities. A hand unit's death
    // adds to its owner's lost and, when a hand killed it, to that hand's unitsKilled (no ally filter,
    // animals never). Only finished houses count as lost: the owner's demolition is self-demolished instead,
    // and another hand's destruction is also that hand's housesDestroyed. housesBuilt counts completed sites,
    // not placed houses; citizensTrained the school's graduates; warriorsEquipped the barracks' warriors; and
    // warfareProduced every `arms` ware (wares.json) a house makes. Nothing dismisses citizens yet.
    // waresProduced counts every ware a house makes, by ware id, for the Resources chart (ADR-0025 G6);
    // market trades are not production.
    struct HandStats {
        std::vector<HouseStats> houses; // by house type id, one per type of the world
        std::vector<UnitStats> units;   // by unit type id, one per type of the world
        std::uint32_t citizensLost = 0;
        std::uint32_t warriorsLost = 0;
        std::uint32_t unitsKilled = 0;
        std::uint32_t citizensTrained = 0;
        std::uint32_t warriorsEquipped = 0;
        std::uint32_t housesBuilt = 0;
        std::uint32_t housesLost = 0;
        std::uint32_t housesDestroyed = 0;
        std::uint32_t housesSelfDemolished = 0;
        std::uint32_t warfareProduced = 0;
        std::array<std::uint32_t, kWareCount> waresProduced{};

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
            ar.value(self.citizensLost);
            ar.value(self.warriorsLost);
            ar.value(self.unitsKilled);
            ar.value(self.citizensTrained);
            ar.value(self.warriorsEquipped);
            ar.value(self.housesBuilt);
            ar.value(self.housesLost);
            ar.value(self.housesDestroyed);
            ar.value(self.housesSelfDemolished);
            ar.value(self.warfareProduced);
            for (auto& produced : self.waresProduced) {
                ar.value(produced);
            }
        }
    };

    // Whether the hand has a house, a site or a unit: on tick 1, the mission's "enabled hand"
    // (mission-goals.md P3) that goals count and the charts follow.
    [[nodiscard]] inline bool hasHousesOrUnits(const HandStats& stats) noexcept {
        return std::ranges::any_of(stats.houses,
                                   [](const HouseStats& house) { return house.quantity + house.wip > 0; }) ||
               std::ranges::any_of(stats.units, [](const UnitStats& unit) { return unit.quantity > 0; });
    }

    // The most chart samples a world takes: 54 hours of play at the 30-tick period. Bounds what a corrupt
    // save can allocate; sampling stops there.
    inline constexpr std::uint32_t kMaxChartSamples = 65536;

    // A hand's results-chart history (ADR-0025 G6): one entry per sample in every series, appended by World
    // and never changed. Empty for a hand World does not chart.
    struct HandChart {
        std::vector<std::uint32_t> army;     // alive warriors
        std::vector<std::uint32_t> citizens; // alive citizens but recruits
        std::vector<std::uint32_t> houses;   // finished houses
        // HandStats::waresProduced at each sample: kWareCount entries per sample, sample after sample.
        std::vector<std::uint32_t> wares;

        [[nodiscard]] std::size_t size() const noexcept { return army.size(); }

        friend bool operator==(const HandChart&, const HandChart&) = default;
    };

}
