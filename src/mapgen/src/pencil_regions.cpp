#include "pencil_work.hpp"

#include <algorithm>
#include <array>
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
            std::int32_t apart = kPlacesApart;
            std::int32_t offLines = kOffLines;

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
                       nodeDistance(at, NodeKind::Place) >= apart * kSub &&
                       nodeDistance(at, NodeKind::Settlement) >= offSettlements * kSub &&
                       lineDistance(at) >= offLines * kSub && std::ranges::all_of(boxes, [&](const Box& box) {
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
        for (const Home& home : work.homes) {
            if (home.raised) {
                ground.boxes.push_back(home.box);
            }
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
        // A crowded map takes its places closer to everything rather than none.
        if (count < least) {
            const Ground wide = ground;
            ground.offSettlements = 24;
            ground.apart = 20;
            ground.offLines = 6;
            core::RandomStream random = stream(plan, 4, 1001);
            while (count < least) {
                std::vector<Point> open;
                for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                    if (ground.takesPlace(cellCentre(plan, c))) {
                        open.push_back(cellCentre(plan, c));
                    }
                }
                if (open.empty()) {
                    break;
                }
                add(open[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(open.size())))]);
            }
            ground.offSettlements = wide.offSettlements;
            ground.apart = wide.apart;
            ground.offLines = wide.offLines;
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

    void settlePockets(Work& work) {
        constexpr std::int32_t kSmall = 64; // cells
        constexpr std::int32_t kNarrow = 3; // cells from its bounds to the middle of an area
        Plan& plan = work.plan;
        const std::vector<std::int32_t> area = openAreas(plan);
        const auto total = static_cast<std::int32_t>(plan.cells.size());
        const std::int32_t wide = plan.cellsWide;
        const auto beside = [&](std::int32_t c) {
            return std::array<std::int32_t, 4>{c % wide > 0 ? c - 1 : -1, c % wide + 1 < wide ? c + 1 : -1,
                                               c - wide, c + wide < total ? c + wide : -1};
        };

        std::vector<std::uint8_t> held(plan.cells.size(), 0); // by area number
        for (const Node& node : plan.nodes) {
            const std::int32_t a = area[static_cast<std::size_t>(cellAt(plan, node.centre))];
            if (a >= 0) {
                held[static_cast<std::size_t>(a)] = 1;
            }
        }
        std::vector<std::vector<std::int32_t>> pockets(plan.cells.size());
        for (std::int32_t c = 0; c < total; ++c) {
            const std::int32_t a = area[static_cast<std::size_t>(c)];
            if (a >= 0 && held[static_cast<std::size_t>(a)] == 0) {
                pockets[static_cast<std::size_t>(a)].push_back(c);
            }
        }

        for (const std::vector<std::int32_t>& pocket : pockets) {
            if (pocket.empty()) {
                continue;
            }
            // Steps in from what bounds the pocket, the map's edge included.
            std::vector<std::int32_t> depth(plan.cells.size(), 0);
            std::queue<std::int32_t> open;
            for (const std::int32_t c : pocket) {
                if (std::ranges::any_of(beside(c), [&](std::int32_t d) {
                        return d < 0 || plan.cells[static_cast<std::size_t>(d)].closed != Closed::None;
                    })) {
                    depth[static_cast<std::size_t>(c)] = 1;
                    open.push(c);
                }
            }
            std::int32_t middle = pocket.front();
            while (!open.empty()) {
                const std::int32_t c = open.front();
                open.pop();
                if (depth[static_cast<std::size_t>(c)] > depth[static_cast<std::size_t>(middle)]) {
                    middle = c;
                }
                for (const std::int32_t d : beside(c)) {
                    if (d >= 0 && depth[static_cast<std::size_t>(d)] == 0 &&
                        plan.cells[static_cast<std::size_t>(d)].closed == Closed::None) {
                        depth[static_cast<std::size_t>(d)] = depth[static_cast<std::size_t>(c)] + 1;
                        open.push(d);
                    }
                }
            }
            if (static_cast<std::int32_t>(pocket.size()) >= kSmall &&
                depth[static_cast<std::size_t>(middle)] >= kNarrow) {
                plan.nodes.push_back({.kind = NodeKind::Place, .centre = cellCentre(plan, middle)});
                continue;
            }
            // Too small to use: it becomes part of the rock or water round it, from the sides inward.
            std::vector<std::int32_t> left = pocket;
            while (!left.empty()) {
                std::vector<std::int32_t> rest;
                for (const std::int32_t c : left) {
                    Cell& cell = plan.cells[static_cast<std::size_t>(c)];
                    for (const std::int32_t d : beside(c)) {
                        if (d >= 0 && plan.cells[static_cast<std::size_t>(d)].closed != Closed::None) {
                            cell.closed = plan.cells[static_cast<std::size_t>(d)].closed;
                            cell.owner = plan.cells[static_cast<std::size_t>(d)].owner;
                            break;
                        }
                    }
                    if (cell.closed == Closed::None) {
                        rest.push_back(c);
                    } else if (cell.closed == Closed::Mass) {
                        plan.masses[static_cast<std::size_t>(cell.owner)].cells.push_back(c);
                    }
                }
                if (rest.size() == left.size()) {
                    break;
                }
                left = std::move(rest);
            }
        }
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

            // Each line cell takes the region and bank nearest to it through its line, so that the two
            // sides meet along the middle. Banks tell the sides apart where the same two regions also touch
            // round a line's end.
            struct Side {
                std::int32_t region = -1;
                bool bank = false;
            };
            std::vector<std::vector<Sample>> courses;
            for (const Line& line : plan.lines) {
                courses.push_back(samplesOf(line));
            }
            const auto bankOf = [&](std::int32_t owner, Point at) {
                const auto l = static_cast<std::size_t>(owner);
                const Sample& nearest = *std::ranges::min_element(
                    courses[l], {}, [&](const Sample& s) { return distanceSub(s.at, at); });
                const auto s = static_cast<std::size_t>(nearest.segment);
                const Point a = plan.lines[l].points[s];
                const Point b = plan.lines[l].points[s + 1];
                return std::int64_t{b.x - a.x} * (at.y - a.y) - std::int64_t{b.y - a.y} * (at.x - a.x) > 0;
            };
            std::vector<Side> side(plan.cells.size());
            std::queue<std::int32_t> open;
            for (std::int32_t c = 0; c < total; ++c) {
                side[static_cast<std::size_t>(c)].region = plan.cells[static_cast<std::size_t>(c)].region;
                if (side[static_cast<std::size_t>(c)].region >= 0) {
                    open.push(c);
                }
            }
            while (!open.empty()) {
                const std::int32_t c = open.front();
                open.pop();
                const Cell& from = plan.cells[static_cast<std::size_t>(c)];
                for (const std::int32_t d :
                     {c % wide > 0 ? c - 1 : -1, c % wide + 1 < wide ? c + 1 : -1, c - wide, c + wide}) {
                    if (d < 0 || d >= total || side[static_cast<std::size_t>(d)].region >= 0) {
                        continue;
                    }
                    const Cell& to = plan.cells[static_cast<std::size_t>(d)];
                    if (to.closed != Closed::Line) {
                        continue;
                    }
                    Side& next = side[static_cast<std::size_t>(d)];
                    next = side[static_cast<std::size_t>(c)];
                    if (from.closed != Closed::Line || from.owner != to.owner) {
                        next.bank = bankOf(to.owner, cellCentre(plan, c));
                    }
                    open.push(d);
                }
            }
            forPairs([&](std::int32_t c, std::int32_t d) {
                const Cell& a = plan.cells[static_cast<std::size_t>(c)];
                const Cell& b = plan.cells[static_cast<std::size_t>(d)];
                const Side left = side[static_cast<std::size_t>(c)];
                const Side right = side[static_cast<std::size_t>(d)];
                if (a.closed == Closed::Line && b.closed == Closed::Line && a.owner == b.owner &&
                    left.region >= 0 && right.region >= 0 && left.region != right.region &&
                    left.bank != right.bank) {
                    meet(left.region, right.region, a.owner, c);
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
