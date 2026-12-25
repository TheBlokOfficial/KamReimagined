#include "pencil_work.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <utility>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kCell = kCellTiles * kSub;

        std::int32_t mix(std::int32_t from, std::int32_t to, std::int32_t of, std::int32_t whole) {
            return from + (to - from) * of / whole;
        }

        // The same course with a point about every two tiles, so that a short stretch of it can be shaped.
        Line resampled(const Line& line) {
            Line out = line;
            out.points = {line.points.front()};
            out.widths = {line.widths.front()};
            for (std::size_t i = 1; i < line.points.size(); ++i) {
                const Point a = line.points[i - 1];
                const Point b = line.points[i];
                const std::int32_t steps = std::max(distanceSub(a, b) / (2 * kSub), 1);
                for (std::int32_t s = 1; s <= steps; ++s) {
                    out.points.push_back({mix(a.x, b.x, s, steps), mix(a.y, b.y, s, steps)});
                    out.widths.push_back(mix(line.widths[i - 1], line.widths[i], s, steps));
                }
            }
            return out;
        }

        // Shapes the river about the crossing: straight along a row or column under a bridge, narrow at a
        // ford, spread out in a marsh. Moves the crossing onto the shaped course.
        Line shaped(const Line& line, Crossing& crossing) {
            Line out = resampled(line);
            const auto count = static_cast<std::int32_t>(out.points.size());
            std::int32_t k = 0;
            for (std::int32_t i = 1; i < count; ++i) {
                if (distanceSub(out.points[static_cast<std::size_t>(i)], crossing.at) <
                    distanceSub(out.points[static_cast<std::size_t>(k)], crossing.at)) {
                    k = i;
                }
            }
            const Point middle = out.points[static_cast<std::size_t>(k)];
            const Point before = out.points[static_cast<std::size_t>(std::max(k - 3, 0))];
            const Point after = out.points[static_cast<std::size_t>(std::min(k + 3, count - 1))];
            const bool flows = std::abs(after.x - before.x) >= std::abs(after.y - before.y); // along a row

            std::vector<std::int32_t> away(out.points.size(), 0); // along the course from the crossing
            for (std::int32_t i = k + 1; i < count; ++i) {
                const auto j = static_cast<std::size_t>(i);
                away[j] = away[j - 1] + distanceSub(out.points[j - 1], out.points[j]);
            }
            for (std::int32_t i = k - 1; i >= 0; --i) {
                const auto j = static_cast<std::size_t>(i);
                away[j] = away[j + 1] + distanceSub(out.points[j + 1], out.points[j]);
            }
            // Within `full` tiles the value is `wanted`, and it returns to its own over `blend` more.
            const auto toward = [&](std::size_t j, std::int32_t own, std::int32_t wanted, std::int32_t full,
                                    std::int32_t blend) {
                const std::int32_t past = away[j] - full * kSub;
                return past <= 0 ? wanted : past >= blend * kSub ? own : mix(wanted, own, past, blend * kSub);
            };
            for (std::size_t j = 0; j < out.points.size(); ++j) {
                std::int32_t& width = out.widths[j];
                if (crossing.kind == CrossingKind::Bridge) {
                    Point& p = out.points[j];
                    if (flows) {
                        p.y = toward(j, p.y, middle.y, 6, 12);
                    } else {
                        p.x = toward(j, p.x, middle.x, 6, 12);
                    }
                    if (away[j] <= 18 * kSub) {
                        width = std::min(width, 11);
                    }
                } else if (crossing.kind == CrossingKind::Ford) {
                    width = toward(j, width, std::min(width, 4), 3, 10);
                } else if (crossing.kind == CrossingKind::Marsh) {
                    width = toward(j, width, 14, crossing.width / 2, 10);
                }
            }
            crossing.at = middle;
            if (crossing.kind == CrossingKind::Bridge) {
                crossing.axis = flows ? Point{0, kSub} : Point{kSub, 0};
            }
            return out;
        }

        // Whether the reshaped line takes no ground that its old course left to something else.
        bool fits(const Plan& plan, std::size_t l, const Line& reshaped) {
            const std::vector<Sample> before = samplesOf(plan.lines[l]);
            const std::vector<Sample> after = samplesOf(reshaped);
            const auto comesNearer = [&](Point at, std::int32_t keep) {
                const std::int32_t now = edgeDistanceSub(after, at);
                return now < keep && now < edgeDistanceSub(before, at);
            };
            for (const Deposit& deposit : plan.deposits) {
                if (std::ranges::any_of(deposit.cells, [&](std::int32_t c) {
                        return comesNearer(cellCentre(plan, c), kSub);
                    })) {
                    return false;
                }
            }
            for (const Mass& mass : plan.masses) {
                if (std::ranges::any_of(
                        mass.cells, [&](std::int32_t c) { return comesNearer(cellCentre(plan, c), kSub); })) {
                    return false;
                }
            }
            for (const Node& node : plan.nodes) {
                if (comesNearer(node.centre, (node.kind == NodeKind::Settlement ? 16 : 3) * kSub)) {
                    return false;
                }
            }
            for (std::size_t other = 0; other < plan.lines.size(); ++other) {
                if (other == l) {
                    continue;
                }
                for (const Sample& s : samplesOf(plan.lines[other])) {
                    if (comesNearer(s.at, s.half + 4 * kSub)) {
                        return false;
                    }
                }
            }
            return true;
        }

        // Closes the cells of the lines, then of the masses, which keep what no line has taken.
        void closeAgain(Plan& plan) {
            closeLines(plan);
            for (std::size_t m = 0; m < plan.masses.size(); ++m) {
                std::erase_if(plan.masses[m].cells, [&](std::int32_t c) {
                    return plan.cells[static_cast<std::size_t>(c)].closed != Closed::None;
                });
                for (const std::int32_t c : plan.masses[m].cells) {
                    plan.cells[static_cast<std::size_t>(c)].closed = Closed::Mass;
                    plan.cells[static_cast<std::size_t>(c)].owner = static_cast<std::int32_t>(m);
                }
            }
        }

        // Opens the line's cells on the strip walked at the crossing.
        void openCrossing(Plan& plan, Crossing& crossing) {
            const std::int32_t half =
                acrossAt(plan.lines[static_cast<std::size_t>(crossing.line)], crossing.at).half;
            const std::int32_t along = std::max(crossing.width * kSub / 2, kSub * 3 / 2);
            const std::int32_t across = half + 3 * kSub;
            const Point axis = crossing.axis;
            for (std::int32_t a = -along; a <= along; a += kSub / 2) {
                for (std::int32_t t = -across; t <= across; t += kSub / 2) {
                    const Point p{crossing.at.x + (axis.x * t - axis.y * a) / kSub,
                                  crossing.at.y + (axis.y * t + axis.x * a) / kSub};
                    const std::int32_t c = cellAt(plan, p);
                    Cell& cell = plan.cells[static_cast<std::size_t>(c)];
                    if (cell.closed == Closed::Line && cell.owner == crossing.line) {
                        cell.closed = Closed::None;
                        cell.owner = -1;
                        crossing.cells.push_back(c);
                    }
                }
            }
            std::ranges::sort(crossing.cells);
            // The open cells belong to the regions they are reached from.
            for (bool grew = true; grew;) {
                grew = false;
                for (const std::int32_t c : crossing.cells) {
                    Cell& cell = plan.cells[static_cast<std::size_t>(c)];
                    forNeighbours(plan, c, [&](std::int32_t next, bool) {
                        const std::int32_t region = plan.cells[static_cast<std::size_t>(next)].region;
                        if (cell.region < 0 && region >= 0) {
                            cell.region = region;
                            grew = true;
                        }
                    });
                }
            }
        }

        // Finds walks over the grid for the ways, one after another, later ones keeping to earlier ones.
        class Walker {
        public:
            explicit Walker(const Plan& plan)
                : m_plan(plan), m_used(plan.cells.size(), 0), m_field(plan.cells.size(), 0),
                  m_crossing(plan.cells.size(), -1), m_near(plan.cells.size(), 0) {
                core::RandomStream random = stream(plan, 6, 2);
                // Uneven going over blocks of ground bends the walks and draws them together.
                const std::int32_t blocks = plan.cellsWide / kBlock + 1;
                for (std::int32_t i = 0; i < blocks * (plan.cellsHigh / kBlock + 1); ++i) {
                    m_ground.push_back(random.between(10, 18));
                }
                for (const Deposit& deposit : plan.deposits) {
                    for (const std::int32_t c : deposit.cells) {
                        m_field[static_cast<std::size_t>(c)] = 1;
                    }
                }
                for (std::size_t x = 0; x < plan.crossings.size(); ++x) {
                    for (const std::int32_t c : plan.crossings[x].cells) {
                        m_crossing[static_cast<std::size_t>(c)] = static_cast<std::int32_t>(x);
                    }
                }
                for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                    std::int32_t open = 0;
                    forNeighbours(plan, c, [&](std::int32_t, bool) { ++open; });
                    m_near[static_cast<std::size_t>(c)] = open < 8 ? 1 : 0;
                }
            }

            // The way's points, or nothing where it cannot be walked.
            [[nodiscard]] std::vector<Point> walk(const Way& way) {
                m_way = &way;
                for (m_keep = true;; m_keep = false) {
                    std::vector<Point> points = way.from < 0 ? fromEdge(way) : between(way);
                    // A way that cannot keep off the other crossings goes over one.
                    if (!points.empty() || !m_keep) {
                        return points;
                    }
                }
            }

        private:
            static constexpr std::int32_t kBlock = 6;
            static constexpr std::int32_t kNever = std::numeric_limits<std::int32_t>::max();

            [[nodiscard]] bool passable(std::int32_t c) const {
                const auto i = static_cast<std::size_t>(c);
                const std::int32_t x = m_crossing[i];
                return m_plan.cells[i].closed == Closed::None &&
                       (!m_keep || x < 0 || std::ranges::find(m_way->crossings, x) != m_way->crossings.end());
            }

            [[nodiscard]] std::int32_t cost(std::int32_t c) const {
                const auto i = static_cast<std::size_t>(c);
                std::int32_t value = m_ground[static_cast<std::size_t>(c / m_plan.cellsWide / kBlock *
                                                                           (m_plan.cellsWide / kBlock + 1) +
                                                                       c % m_plan.cellsWide / kBlock)];
                value += (m_near[i] != 0 ? 6 : 0) + (m_field[i] != 0 ? 60 : 0);
                const std::int32_t region = m_plan.cells[i].region;
                if (region >= 0 && region < m_plan.settings.players && region != m_way->from &&
                    region != m_way->to) {
                    value += 8;
                }
                return m_used[i] != 0 ? value * 6 / 10 : value;
            }

            struct Walk {
                std::vector<std::int32_t> cells;
                std::int32_t cost = kNever;
            };

            // The cheapest walk from `from` to the first cell `ends` accepts.
            template <class Ends> [[nodiscard]] Walk search(std::int32_t from, const Ends& ends) const {
                const std::int32_t wide = m_plan.cellsWide;
                std::vector<std::int32_t> spent(m_plan.cells.size(), kNever);
                std::vector<std::int32_t> came(m_plan.cells.size(), -1);
                std::priority_queue<std::pair<std::int32_t, std::int32_t>,
                                    std::vector<std::pair<std::int32_t, std::int32_t>>, std::greater<>>
                    open;
                spent[static_cast<std::size_t>(from)] = 0;
                open.emplace(0, from);
                while (!open.empty()) {
                    const auto [so, cell] = open.top();
                    open.pop();
                    if (so > spent[static_cast<std::size_t>(cell)]) {
                        continue;
                    }
                    if (ends(cell)) {
                        Walk walk{.cells = {cell}, .cost = so};
                        for (std::int32_t at = cell; at != from;) {
                            at = came[static_cast<std::size_t>(at)];
                            walk.cells.push_back(at);
                        }
                        std::ranges::reverse(walk.cells);
                        return walk;
                    }
                    forNeighbours(m_plan, cell, [&](std::int32_t next, bool diagonal) {
                        // No diagonal step past a closed corner, which a straight way would clip.
                        if (!passable(next) || (diagonal && (!passable(cell / wide * wide + next % wide) ||
                                                             !passable(next / wide * wide + cell % wide)))) {
                            return;
                        }
                        const std::int32_t total = so + (diagonal ? 14 : 10) * cost(next) / 10;
                        if (total < spent[static_cast<std::size_t>(next)]) {
                            spent[static_cast<std::size_t>(next)] = total;
                            came[static_cast<std::size_t>(next)] = cell;
                            open.emplace(total, next);
                        }
                    });
                }
                return {};
            }

            // The passable cell nearest to `point`.
            [[nodiscard]] std::int32_t openCell(Point point) const {
                std::int32_t best = cellAt(m_plan, point);
                if (passable(best)) {
                    return best;
                }
                std::int32_t least = kNever;
                for (std::int32_t c = 0; c < static_cast<std::int32_t>(m_plan.cells.size()); ++c) {
                    const std::int32_t off = distanceSub(cellCentre(m_plan, c), point);
                    if (off < least && passable(c)) {
                        least = off;
                        best = c;
                    }
                }
                return best;
            }

            [[nodiscard]] Walk through(std::span<const std::int32_t> stops) const {
                Walk whole{.cells = {stops.front()}, .cost = 0};
                for (std::size_t i = 1; i < stops.size(); ++i) {
                    const Walk part =
                        search(whole.cells.back(), [&](std::int32_t c) { return c == stops[i]; });
                    if (part.cells.empty()) {
                        return {};
                    }
                    whole.cells.insert(whole.cells.end(), part.cells.begin() + 1, part.cells.end());
                    whole.cost += part.cost;
                }
                return whole;
            }

            // Whether the straight line between two points touches only passable cells.
            [[nodiscard]] bool clear(Point a, Point b) const {
                const std::int32_t x0 = std::min(a.x, b.x) / kCell;
                const std::int32_t x1 = std::min(std::max(a.x, b.x) / kCell, m_plan.cellsWide - 1);
                const std::int32_t y0 = std::min(a.y, b.y) / kCell;
                const std::int32_t y1 = std::min(std::max(a.y, b.y) / kCell, m_plan.cellsHigh - 1);
                for (std::int32_t y = y0; y <= y1; ++y) {
                    for (std::int32_t x = x0; x <= x1; ++x) {
                        // A short cut goes over no reserved ground either, where a longer walk goes round.
                        const std::int32_t c = y * m_plan.cellsWide + x;
                        if (passable(c) && m_field[static_cast<std::size_t>(c)] == 0) {
                            continue;
                        }
                        std::int32_t left = 0;
                        std::int32_t right = 0;
                        for (std::int32_t corner = 0; corner < 4; ++corner) {
                            const std::int64_t cx = (x + corner % 2) * kCell;
                            const std::int64_t cy = (y + corner / 2) * kCell;
                            const std::int64_t side =
                                std::int64_t{b.x - a.x} * (cy - a.y) - std::int64_t{b.y - a.y} * (cx - a.x);
                            left += side > 0 ? 1 : 0;
                            right += side < 0 ? 1 : 0;
                        }
                        if (left != 4 && right != 4) {
                            return false;
                        }
                    }
                }
                return true;
            }

            // The walk's cells as few points, and marks them as used.
            [[nodiscard]] std::vector<Point> straightened(std::span<const std::int32_t> cells) {
                constexpr std::size_t kLongest = 8; // cells of one straight piece, so that walks still bend
                std::vector<Point> points{cellCentre(m_plan, cells.front())};
                for (std::size_t i = 0; i + 1 < cells.size();) {
                    std::size_t j = std::min(i + kLongest, cells.size() - 1);
                    while (j > i + 1 && !clear(points.back(), cellCentre(m_plan, cells[j]))) {
                        --j;
                    }
                    points.push_back(cellCentre(m_plan, cells[j]));
                    i = j;
                }
                for (const std::int32_t c : cells) {
                    m_used[static_cast<std::size_t>(c)] = 1;
                }
                return points;
            }

            // Adds the node's own point where its cell is the one walked.
            void reach(std::vector<Point>& points, Point node, bool atStart) const {
                const Point end = atStart ? points.front() : points.back();
                if (cellAt(m_plan, node) == cellAt(m_plan, end) && node != end) {
                    points.insert(atStart ? points.begin() : points.end(), node);
                }
            }

            [[nodiscard]] std::vector<Point> between(const Way& way) {
                const Point from = m_plan.nodes[static_cast<std::size_t>(way.from)].centre;
                const Point to = m_plan.nodes[static_cast<std::size_t>(way.to)].centre;
                const std::int32_t start = openCell(from);
                const std::int32_t goal = openCell(to);
                Walk best;
                if (!way.crossings.empty()) {
                    const Crossing& crossing = m_plan.crossings[static_cast<std::size_t>(way.crossings[0])];
                    const std::int32_t tiles =
                        acrossAt(m_plan.lines[static_cast<std::size_t>(crossing.line)], crossing.at).half /
                            kSub +
                        3;
                    const std::int32_t first = openCell(shifted(crossing.at, crossing.axis, -tiles));
                    const std::int32_t second = openCell(shifted(crossing.at, crossing.axis, tiles));
                    const std::int32_t middle = openCell(crossing.at);
                    for (const auto& [a, b] : {std::pair{first, second}, std::pair{second, first}}) {
                        const std::array<std::int32_t, 5> stops{start, a, middle, b, goal};
                        if (Walk walk = through(stops); walk.cost < best.cost) {
                            best = std::move(walk);
                        }
                    }
                } else if (!way.points.empty() && passable(cellAt(m_plan, way.points.front()))) {
                    const std::array<std::int32_t, 3> stops{start, cellAt(m_plan, way.points.front()), goal};
                    best = through(stops);
                }
                if (best.cells.empty()) {
                    const std::array<std::int32_t, 2> stops{start, goal};
                    best = through(stops);
                }
                if (best.cells.empty()) {
                    return {};
                }
                std::vector<Point> points = straightened(best.cells);
                reach(points, from, true);
                reach(points, to, false);
                return points;
            }

            [[nodiscard]] std::vector<Point> fromEdge(const Way& way) {
                const Point to = m_plan.nodes[static_cast<std::size_t>(way.to)].centre;
                const std::int32_t wide = m_plan.cellsWide;
                Walk walk = search(openCell(to), [&](std::int32_t c) {
                    return c % wide == 0 || c % wide == wide - 1 || c / wide == 0 ||
                           c / wide == m_plan.cellsHigh - 1;
                });
                if (walk.cells.empty()) {
                    return {};
                }
                std::ranges::reverse(walk.cells);
                std::vector<Point> points = straightened(walk.cells);
                Point edge = points.front();
                const std::int32_t first = walk.cells.front();
                if (first % wide == 0) {
                    edge.x = 0;
                } else if (first % wide == wide - 1) {
                    edge.x = m_plan.settings.width * kSub;
                } else if (first / wide == 0) {
                    edge.y = 0;
                } else {
                    edge.y = m_plan.settings.height * kSub;
                }
                points.insert(points.begin(), edge);
                reach(points, to, false);
                return points;
            }

            const Plan& m_plan;
            const Way* m_way = nullptr;
            bool m_keep = true; // off the crossings that are not the way's own
            std::vector<std::uint8_t> m_used;
            std::vector<std::uint8_t> m_field;
            std::vector<std::int32_t> m_crossing;
            std::vector<std::uint8_t> m_near;
            std::vector<std::int32_t> m_ground{};
        };

    }

    void finishCourses(Work& work) {
        Plan& plan = work.plan;
        // Bridges first: theirs is the course with the least freedom.
        for (const CrossingKind kind : {CrossingKind::Bridge, CrossingKind::Ford, CrossingKind::Marsh}) {
            for (Crossing& crossing : plan.crossings) {
                if (crossing.kind != kind) {
                    continue;
                }
                const auto l = static_cast<std::size_t>(crossing.line);
                Crossing moved = crossing;
                Line reshaped = shaped(plan.lines[l], moved);
                if (fits(plan, l, reshaped)) {
                    plan.lines[l] = std::move(reshaped);
                    crossing = std::move(moved);
                } else {
                    plan.notes.emplace_back("a crossing left on an unshaped course");
                }
            }
        }
        closeAgain(plan);
        settlePockets(work);
        floodRegions(plan);
        for (Crossing& crossing : plan.crossings) {
            openCrossing(plan, crossing);
        }
    }

    void layWays(Plan& plan) {
        Walker walker(plan);
        std::vector<std::size_t> order(plan.ways.size());
        for (std::size_t w = 0; w < order.size(); ++w) {
            order[w] = w;
        }
        // Roads first, so that the paths branch off them.
        std::ranges::stable_sort(order, {}, [&](std::size_t w) {
            return std::pair{plan.ways[w].kind != WayKind::Road, plan.ways[w].role};
        });
        bool lost = false;
        for (const std::size_t w : order) {
            std::vector<Point> points = walker.walk(plan.ways[w]);
            lost = lost || points.empty();
            plan.ways[w].points = std::move(points);
        }
        if (lost) {
            plan.failures.emplace_back("stage 7: a way cannot be walked");
        }
    }

}
