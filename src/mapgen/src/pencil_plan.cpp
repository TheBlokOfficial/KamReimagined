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

    namespace {

        // One attempt with the plan's draws, from an empty plan.
        Plan composeOnce(detail::Work work, const Numbers& numbers) {
            Plan& plan = work.plan;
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
                detail::measurePlan(plan);
            }
            return std::move(work.plan);
        }

        // The stage a failure names.
        std::int32_t stageOf(const std::string& failure) {
            std::int32_t stage = 0;
            for (std::size_t i = 6; i < failure.size() && failure[i] >= '0' && failure[i] <= '9'; ++i) {
                stage = stage * 10 + (failure[i] - '0');
            }
            return stage;
        }

        // Whether the failed plan `a` came nearer to passing than `b`: further through the stages, then
        // with fewer measures missed.
        bool nearer(const Plan& a, const Plan& b) {
            const auto missed = [](const Plan& plan) {
                return std::ranges::count_if(plan.failures,
                                             [](const std::string& f) { return stageOf(f) >= 9; });
            };
            const std::int32_t first = stageOf(a.failures.front());
            const std::int32_t second = stageOf(b.failures.front());
            return first != second ? first > second : missed(a) < missed(b);
        }

    }

    Plan composePlan(const Settings& settings, const Numbers& numbers, std::int32_t attempts) {
        Plan empty;
        empty.settings = settings;
        const auto within = [](std::int32_t value, std::int32_t low, std::int32_t high) {
            return value >= low && value <= high;
        };
        if (!within(settings.width, 96, 256) || !within(settings.height, 96, 256) ||
            !within(settings.players, 2, 12)) {
            empty.failures.emplace_back("refused: size 96..256 and players 2..12");
            return empty;
        }
        if (settings.width * settings.height < kTilesPerPlayer * settings.players) {
            empty.failures.emplace_back("refused: map too small for the players");
            return empty;
        }
        empty.cellsWide = (settings.width + kCellTiles - 1) / kCellTiles;
        empty.cellsHigh = (settings.height + kCellTiles - 1) / kCellTiles;
        empty.cells.assign(static_cast<std::size_t>(empty.cellsWide * empty.cellsHigh), {});

        constexpr std::int32_t kInARow = 4; // failures at a stage before the one before it draws again
        std::array<std::int32_t, 5> failed{};
        Plan best;
        for (std::int32_t attempt = 0; attempt < std::max(attempts, 1); ++attempt) {
            empty.attempt = attempt;
            Plan plan = composeOnce({.plan = empty, .homes = {}}, numbers);
            if (plan.failures.empty()) {
                return plan;
            }
            // Stages 5 to 8 draw nothing that decides where things go, and what stage 9 and the measures
            // miss comes from the same ground, so all of them draw the places again.
            auto stage = static_cast<std::size_t>(std::clamp(stageOf(plan.failures.front()), 2, 10));
            stage = std::min<std::size_t>(stage, 4);
            while (stage > 2 && ++failed[stage] == kInARow) {
                --stage;
            }
            std::fill(failed.begin() + static_cast<std::ptrdiff_t>(stage) + 1, failed.end(), 0);
            ++empty.draws[stage - 1];
            std::fill(empty.draws.begin() + static_cast<std::ptrdiff_t>(stage), empty.draws.end(), 0U);
            if (best.failures.empty() || nearer(plan, best)) {
                best = std::move(plan);
            }
        }
        return best;
    }
}
