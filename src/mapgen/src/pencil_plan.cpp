#include "pencil_work.hpp"

#include <algorithm>
#include <utility>

namespace kr::mapgen::pencil {

    namespace detail {

        void drawIntent(Plan& plan) {
            core::RandomStream random = stream(plan, 1, 0);
            Intent& intent = plan.intent;
            const std::int32_t lead = random.below(1000);
            intent.lead = lead < 400 ? Lead::River : lead < 800 ? Lead::Range : Lead::Both;
            intent.manner = random.below(2) == 0 ? Manner::Tight : Manner::Broad;
            const bool evenRiver = random.below(2) == 0;
            intent.firstKind = intent.lead == Lead::River || (intent.lead == Lead::Both && evenRiver)
                                   ? LineKind::River
                                   : LineKind::Range;
            const std::int32_t narrowest = intent.manner == Manner::Tight ? 6 : 8;
            intent.gapWidth = random.between(narrowest, narrowest + 2);
            intent.calm = random.between(0, 1000);
            intent.rangeWidth = random.between(7, 11);
        }

    }

    Plan composePlan(const Settings& settings, const Numbers& numbers) {
        detail::Work work;
        Plan& plan = work.plan;
        plan.settings = settings;
        const auto within = [](std::int32_t value, std::int32_t low, std::int32_t high) {
            return value >= low && value <= high;
        };
        if (!within(settings.width, 96, 256) || !within(settings.height, 96, 256) ||
            !within(settings.players, 2, 12)) {
            plan.failures.emplace_back("refused: size 96..256 and players 2..12");
            return std::move(work.plan);
        }
        if (settings.width * settings.height < 3500 * settings.players) {
            plan.failures.emplace_back("refused: map too small for the players");
            return std::move(work.plan);
        }
        plan.cellsWide = (settings.width + kCellTiles - 1) / kCellTiles;
        plan.cellsHigh = (settings.height + kCellTiles - 1) / kCellTiles;
        plan.cells.assign(static_cast<std::size_t>(plan.cellsWide * plan.cellsHigh), {});

        detail::drawIntent(plan);
        if (detail::placeFirstLineAndSettlements(work) && detail::placeLaterLineAndMines(work, numbers) &&
            detail::placePlaces(work)) {
            detail::floodRegions(plan);
        }
        return std::move(work.plan);
    }

}
