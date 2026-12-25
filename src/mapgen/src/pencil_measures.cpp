#include "pencil_work.hpp"

#include <algorithm>
#include <limits>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kWideBreak = 12; // tiles; a wider opening in a range is no narrow

        bool isNarrow(const Crossing& crossing) {
            return crossing.kind == CrossingKind::Bridge || crossing.kind == CrossingKind::Ford ||
                   crossing.kind == CrossingKind::Pass ||
                   (crossing.kind == CrossingKind::Break && crossing.width <= kWideBreak);
        }

        // Whether every pair of neighbouring enemies can walk to each other.
        bool enemiesMeet(const Plan& plan, std::span<const std::int32_t> area) {
            const auto at = [&](std::int32_t node) {
                return area[static_cast<std::size_t>(
                    cellAt(plan, plan.nodes[static_cast<std::size_t>(node)].centre))];
            };
            return std::ranges::all_of(plan.routes, [&](const Route& route) {
                return route.role != Role::Front || at(route.from) == at(route.to);
            });
        }

        void measureReach(Plan& plan) {
            const std::vector<std::int32_t> area = openAreas(plan);
            const auto at = [&](std::int32_t p) {
                return area[static_cast<std::size_t>(
                    cellAt(plan, plan.nodes[static_cast<std::size_t>(p)].centre))];
            };
            for (std::int32_t p = 1; p < plan.settings.players; ++p) {
                if (at(p) != at(0)) {
                    plan.failures.emplace_back("stage 10: a settlement cannot be reached");
                    return;
                }
            }
        }

        void measureWayRound(Plan& plan) {
            for (const Crossing& crossing : plan.crossings) {
                if (!isNarrow(crossing)) {
                    continue;
                }
                const std::vector<Cell> open = plan.cells;
                for (const std::int32_t c : crossing.cells) {
                    plan.cells[static_cast<std::size_t>(c)].closed = Closed::Line;
                }
                const bool met = enemiesMeet(plan, openAreas(plan));
                plan.cells = open;
                if (!met) {
                    plan.failures.emplace_back("stage 10: one narrow shuts the way between enemies");
                    return;
                }
            }
        }

        // Noted, not a failure. A settlement should be harder to close in than ground further out, which
        // draws its defender forward: closing its own borders takes a quarter more than the narrowest ground
        // beyond them.
        void measureClosing(Plan& plan) {
            constexpr std::int32_t kUnlimited = 1'000'000;
            const std::size_t nodes = plan.nodes.size();
            // Open width between each two regions, in tiles.
            std::vector<std::int32_t> width(nodes * nodes, 0);
            const std::int32_t wide = plan.cellsWide;
            const auto total = static_cast<std::int32_t>(plan.cells.size());
            const auto meet = [&](std::int32_t c, std::int32_t d) {
                const Cell& a = plan.cells[static_cast<std::size_t>(c)];
                const Cell& b = plan.cells[static_cast<std::size_t>(d)];
                if (a.closed == Closed::None && b.closed == Closed::None && a.region >= 0 && b.region >= 0 &&
                    a.region != b.region) {
                    const auto i = static_cast<std::size_t>(a.region);
                    const auto j = static_cast<std::size_t>(b.region);
                    width[i * nodes + j] += kCellTiles;
                    width[j * nodes + i] += kCellTiles;
                }
            };
            for (std::int32_t c = 0; c < total; ++c) {
                if (c % wide + 1 < wide) {
                    meet(c, c + 1);
                }
                if (c + wide < total) {
                    meet(c, c + wide);
                }
            }

            const auto players = static_cast<std::size_t>(plan.settings.players);
            bool held = true;
            for (std::size_t p = 0; p < players; ++p) {
                std::vector<std::int32_t> left = width;
                std::int32_t home = 0;
                for (std::size_t n = 0; n < nodes; ++n) {
                    home += width[p * nodes + n];
                    if (width[p * nodes + n] > 0) {
                        left[p * nodes + n] = kUnlimited;
                        left[n * nodes + p] = kUnlimited;
                    }
                }
                const auto enemy = [&](std::size_t n) {
                    return n < players && plan.nodes[n].team != plan.nodes[p].team;
                };
                // The smallest cut is the largest flow, found one augmenting path at a time.
                std::int32_t outer = 0;
                while (outer < kUnlimited) {
                    std::vector<std::size_t> came(nodes, nodes);
                    std::vector<std::size_t> open{p};
                    came[p] = p;
                    std::size_t end = nodes;
                    for (std::size_t i = 0; i < open.size() && end == nodes; ++i) {
                        for (std::size_t n = 0; n < nodes && end == nodes; ++n) {
                            if (came[n] == nodes && left[open[i] * nodes + n] > 0) {
                                came[n] = open[i];
                                open.push_back(n);
                                end = enemy(n) ? n : end;
                            }
                        }
                    }
                    if (end == nodes) {
                        break;
                    }
                    std::int32_t flow = kUnlimited;
                    for (std::size_t n = end; n != p; n = came[n]) {
                        flow = std::min(flow, left[came[n] * nodes + n]);
                    }
                    for (std::size_t n = end; n != p; n = came[n]) {
                        left[came[n] * nodes + n] -= flow;
                        left[n * nodes + came[n]] += flow;
                    }
                    outer += flow;
                }
                const bool parted = outer < kUnlimited;
                plan.measures.home.push_back(home);
                plan.measures.outer.push_back(parted ? outer : -1);
                held = held && parted && std::int64_t{home} * 4 >= std::int64_t{outer} * 5;
            }
            if (!held) {
                plan.notes.emplace_back("a start is no harder to close than ground further out");
            }
        }

    }

    void measurePlan(Plan& plan) {
        measureReach(plan);
        measureWayRound(plan);
        measureClosing(plan);
        // A start whose quarters found no ground has no town to measure; that is reported already.
        if (!plan.towns.empty() && !roomEnough(plan.towns)) {
            plan.failures.emplace_back("stage 10: not enough room for a town");
        }
    }

}