#include "pencil_work.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <queue>
#include <tuple>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kDraws = 32;
        constexpr std::int32_t kPlacesApart = 28;
        constexpr std::int32_t kOffLines = 10;
        constexpr std::int32_t kOffBoxes = 6;
        constexpr std::int32_t kOffEdge = 10;

        struct Ground {
            const Plan& plan;
            std::vector<std::vector<Sample>> lines{};
            std::vector<Box> boxes{};
            std::int32_t offSettlements = 0; // tiles

            [[nodiscard]] std::int32_t lineDistance(Point at) const {
                std::int32_t least = 1'000'000;
                for (const std::vector<Sample>& line : lines) {
                    least = std::min(least, edgeDistanceSub(line, at));
                }
                return least;
            }

            // Distance to the nearest settlement or, with `places`, place.
            [[nodiscard]] std::int32_t nodeDistance(Point at, NodeKind kind) const {
                std::int32_t least = 1'000'000;
                for (const Node& node : plan.nodes) {
                    if (node.kind == kind) {
                        least = std::min(least, distanceSub(node.centre, at));
                    }
                }
                return least;
            }

            [[nodiscard]] bool takesPlace(Point at) const {
                return at.x >= kOffEdge * kSub && at.y >= kOffEdge * kSub &&
                       at.x <= (plan.settings.width - kOffEdge) * kSub &&
                       at.y <= (plan.settings.height - kOffEdge) * kSub &&
                       plan.cells[static_cast<std::size_t>(cellAt(plan, at))].closed == Closed::None &&
                       nodeDistance(at, NodeKind::Place) >= kPlacesApart * kSub &&
                       nodeDistance(at, NodeKind::Settlement) >= offSettlements * kSub &&
                       lineDistance(at) >= kOffLines * kSub &&
                       std::ranges::all_of(boxes, [&](const Box& box) {
                           return boxDistanceSub(at, box) >= kOffBoxes * kSub;
                       });
            }
        };

    }

    bool placePlaces(Work& work) {
        Plan& plan = work.plan;
        Ground ground{.plan = plan, .offSettlements = std::max(28, plan.spacing * 3 / 5)};
        for (const Line& line : plan.lines) {
            ground.lines.push_back(samplesOf(line));
        }
        for (const Mass& mass : plan.masses) {
            ground.boxes.push_back(work.homes[static_cast<std::size_t>(mass.settlement)].box);
        }

        const std::int32_t players = plan.settings.players;
        const std::int32_t least = std::max(2, (players + 1) / 2);
        const std::int32_t most = 2 * players + 6;
        const std::int32_t wanted =
            std::clamp(plan.settings.width * plan.settings.height / 3000 - players, least, most);
        std::int32_t count = 0;
        const auto add = [&](Point at) {
            plan.nodes.push_back({.kind = NodeKind::Place, .centre = at});
            ++count;
        };
        for (std::int32_t i = 0; i < wanted; ++i) {
            core::RandomStream random = stream(plan, 4, i);
            for (std::int32_t draw = 0; draw < kDraws; ++draw) {
                const Point at{random.between(kOffEdge, plan.settings.width - kOffEdge) * kSub,
                               random.between(kOffEdge, plan.settings.height - kOffEdge) * kSub};
                if (ground.takesPlace(at)) {
                    add(at);
                    break;
                }
            }
        }
        if (count < least) {
            plan.failures.emplace_back("stage 4: no room for the places");
            return false;
        }

        // Open land that no settlement or place reaches gets one of its own.
        core::RandomStream random = stream(plan, 4, 1000);
        while (count < most) {
            std::vector<Point> empty;
            for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                const Point at = cellCentre(plan, c);
                if (ground.takesPlace(at) && ground.nodeDistance(at, NodeKind::Settlement) > 38 * kSub &&
                    ground.nodeDistance(at, NodeKind::Place) > 32 * kSub &&
                    ground.lineDistance(at) > 32 * kSub) {
                    empty.push_back(at);
                }
            }
            if (empty.empty()) {
                break;
            }
            add(empty[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(empty.size())))]);
        }
        return true;
    }

    namespace {

        void floodNodes(Plan& plan) {
            // Cost, node, cell: the order settles ties by node index.
            using Reach = std::tuple<std::int32_t, std::int32_t, std::int32_t>;
            std::priority_queue<Reach, std::vector<Reach>, std::greater<>> open;
            std::vector<std::int32_t> cost(plan.cells.size(), 1'000'000'000);
            for (std::size_t n = 0; n < plan.nodes.size(); ++n) {
                open.emplace(0, static_cast<std::int32_t>(n), cellAt(plan, plan.nodes[n].centre));
            }
            while (!open.empty()) {
                const auto [spent, node, cell] = open.top();
                open.pop();
                const auto i = static_cast<std::size_t>(cell);
                if (plan.cells[i].region >= 0 || plan.cells[i].closed != Closed::None) {
                    continue;
                }
                plan.cells[i].region = node;
                // A settlement's steps cost three quarters of a place's, so its region is the larger.
                const std::int32_t step =
                    plan.nodes[static_cast<std::size_t>(node)].kind == NodeKind::Settlement ? 3 : 4;
                forNeighbours(plan, cell, [&](std::int32_t next, bool diagonal) {
                    const auto j = static_cast<std::size_t>(next);
                    const std::int32_t total = spent + (diagonal ? 14 : 10) * step;
                    if (plan.cells[j].region < 0 && total <= cost[j]) {
                        cost[j] = total;
                        open.emplace(total, node, next);
                    }
                });
            }
        }

        // The shared edges of regions, over open ground and across lines.
        void findBorders(Plan& plan) {
            const std::int32_t wide = plan.cellsWide;
            const auto total = static_cast<std::int32_t>(plan.cells.size());
            std::map<std::tuple<std::int32_t, std::int32_t, std::int32_t>, std::vector<std::int32_t>> borders;
            const auto meet = [&](std::int32_t a, std::int32_t b, std::int32_t line, std::int32_t cell) {
                std::vector<std::int32_t>& cells = borders[{std::min(a, b), std::max(a, b), line}];
                if (cells.empty() || cells.back() != cell) {
                    cells.push_back(cell);
                }
            };
            // Each neighbouring pair once: the cell to the east, then the one to the south.
            const auto forPairs = [&](const auto& visit) {
                for (std::int32_t c = 0; c < total; ++c) {
                    if (c % wide + 1 < wide) {
                        visit(c, c + 1);
                    }
                    if (c + wide < total) {
                        visit(c, c + wide);
                    }
                }
            };
            forPairs([&](std::int32_t c, std::int32_t d) {
                const Cell& a = plan.cells[static_cast<std::size_t>(c)];
                const Cell& b = plan.cells[static_cast<std::size_t>(d)];
                if (a.region >= 0 && b.region >= 0 && a.region != b.region) {
                    meet(a.region, b.region, -1, c);
                }
            });

            // Each line cell takes the region nearest to it through the line, so that the two sides meet
            // along its middle.
            std::vector<std::int32_t> side(plan.cells.size(), -1);
            std::queue<std::int32_t> open;
            for (std::int32_t c = 0; c < total; ++c) {
                side[static_cast<std::size_t>(c)] = plan.cells[static_cast<std::size_t>(c)].region;
                if (side[static_cast<std::size_t>(c)] >= 0) {
                    open.push(c);
                }
            }
            while (!open.empty()) {
                const std::int32_t c = open.front();
                open.pop();
                for (const std::int32_t d :
                     {c % wide > 0 ? c - 1 : -1, c % wide + 1 < wide ? c + 1 : -1, c - wide, c + wide}) {
                    if (d >= 0 && d < total && side[static_cast<std::size_t>(d)] < 0 &&
                        plan.cells[static_cast<std::size_t>(d)].closed == Closed::Line) {
                        side[static_cast<std::size_t>(d)] = side[static_cast<std::size_t>(c)];
                        open.push(d);
                    }
                }
            }
            forPairs([&](std::int32_t c, std::int32_t d) {
                const Cell& a = plan.cells[static_cast<std::size_t>(c)];
                const Cell& b = plan.cells[static_cast<std::size_t>(d)];
                const std::int32_t left = side[static_cast<std::size_t>(c)];
                const std::int32_t right = side[static_cast<std::size_t>(d)];
                // Regions that touch over open ground lie on the same side of the line.
                if (a.closed == Closed::Line && b.closed == Closed::Line && left >= 0 && right >= 0 &&
                    left != right && !borders.contains({std::min(left, right), std::max(left, right), -1})) {
                    meet(left, right, a.owner, c);
                }
            });

            plan.borders.clear();
            for (auto& [key, cells] : borders) {
                const auto [a, b, line] = key;
                plan.borders.push_back({.a = a, .b = b, .line = line, .cells = std::move(cells)});
            }
        }

    }

    void floodRegions(Plan& plan) {
        floodNodes(plan);
        findBorders(plan);
    }

}
