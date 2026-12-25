#include "pencil_work.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace kr::mapgen::pencil {

    namespace detail {

        std::vector<std::uint8_t> wayCells(const Plan& plan) {
            std::vector<std::uint8_t> passed(plan.cells.size(), 0);
            for (const Way& way : plan.ways) {
                for (std::size_t i = 1; i < way.points.size(); ++i) {
                    const Point a = way.points[i - 1];
                    const Point b = way.points[i];
                    // Under half a tile apart, so that no cell the leg runs through is stepped over.
                    const std::int32_t steps = (std::abs(b.x - a.x) + std::abs(b.y - a.y)) / (kSub / 2) + 1;
                    for (std::int32_t s = 0; s <= steps; ++s) {
                        const Point at{a.x + (b.x - a.x) * s / steps, a.y + (b.y - a.y) * s / steps};
                        passed[static_cast<std::size_t>(cellAt(plan, at))] = 1;
                    }
                }
            }
            return passed;
        }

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
            core::RandomStream mountains = stream(plan, 1, 1);
            intent.mountainReach = mountains.between(4, 28);
            intent.mountainBend = mountains.between(-10, 12);
            intent.mountainArm = mountains.between(0, 700);
            intent.mountainSplit = mountains.below(8) == 0;

            // Troops wade a marsh, so a map of wide ways has one more often.
            core::RandomStream marsh = stream(plan, 1, 2);
            intent.marsh = marsh.below(1000) < (intent.manner == Manner::Broad ? 400 : 200);

            // A larger map holds more long lines, and many players are not parted by one.
            const std::int32_t area = plan.settings.width * plan.settings.height;
            const std::int32_t one = area < 20000 ? 500 : area < 36000 ? 250 : 100;
            const std::int32_t upToTwo = area < 20000 ? 900 : area < 36000 ? 750 : 500;
            const std::int32_t count = random.below(1000);
            intent.lineCount = count < one ? 1 : count < upToTwo ? 2 : 3;
            if (intent.lead == Lead::Both || plan.settings.players >= 8) {
                intent.lineCount = std::max(intent.lineCount, 2);
            }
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
        if (detail::placeFirstLineAndSettlements(work) && detail::placeLaterLineAndMines(work) &&
            detail::placePlaces(work)) {
            detail::settlePockets(work);
            detail::floodRegions(plan);

            detail::giveLineTasks(work);
            detail::planWays(plan);
            detail::finishCourses(work);
            detail::layWays(plan);
            // A start without its quarters is reported in the plan's failures.
            static_cast<void>(detail::layQuarters(work, numbers, detail::wayCells(plan)));
        }
        return std::move(work.plan);
    }

}
