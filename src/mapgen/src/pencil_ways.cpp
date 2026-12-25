#include "pencil_lines.hpp"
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

        constexpr std::int32_t kFar = std::numeric_limits<std::int32_t>::max();
        constexpr std::int32_t kBridgesApart = 56; // tiles; closer ones are one bridge
        constexpr std::int32_t kOthersApart = 32;
        constexpr std::int32_t kShieldReach = 40;     // from a settlement to the edge of a line shielding it
        constexpr std::int32_t kMarshAcross = 14;     // the width of a river spread into a marsh
        constexpr std::int32_t kOpenContact = 16;     // cells of a border that make walking over it free
        constexpr std::int32_t kCrossingOffHome = 38; // tiles; nearer, a crossing is part of the town

        // The distance from a point to the segment from `a` to `b`.
        std::int32_t segmentDistance(Point point, Point a, Point b) {
            const std::int64_t dx = b.x - a.x;
            const std::int64_t dy = b.y - a.y;
            const std::int64_t length = dx * dx + dy * dy;
            if (length == 0) {
                return distanceSub(point, a);
            }
            const std::int64_t along =
                std::clamp((point.x - a.x) * dx + (point.y - a.y) * dy, std::int64_t{0}, length);
            return distanceSub(point, {static_cast<std::int32_t>(a.x + dx * along / length),
                                       static_cast<std::int32_t>(a.y + dy * along / length)});
        }

        bool isMineFoot(const Deposit& deposit) {
            return deposit.kind == DepositKind::Iron || deposit.kind == DepositKind::Gold;
        }

        // The two points from which a crossing is walked into, `clear` tiles beyond the line's edges.
        std::array<Point, 2> approaches(Point at, Point axis, std::int32_t half) {
            const std::int32_t tiles = half / kSub + 4;
            return {shifted(at, axis, -tiles), shifted(at, axis, tiles)};
        }

        // What a place for a crossing is checked against.
        struct Site {
            const Plan& plan;
            std::vector<std::vector<Sample>> courses{};
            std::vector<std::int32_t> area{}; // of the grid with every line closed

            explicit Site(const Plan& of) : plan(of), area(openAreas(of)) {
                for (const Line& line : plan.lines) {
                    courses.push_back(samplesOf(line));
                }
            }

            [[nodiscard]] std::int32_t areaAt(Point point) const {
                return area[static_cast<std::size_t>(cellAt(plan, point))];
            }

            // Whether a crossing at `at` would stand in a settlement's town. Enemies close to each other
            // meet at a crossing nearer: it keeps a third of the walk between them through it off both.
            [[nodiscard]] bool atHome(Point at, std::int32_t room) const {
                const auto players = static_cast<std::size_t>(plan.settings.players);
                for (std::size_t h = 0; h < players; ++h) {
                    const std::int32_t off = distanceSub(plan.nodes[h].centre, at);
                    std::int32_t beyond = kFar;
                    for (std::size_t e = 0; e < players; ++e) {
                        if (plan.nodes[e].team != plan.nodes[h].team) {
                            beyond = std::min(beyond, distanceSub(plan.nodes[e].centre, at));
                        }
                    }
                    const std::int32_t walk = off + std::min(beyond, kFar / 2);
                    if (off < std::min((kCrossingOffHome + room / 2) * kSub, walk / 3)) {
                        return true;
                    }
                }
                return false;
            }

            // Whether line `l` can be walked through at sample `i` over `room` tiles of its course, with
            // open ground of the areas `a` and `b` on the two sides.
            [[nodiscard]] bool takes(std::size_t l, std::size_t i, Point axis, std::int32_t room,
                                     std::int32_t a, std::int32_t b) const {
                const Sample& sample = courses[l][i];
                const std::int32_t margin = (10 + room / 2) * kSub;
                if (sample.at.x < margin || sample.at.y < margin ||
                    sample.at.x > plan.settings.width * kSub - margin ||
                    sample.at.y > plan.settings.height * kSub - margin) {
                    return false;
                }
                // An end inside the map is gone round, not crossed beside.
                const Line& line = plan.lines[l];
                for (std::size_t end = 0; end < line.ends.size(); ++end) {
                    const Point tip = end == 0 ? line.points.front() : line.points.back();
                    if (line.ends[end] != LineEnd::Edge &&
                        distanceSub(tip, sample.at) < (12 + room / 2) * kSub) {
                        return false;
                    }
                }
                if (atHome(sample.at, room)) {
                    return false;
                }
                for (std::size_t other = 0; other < courses.size(); ++other) {
                    if (other != l && edgeDistanceSub(courses[other], sample.at) < sample.half + 6 * kSub) {
                        return false;
                    }
                }
                for (const Deposit& deposit : plan.deposits) {
                    if (deposit.line == static_cast<std::int32_t>(l) && isMineFoot(deposit) &&
                        segmentDistance(sample.at, deposit.at, deposit.end) <
                            sample.half + (6 + room / 2) * kSub) {
                        return false;
                    }
                }
                const std::array<Point, 2> sides = approaches(sample.at, axis, sample.half);
                for (const Point side : sides) {
                    if (side.x < 0 || side.y < 0 || side.x >= plan.settings.width * kSub ||
                        side.y >= plan.settings.height * kSub || areaAt(side) < 0) {
                        return false;
                    }
                }
                const std::int32_t first = areaAt(sides[0]);
                const std::int32_t second = areaAt(sides[1]);
                if (!((first == a && second == b) || (first == b && second == a))) {
                    return false;
                }
                const std::int32_t reach = sample.half / kSub + 4;
                for (std::int32_t t = -reach; t <= reach; ++t) {
                    const Cell& cell =
                        plan.cells[static_cast<std::size_t>(cellAt(plan, shifted(sample.at, axis, t)))];
                    if (cell.closed == Closed::Mass ||
                        (cell.closed == Closed::Line && cell.owner != static_cast<std::int32_t>(l))) {
                        return false;
                    }
                }
                return true;
            }
        };

        // The unit normal of a course at sample `i`, taken over some tiles of it.
        Point normalAt(std::span<const Sample> course, std::size_t i) {
            const Point a = course[i >= 5 ? i - 5 : 0].at;
            const Point b = course[std::min(i + 5, course.size() - 1)].at;
            const std::int32_t length = std::max(distanceSub(a, b), 1);
            return {-(b.y - a.y) * kSub / length, (b.x - a.x) * kSub / length};
        }

        bool slanted(Point axis) {
            // tan of 22 degrees: further off a row or column the course bends visibly to meet a bridge.
            return std::min(std::abs(axis.x), std::abs(axis.y)) * 1000 >
                   std::max(std::abs(axis.x), std::abs(axis.y)) * 414;
        }

        struct Edge {
            std::int32_t a = 0;
            std::int32_t b = 0;
            std::int32_t line = -1;
            Point via{};  // where it is walked: over open ground, or the crossing's middle
            Point axis{}; // through the crossing
            std::int32_t cost = 0;
            std::int32_t width = 0; // cells of an open border
        };

        class Planner {
        public:
            explicit Planner(Plan& plan) : m_plan(plan), m_site(plan) {
                for (const Border& border : plan.borders) {
                    addEdge(border);
                }
            }

            void run();

        private:
            using Path = std::vector<std::int32_t>; // edges

            void addEdge(const Border& border) {
                const Point a = centre(border.a);
                const Point b = centre(border.b);
                Edge edge{.a = border.a, .b = border.b, .line = border.line, .cost = distanceSub(a, b)};
                if (border.line < 0) {
                    std::int32_t best = kFar;
                    for (const std::int32_t c : border.cells) {
                        const std::int32_t off = segmentDistance(cellCentre(m_plan, c), a, b);
                        if (off < best) {
                            best = off;
                            edge.via = cellCentre(m_plan, c);
                        }
                    }
                    edge.width = static_cast<std::int32_t>(border.cells.size());
                    m_edges.push_back(edge);
                    return;
                }

                const auto l = static_cast<std::size_t>(border.line);
                const std::vector<Sample>& course = m_site.courses[l];
                const bool river = m_plan.lines[l].kind == LineKind::River;
                struct Spot {
                    std::int32_t off;
                    Point at;
                    Point axis;
                };
                std::vector<Spot> spots;
                std::size_t last = course.size();
                for (const std::int32_t c : border.cells) {
                    const Point cell = cellCentre(m_plan, c);
                    const auto i = static_cast<std::size_t>(
                        std::ranges::min_element(course, {},
                                                 [&](const Sample& s) { return distanceSub(s.at, cell); }) -
                        course.begin());
                    if (i == last) {
                        continue;
                    }
                    last = i;
                    const Point normal = normalAt(course, i);
                    if (m_site.takes(l, i, normal, 4, m_site.areaAt(a), m_site.areaAt(b))) {
                        spots.push_back(
                            {segmentDistance(course[i].at, a, b) + (river && slanted(normal) ? 16 * kSub : 0),
                             course[i].at, normal});
                    }
                }
                // A long border takes crossings at several places, far enough apart for a front and a flank.
                std::ranges::stable_sort(spots, {}, &Spot::off);
                const std::int32_t apart = (river ? kBridgesApart : kOthersApart) * kSub;
                const std::int32_t added = (m_plan.intent.manner == Manner::Tight ? 40 : 15) * kSub;
                std::vector<Point> taken;
                for (const Spot& spot : spots) {
                    if (std::ranges::any_of(taken,
                                            [&](Point at) { return distanceSub(at, spot.at) < apart; })) {
                        continue;
                    }
                    taken.push_back(spot.at);
                    edge.via = spot.at;
                    edge.axis = spot.axis;
                    edge.cost = distanceSub(a, spot.at) + distanceSub(spot.at, b) + added;
                    m_edges.push_back(edge);
                }
            }

            [[nodiscard]] Point centre(std::int32_t node) const {
                return m_plan.nodes[static_cast<std::size_t>(node)].centre;
            }

            [[nodiscard]] bool home(std::int32_t node) const {
                return m_plan.nodes[static_cast<std::size_t>(node)].kind == NodeKind::Settlement;
            }

            // The cheapest chain of edges from `from` to `to`; `cost` of an edge below 0 bans it.
            template <class Cost>
            [[nodiscard]] std::optional<Path> route(std::int32_t from, std::int32_t to,
                                                    const Cost& cost) const {
                std::vector<std::int32_t> spent(m_plan.nodes.size(), kFar);
                std::vector<std::int32_t> came(m_plan.nodes.size(), -1);
                std::priority_queue<std::pair<std::int32_t, std::int32_t>,
                                    std::vector<std::pair<std::int32_t, std::int32_t>>, std::greater<>>
                    open;
                spent[static_cast<std::size_t>(from)] = 0;
                open.emplace(0, from);
                while (!open.empty()) {
                    const auto [so, node] = open.top();
                    open.pop();
                    if (node == to) {
                        Path path;
                        for (std::int32_t at = to; at != from;) {
                            const std::int32_t e = came[static_cast<std::size_t>(at)];
                            path.push_back(e);
                            const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                            at = edge.a == at ? edge.b : edge.a;
                        }
                        std::ranges::reverse(path);
                        return path;
                    }
                    if (so > spent[static_cast<std::size_t>(node)]) {
                        continue;
                    }
                    for (std::size_t e = 0; e < m_edges.size(); ++e) {
                        const Edge& edge = m_edges[e];
                        if (edge.a != node && edge.b != node) {
                            continue;
                        }
                        const std::int32_t next = edge.a == node ? edge.b : edge.a;
                        const std::int32_t step = cost(static_cast<std::int32_t>(e), next);
                        if (step >= 0 && so + step < spent[static_cast<std::size_t>(next)]) {
                            spent[static_cast<std::size_t>(next)] = so + step;
                            came[static_cast<std::size_t>(next)] = static_cast<std::int32_t>(e);
                            open.emplace(so + step, next);
                        }
                    }
                }
                return std::nullopt;
            }

            [[nodiscard]] std::optional<Path> shortest(std::int32_t from, std::int32_t to) const {
                return route(from, to, [&](std::int32_t e, std::int32_t) {
                    return m_edges[static_cast<std::size_t>(e)].cost;
                });
            }

            // What a step over an edge costs a way that may take any: less where a way already joins its
            // two regions over the same line, so that ways run together instead of covering the ground.
            [[nodiscard]] std::int32_t reused(const Edge& edge, std::int32_t step) const {
                const bool walked = std::ranges::any_of(m_plan.ways, [&](const Way& way) {
                    if ((way.from != edge.a || way.to != edge.b) &&
                        (way.from != edge.b || way.to != edge.a)) {
                        return false;
                    }
                    const std::int32_t line =
                        way.crossings.empty()
                            ? -1
                            : m_plan.crossings[static_cast<std::size_t>(way.crossings[0])].line;
                    return line == edge.line;
                });
                return walked ? step * 2 / 3 : step;
            }

            [[nodiscard]] std::int32_t length(const Path& path) const {
                std::int32_t sum = 0;
                for (const std::int32_t e : path) {
                    sum += m_edges[static_cast<std::size_t>(e)].cost;
                }
                return sum;
            }

            // Whether the path passes through a third settlement.
            [[nodiscard]] bool passesHome(const Path& path, std::int32_t from, std::int32_t to) const {
                return std::ranges::any_of(path, [&](std::int32_t e) {
                    const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                    return (home(edge.a) && edge.a != from && edge.a != to) ||
                           (home(edge.b) && edge.b != from && edge.b != to);
                });
            }

            // The crossing an edge over a line is walked through: one near enough on the same line that
            // joins the same sides, else a new one.
            std::int32_t crossingOf(const Edge& edge, Role role) {
                const std::int32_t a = m_site.areaAt(centre(edge.a));
                const std::int32_t b = m_site.areaAt(centre(edge.b));
                for (std::size_t x = 0; x < m_plan.crossings.size(); ++x) {
                    Crossing& crossing = m_plan.crossings[x];
                    const bool bridge = role == Role::Front || crossing.role == Role::Front;
                    const bool river =
                        m_plan.lines[static_cast<std::size_t>(edge.line)].kind == LineKind::River;
                    const std::int32_t apart = river && bridge ? kBridgesApart : kOthersApart;
                    if (crossing.line != edge.line || crossing.kind == CrossingKind::Marsh ||
                        distanceSub(crossing.at, edge.via) >= apart * kSub) {
                        continue;
                    }
                    const std::array<Point, 2> sides = approaches(
                        crossing.at, crossing.axis,
                        acrossAt(m_plan.lines[static_cast<std::size_t>(edge.line)], crossing.at).half);
                    const std::int32_t first = m_site.areaAt(sides[0]);
                    const std::int32_t second = m_site.areaAt(sides[1]);
                    if ((first == a && second == b) || (first == b && second == a)) {
                        crossing.role = std::min(crossing.role, role);
                        return static_cast<std::int32_t>(x);
                    }
                }
                m_plan.crossings.push_back(
                    {.line = edge.line, .role = role, .at = edge.via, .axis = edge.axis});
                return static_cast<std::int32_t>(m_plan.crossings.size()) - 1;
            }

            // The way for one leg, shared by every route that takes it.
            std::int32_t wayOf(std::int32_t from, std::int32_t to, std::int32_t crossing, Point via,
                               Role role, bool open) {
                for (std::size_t w = 0; w < m_plan.ways.size(); ++w) {
                    Way& way = m_plan.ways[w];
                    const bool same =
                        (way.from == from && way.to == to) || (way.from == to && way.to == from);
                    const bool over = way.crossings.empty() ? crossing < 0 : way.crossings[0] == crossing;
                    if (same && over) {
                        way.role = std::min(way.role, role);
                        if (role == Role::Front) {
                            way.kind = WayKind::Path;
                        }
                        return static_cast<std::int32_t>(w);
                    }
                }
                Way way{.from = from, .to = to, .role = role};
                if (crossing >= 0) {
                    way.crossings.push_back(crossing);
                } else if (from >= 0) {
                    way.points.push_back(via);
                    way.kind = open && role != Role::Front ? WayKind::Open : WayKind::Path;
                }
                m_plan.ways.push_back(std::move(way));
                return static_cast<std::int32_t>(m_plan.ways.size()) - 1;
            }

            void addRoute(std::int32_t from, std::int32_t to, const Path& path, Role role) {
                Route made{.role = role, .from = from, .to = to};
                std::int32_t at = from;
                for (const std::int32_t e : path) {
                    const Edge edge = m_edges[static_cast<std::size_t>(e)];
                    const std::int32_t next = edge.a == at ? edge.b : edge.a;
                    const std::int32_t crossing = edge.line < 0 ? -1 : crossingOf(edge, role);
                    made.ways.push_back(
                        wayOf(at, next, crossing, edge.via, role, edge.width >= kOpenContact));
                    at = next;
                }
                m_plan.routes.push_back(std::move(made));
            }

            void addEdgeRoute(std::int32_t node) {
                const std::int32_t way = wayOf(-1, node, -1, {}, Role::Rear, false);
                m_plan.routes.push_back({.role = Role::Rear, .from = -1, .to = node, .ways = {way}});
            }

            [[nodiscard]] std::int32_t degree(std::int32_t node) const {
                return static_cast<std::int32_t>(std::ranges::count_if(
                    m_plan.ways, [&](const Way& way) { return way.from == node || way.to == node; }));
            }

            void enemies();
            void allies();
            void everyPlace();
            void roundEnds();
            void joinAll();
            void marsh();
            void roads();
            void kinds();

            Plan& m_plan;
            Site m_site;
            std::vector<Edge> m_edges{};
            std::vector<std::int32_t> m_alone{}; // crossings of enemies who have no way round them
        };

        // Front and flank ways for every pair of neighbouring enemies.
        void Planner::enemies() {
            const std::int32_t players = m_plan.settings.players;
            struct Pair {
                std::int32_t a;
                std::int32_t b;
                Path front;
            };
            std::vector<Pair> pairs;
            for (std::int32_t a = 0; a < players; ++a) {
                for (std::int32_t b = a + 1; b < players; ++b) {
                    if (m_plan.nodes[static_cast<std::size_t>(a)].team ==
                        m_plan.nodes[static_cast<std::size_t>(b)].team) {
                        continue;
                    }
                    if (auto front = shortest(a, b); front && !passesHome(*front, a, b)) {
                        pairs.push_back({a, b, std::move(*front)});
                    }
                }
            }
            std::ranges::stable_sort(pairs, {}, [&](const Pair& p) { return length(p.front); });
            for (const Pair& pair : pairs) {
                addRoute(pair.a, pair.b, pair.front, Role::Front);
            }
            const bool mustHave = m_plan.settings.width * m_plan.settings.height > 5000 * players;
            bool missing = false;
            for (const Pair& pair : pairs) {
                std::vector<Point> bridges;
                std::vector<std::int32_t> between;
                for (const std::int32_t e : pair.front) {
                    const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                    if (edge.line >= 0) {
                        const std::int32_t x = crossingOf(edge, Role::Front);
                        bridges.push_back(m_plan.crossings[static_cast<std::size_t>(x)].at);
                    }
                    for (const std::int32_t node : {edge.a, edge.b}) {
                        if (!home(node)) {
                            between.push_back(node);
                        }
                    }
                }
                bool again = false; // whether the front's own open ground may be walked again
                const auto cost = [&](std::int32_t e, std::int32_t next) {
                    const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                    const bool walked = std::ranges::find(pair.front, e) != pair.front.end();
                    if (walked && !again) {
                        return -1;
                    }
                    if (edge.line >= 0) {
                        const bool river =
                            m_plan.lines[static_cast<std::size_t>(edge.line)].kind == LineKind::River;
                        const std::int32_t apart = (river ? kBridgesApart : kOthersApart) * kSub;
                        if (std::ranges::any_of(
                                bridges, [&](Point at) { return distanceSub(at, edge.via) < apart; })) {
                            return -1;
                        }
                    }
                    // Open ground may be walked twice and a third settlement passed, where nothing else
                    // leads round.
                    std::int32_t step = reused(edge, edge.cost);
                    if (std::ranges::find(between, next) != between.end()) {
                        step = step * 3 / 2;
                    }
                    if (walked) {
                        step *= 4;
                    }
                    if (home(next) && next != pair.a && next != pair.b) {
                        step *= 4;
                    }
                    return step;
                };
                auto flank = route(pair.a, pair.b, cost);
                if (!flank) {
                    again = true;
                    flank = route(pair.a, pair.b, cost);
                }
                if (flank && *flank != pair.front) {
                    addRoute(pair.a, pair.b, *flank, Role::Flank);
                } else {
                    missing = true;
                    for (const std::int32_t e : pair.front) {
                        const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                        if (edge.line >= 0) {
                            m_alone.push_back(crossingOf(edge, Role::Front));
                        }
                    }
                }
            }
            if (missing && mustHave) {
                m_plan.failures.emplace_back("stage 6: no flank");
            }
        }

        // A link between neighbouring allies, and a way at the back of each settlement without one.
        void Planner::allies() {
            const std::int32_t players = m_plan.settings.players;
            const auto team = [&](std::int32_t node) {
                return m_plan.nodes[static_cast<std::size_t>(node)].team;
            };
            std::vector<std::uint8_t> linked(static_cast<std::size_t>(players), 0);
            for (std::int32_t a = 0; a < players; ++a) {
                for (std::int32_t b = a + 1; b < players; ++b) {
                    if (team(a) != team(b)) {
                        continue;
                    }
                    const auto cost = [&](std::int32_t e, std::int32_t) {
                        const Edge& edge = m_edges[static_cast<std::size_t>(e)];
                        return reused(edge, edge.cost);
                    };
                    if (const auto link = route(a, b, cost); link && !passesHome(*link, a, b)) {
                        addRoute(a, b, *link, Role::Link);
                        linked[static_cast<std::size_t>(a)] = 1;
                        linked[static_cast<std::size_t>(b)] = 1;
                    }
                }
            }

            std::vector<std::uint8_t> fought(m_edges.size(), 0);
            std::vector<std::uint8_t> used(m_plan.nodes.size(), 0);
            for (const Route& made : m_plan.routes) {
                if (made.role != Role::Front) {
                    continue;
                }
                for (const std::int32_t w : made.ways) {
                    const Way& way = m_plan.ways[static_cast<std::size_t>(w)];
                    used[static_cast<std::size_t>(way.from)] = 1;
                    used[static_cast<std::size_t>(way.to)] = 1;
                    for (std::size_t e = 0; e < m_edges.size(); ++e) {
                        const Edge& edge = m_edges[e];
                        if (std::min(edge.a, edge.b) == std::min(way.from, way.to) &&
                            std::max(edge.a, edge.b) == std::max(way.from, way.to)) {
                            fought[e] = 1;
                        }
                    }
                }
            }
            for (std::int32_t p = 0; p < players; ++p) {
                if (linked[static_cast<std::size_t>(p)] != 0) {
                    continue;
                }
                std::optional<Path> best;
                std::int32_t to = -1;
                for (std::int32_t n = players; n < static_cast<std::int32_t>(m_plan.nodes.size()); ++n) {
                    if (used[static_cast<std::size_t>(n)] != 0) {
                        continue;
                    }
                    const auto path = route(p, n, [&](std::int32_t e, std::int32_t next) {
                        return fought[static_cast<std::size_t>(e)] != 0 || home(next)
                                   ? -1
                                   : m_edges[static_cast<std::size_t>(e)].cost;
                    });
                    if (path && (!best || length(*path) < length(*best))) {
                        best = path;
                        to = n;
                    }
                }
                if (best) {
                    addRoute(p, to, *best, Role::Rear);
                } else {
                    addEdgeRoute(p);
                }
            }
        }

        // No place is left without a way or at the end of a single one.
        void Planner::everyPlace() {
            for (std::int32_t p = m_plan.settings.players; p < static_cast<std::int32_t>(m_plan.nodes.size());
                 ++p) {
                while (degree(p) < 2) {
                    std::int32_t best = -1;
                    std::int32_t least = kFar;
                    for (std::size_t e = 0; e < m_edges.size(); ++e) {
                        const Edge& edge = m_edges[e];
                        if (edge.a != p && edge.b != p) {
                            continue;
                        }
                        const std::int32_t other = edge.a == p ? edge.b : edge.a;
                        const bool joined = std::ranges::any_of(m_plan.ways, [&](const Way& way) {
                            return (way.from == p && way.to == other) || (way.from == other && way.to == p);
                        });
                        // A neighbour that has ways already leads on; one without is a last resort.
                        const std::int32_t cost = edge.cost + (degree(other) == 0 ? 64 * kSub : 0);
                        if (!joined && cost < least) {
                            least = cost;
                            best = static_cast<std::int32_t>(e);
                        }
                    }
                    if (best >= 0) {
                        const Edge& edge = m_edges[static_cast<std::size_t>(best)];
                        addRoute(p, edge.a == p ? edge.b : edge.a, {best}, Role::Rear);
                        continue;
                    }
                    const std::int32_t before = degree(p);
                    addEdgeRoute(p);
                    if (degree(p) == before) {
                        break;
                    }
                }
            }
        }

        // A line that ends inside the map is gone round its end.
        void Planner::roundEnds() {
            for (const Line& line : m_plan.lines) {
                for (std::size_t end = 0; end < line.ends.size(); ++end) {
                    if (line.ends[end] == LineEnd::Edge || line.ends[end] == LineEnd::Line) {
                        continue;
                    }
                    const Point tip = end == 0 ? line.points.front() : line.points.back();
                    std::int32_t best = -1;
                    Point via;
                    std::int32_t least = 28 * kSub;
                    for (const Border& border : m_plan.borders) {
                        if (border.line >= 0) {
                            continue;
                        }
                        for (const std::int32_t c : border.cells) {
                            const std::int32_t off = distanceSub(cellCentre(m_plan, c), tip);
                            if (off >= least) {
                                continue;
                            }
                            for (std::size_t e = 0; e < m_edges.size(); ++e) {
                                if (m_edges[e].line < 0 && m_edges[e].a == border.a &&
                                    m_edges[e].b == border.b) {
                                    least = off;
                                    best = static_cast<std::int32_t>(e);
                                    via = cellCentre(m_plan, c);
                                }
                            }
                        }
                    }
                    if (best < 0 || std::ranges::any_of(
                                        m_plan.ways,
                                        [&](const Way& way) {
                                            return way.crossings.empty() && !way.points.empty() &&
                                                   distanceSub(way.points.front(), tip) < 24 * kSub;
                                        })) {
                        continue;
                    }
                    Edge& edge = m_edges[static_cast<std::size_t>(best)];
                    edge.via = via;
                    const std::size_t before = m_plan.ways.size();
                    addRoute(edge.a, edge.b, {best}, Role::Link);
                    if (m_plan.ways.size() == before) {
                        m_plan.ways[static_cast<std::size_t>(m_plan.routes.back().ways[0])].points = {via};
                    }
                }
            }
        }

        // Every settlement reaches every other over the ways.
        void Planner::joinAll() {
            while (true) {
                std::vector<std::uint8_t> reached(m_plan.nodes.size(), 0);
                reached[0] = 1;
                for (bool grew = true; grew;) {
                    grew = false;
                    for (const Way& way : m_plan.ways) {
                        if (way.from >= 0 && reached[static_cast<std::size_t>(way.from)] !=
                                                 reached[static_cast<std::size_t>(way.to)]) {
                            reached[static_cast<std::size_t>(way.from)] = 1;
                            reached[static_cast<std::size_t>(way.to)] = 1;
                            grew = true;
                        }
                    }
                }
                std::int32_t cut = -1;
                for (std::int32_t p = 0; p < m_plan.settings.players && cut < 0; ++p) {
                    cut = reached[static_cast<std::size_t>(p)] == 0 ? p : -1;
                }
                if (cut < 0) {
                    return;
                }
                const auto path = shortest(0, cut);
                if (!path) {
                    m_plan.failures.emplace_back("stage 6: a settlement no way reaches");
                    return;
                }
                addRoute(0, cut, *path, Role::Link);
            }
        }

        // One stretch of one river spreads into a marsh: at a side crossing if one takes it, else as a way of
        // its own, as far downstream as it fits.
        void Planner::marsh() {
            if (!m_plan.intent.marsh) {
                return;
            }
            core::RandomStream random = stream(m_plan, 6, 1);
            const std::int32_t width = random.between(16, 28);
            const std::int32_t clear = (kMarshAcross / 2 + 2) * kSub;
            // Whether the river can spread about sample `i` without reaching anything.
            const auto spreads = [&](std::size_t l, std::size_t i, std::int32_t itself) {
                const Point at = m_site.courses[l][i].at;
                for (std::size_t x = 0; x < m_plan.crossings.size(); ++x) {
                    if (static_cast<std::int32_t>(x) != itself &&
                        distanceSub(m_plan.crossings[x].at, at) < kOthersApart * kSub) {
                        return false;
                    }
                }
                for (const Node& node : m_plan.nodes) {
                    if (node.kind == NodeKind::Settlement &&
                        distanceSub(node.centre, at) < (width / 2 + 16) * kSub) {
                        return false;
                    }
                }
                for (std::size_t j = 0; j < m_site.courses[l].size(); ++j) {
                    const Point p = m_site.courses[l][j].at;
                    if (distanceSub(p, at) > width / 2 * kSub) {
                        continue;
                    }
                    for (const Deposit& deposit : m_plan.deposits) {
                        for (const std::int32_t c : deposit.cells) {
                            if (distanceSub(cellCentre(m_plan, c), p) < clear) {
                                return false;
                            }
                        }
                    }
                    for (const Mass& mass : m_plan.masses) {
                        for (const std::int32_t c : mass.cells) {
                            if (distanceSub(cellCentre(m_plan, c), p) < clear) {
                                return false;
                            }
                        }
                    }
                }
                return true;
            };
            const auto spread = [&](std::int32_t x) {
                Crossing& crossing = m_plan.crossings[static_cast<std::size_t>(x)];
                crossing.kind = CrossingKind::Marsh;
                crossing.width = width;
                for (Way& way : m_plan.ways) {
                    if (std::ranges::find(way.crossings, x) != way.crossings.end()) {
                        way.kind = WayKind::Path;
                    }
                }
            };

            for (std::size_t x = 0; x < m_plan.crossings.size(); ++x) {
                const Crossing& crossing = m_plan.crossings[x];
                const auto l = static_cast<std::size_t>(crossing.line);
                if (m_plan.lines[l].kind != LineKind::River || crossing.role < Role::Link) {
                    continue;
                }
                const auto nearest = std::ranges::min_element(
                    m_site.courses[l], {}, [&](const Sample& s) { return distanceSub(s.at, crossing.at); });
                const auto i = static_cast<std::size_t>(nearest - m_site.courses[l].begin());
                if (spreads(l, i, static_cast<std::int32_t>(x))) {
                    spread(static_cast<std::int32_t>(x));
                    return;
                }
            }
            for (std::size_t l = 0; l < m_plan.lines.size(); ++l) {
                if (m_plan.lines[l].kind != LineKind::River || !cutsMap(m_plan.lines[l])) {
                    continue;
                }
                const std::vector<Sample>& course = m_site.courses[l];
                for (std::size_t back = 0; back < course.size(); ++back) {
                    const std::size_t i = course.size() - 1 - back;
                    const Point normal = normalAt(course, i);
                    const std::array<Point, 2> sides = approaches(course[i].at, normal, course[i].half);
                    const std::int32_t a =
                        m_plan.cells[static_cast<std::size_t>(cellAt(m_plan, sides[0]))].region;
                    const std::int32_t b =
                        m_plan.cells[static_cast<std::size_t>(cellAt(m_plan, sides[1]))].region;
                    if (a < 0 || b < 0 || a == b ||
                        !m_site.takes(l, i, normal, width, m_site.areaAt(sides[0]),
                                      m_site.areaAt(sides[1])) ||
                        !spreads(l, i, -1)) {
                        continue;
                    }
                    m_plan.crossings.push_back({.line = static_cast<std::int32_t>(l),
                                                .role = Role::Link,
                                                .at = course[i].at,
                                                .axis = normal});
                    const auto x = static_cast<std::int32_t>(m_plan.crossings.size()) - 1;
                    const std::int32_t way = wayOf(a, b, x, {}, Role::Link, false);
                    m_plan.routes.push_back({.role = Role::Link, .from = a, .to = b, .ways = {way}});
                    spread(x);
                    return;
                }
            }
        }

        // The long road from the map's edge through places, and up to two more chains along front ways.
        void Planner::roads() {
            const auto marshy = [&](const Way& way) {
                return std::ranges::any_of(way.crossings, [&](std::int32_t x) {
                    return m_plan.crossings[static_cast<std::size_t>(x)].kind == CrossingKind::Marsh;
                });
            };
            const auto legLength = [&](const Way& way) {
                const Point b = centre(way.to);
                if (way.from < 0) {
                    return std::min(
                        {b.x, b.y, m_plan.settings.width * kSub - b.x, m_plan.settings.height * kSub - b.y});
                }
                const Point a = centre(way.from);
                const Point via = way.crossings.empty()
                                      ? way.points.front()
                                      : m_plan.crossings[static_cast<std::size_t>(way.crossings[0])].at;
                return distanceSub(a, via) + distanceSub(via, b);
            };
            const std::int32_t width = m_plan.settings.width * kSub;
            const std::int32_t height = m_plan.settings.height * kSub;
            const std::int32_t wanted = std::min(width, height) * 7 / 10;
            const auto nodes = static_cast<std::int32_t>(m_plan.nodes.size());

            std::vector<std::int32_t> chosen;
            std::int32_t begins = -1;
            std::int32_t best = std::numeric_limits<std::int32_t>::min();
            // A map with too few places on any long chain takes its road through fewer.
            for (std::int32_t places = 2; places >= 0 && begins < 0; --places) {
                for (std::int32_t from = 0; from < nodes; ++from) {
                    const Point start = centre(from);
                    const std::int32_t edge = std::min({start.x, start.y, width - start.x, height - start.y});
                    const Point entry = edge == start.x           ? Point{0, start.y}
                                        : edge == start.y         ? Point{start.x, 0}
                                        : edge == width - start.x ? Point{width, start.y}
                                                                  : Point{start.x, height};
                    // Shortest chains from here over the ways there are.
                    std::vector<std::int32_t> spent(static_cast<std::size_t>(nodes), kFar);
                    std::vector<std::int32_t> came(static_cast<std::size_t>(nodes), -1);
                    std::vector<std::uint8_t> done(static_cast<std::size_t>(nodes), 0);
                    spent[static_cast<std::size_t>(from)] = edge;
                    while (true) {
                        std::int32_t node = -1;
                        for (std::int32_t n = 0; n < nodes; ++n) {
                            const auto i = static_cast<std::size_t>(n);
                            if (done[i] == 0 && spent[i] < kFar &&
                                (node < 0 || spent[i] < spent[static_cast<std::size_t>(node)])) {
                                node = n;
                            }
                        }
                        if (node < 0) {
                            break;
                        }
                        done[static_cast<std::size_t>(node)] = 1;
                        for (std::size_t w = 0; w < m_plan.ways.size(); ++w) {
                            const Way& way = m_plan.ways[w];
                            if (way.from < 0 || (way.from != node && way.to != node) || marshy(way)) {
                                continue;
                            }
                            const auto next = static_cast<std::size_t>(way.from == node ? way.to : way.from);
                            const std::int32_t so = spent[static_cast<std::size_t>(node)] + legLength(way);
                            if (so < spent[next]) {
                                spent[next] = so;
                                came[next] = static_cast<std::int32_t>(w);
                            }
                        }
                    }
                    for (std::int32_t to = 0; to < nodes; ++to) {
                        const std::int32_t total = spent[static_cast<std::size_t>(to)];
                        if (to == from || total == kFar || total < wanted) {
                            continue;
                        }
                        std::vector<std::int32_t> chain;
                        std::int32_t through = home(from) ? 0 : 1;
                        std::int32_t fronts = 0;
                        std::int32_t homes = home(from) ? 1 : 0;
                        for (std::int32_t at = to; at != from;) {
                            const std::int32_t w = came[static_cast<std::size_t>(at)];
                            const Way& way = m_plan.ways[static_cast<std::size_t>(w)];
                            chain.push_back(w);
                            through += home(at) ? 0 : 1;
                            homes += home(at) ? 1 : 0;
                            fronts += way.role == Role::Front ? legLength(way) : 0;
                            at = way.from == at ? way.to : way.from;
                        }
                        // A road leads somewhere: it does not come round to where it began.
                        const std::int32_t straight = distanceSub(entry, centre(to));
                        if (through < places || straight < total * 6 / 10) {
                            continue;
                        }
                        const std::int32_t score = straight + fronts / 2 - homes * 24 * kSub;
                        if (score > best) {
                            best = score;
                            begins = from;
                            chosen = std::move(chain);
                        }
                    }
                }
            }
            if (begins < 0) {
                m_plan.failures.emplace_back("stage 6: no long road");
            } else {
                addEdgeRoute(begins);
                chosen.push_back(m_plan.routes.back().ways[0]);
                for (const std::int32_t w : chosen) {
                    Way& way = m_plan.ways[static_cast<std::size_t>(w)];
                    way.kind = WayKind::Road;
                    way.longRoad = true;
                }
            }

            std::int32_t further = 0;
            for (const Route& made : m_plan.routes) {
                if (further == 2 || made.role != Role::Front) {
                    continue;
                }
                std::int32_t fresh = 0;
                for (const std::int32_t w : made.ways) {
                    const Way& way = m_plan.ways[static_cast<std::size_t>(w)];
                    fresh += way.kind == WayKind::Road || marshy(way) ? 0 : legLength(way);
                }
                if (fresh >= 40 * kSub) {
                    ++further;
                    for (const std::int32_t w : made.ways) {
                        Way& way = m_plan.ways[static_cast<std::size_t>(w)];
                        way.kind = marshy(way) ? way.kind : WayKind::Road;
                    }
                }
            }
        }

        // A river takes a bridge where a front way or a road goes over it, else a ford.
        void Planner::kinds() {
            for (std::size_t x = 0; x < m_plan.crossings.size(); ++x) {
                Crossing& crossing = m_plan.crossings[x];
                if (crossing.kind == CrossingKind::Marsh) {
                    continue;
                }
                core::RandomStream random = stream(m_plan, 6, 100 + static_cast<std::int32_t>(x));
                if (m_plan.lines[static_cast<std::size_t>(crossing.line)].kind == LineKind::River) {
                    const bool road = std::ranges::any_of(m_plan.ways, [&](const Way& way) {
                        return way.kind == WayKind::Road &&
                               std::ranges::find(way.crossings, static_cast<std::int32_t>(x)) !=
                                   way.crossings.end();
                    });
                    const bool bridge = road || crossing.role == Role::Front;
                    crossing.kind = bridge ? CrossingKind::Bridge : CrossingKind::Ford;
                    crossing.width = bridge ? 4 : 2;
                } else if (std::ranges::find(m_alone, static_cast<std::int32_t>(x)) != m_alone.end() ||
                           (m_plan.intent.manner == Manner::Broad && crossing.role != Role::Front &&
                            random.below(2) == 0)) {
                    // The only way between two enemies through a range is too wide for one troop to shut.
                    crossing.kind = CrossingKind::Break;
                    crossing.width = random.between(16, 28);
                } else {
                    crossing.kind = CrossingKind::Pass;
                    crossing.width = random.between(6, 10);
                }
            }
        }

        void Planner::run() {
            enemies();
            allies();
            everyPlace();
            roundEnds();
            joinAll();
            marsh();
            roads();
            kinds();
        }

        // Takes line `drop` out of the plan, with every line that rests on it, and frees their cells.
        void dropLine(Plan& plan, std::size_t drop) {
            std::vector<std::int32_t> kept(plan.lines.size(), -1); // the new index of each line
            std::int32_t count = 0;
            for (std::size_t l = 0; l < plan.lines.size(); ++l) {
                const std::int32_t on = plan.lines[l].joins;
                if (l != drop && (on < 0 || kept[static_cast<std::size_t>(on)] >= 0)) {
                    kept[l] = count++;
                }
            }
            for (Cell& cell : plan.cells) {
                if (cell.closed == Closed::Line) {
                    const std::int32_t now = kept[static_cast<std::size_t>(cell.owner)];
                    cell.owner = now;
                    cell.closed = now < 0 ? Closed::None : Closed::Line;
                }
            }
            for (Deposit& deposit : plan.deposits) {
                if (deposit.line >= 0) {
                    deposit.line = kept[static_cast<std::size_t>(deposit.line)];
                }
            }
            std::vector<Line> lines;
            for (std::size_t l = 0; l < plan.lines.size(); ++l) {
                if (kept[l] >= 0) {
                    Line line = std::move(plan.lines[l]);
                    if (line.joins >= 0) {
                        line.joins = kept[static_cast<std::size_t>(line.joins)];
                    }
                    lines.push_back(std::move(line));
                }
            }
            plan.lines = std::move(lines);
        }

        // The task of line `l` beside those of the lines before it, or none when it would only repeat one.
        bool giveTask(Plan& plan, std::size_t l) {
            Line& line = plan.lines[l];
            const std::int32_t players = plan.settings.players;
            const std::span<const Line> before(plan.lines.data(), l);
            std::uint32_t mask = 0;
            bool enemies = false;
            for (std::int32_t p = 1; p < players; ++p) {
                if (separates(line, plan.nodes[0].centre, plan.nodes[static_cast<std::size_t>(p)].centre)) {
                    mask |= 1U << p;
                }
            }
            for (std::int32_t a = 0; a < players; ++a) {
                for (std::int32_t b = a + 1; b < players; ++b) {
                    enemies = enemies || (plan.nodes[static_cast<std::size_t>(a)].team !=
                                              plan.nodes[static_cast<std::size_t>(b)].team &&
                                          (mask >> a & 1U) != (mask >> b & 1U));
                }
            }
            if (enemies && std::ranges::none_of(before, [&](const Line& other) {
                    return other.task == LineTask::Part && other.parted == mask;
                })) {
                line.task = LineTask::Part;
                line.parted = mask;
                return true;
            }

            // A lake in the middle half of the map is what armies meet at.
            for (std::size_t end = 0; end < line.ends.size(); ++end) {
                const Point tip = end == 0 ? line.points.front() : line.points.back();
                if (line.ends[end] == LineEnd::Lake && tip.x >= plan.settings.width * kSub / 4 &&
                    tip.x <= plan.settings.width * kSub * 3 / 4 && tip.y >= plan.settings.height * kSub / 4 &&
                    tip.y <= plan.settings.height * kSub * 3 / 4 &&
                    std::ranges::none_of(before,
                                         [](const Line& other) { return other.task == LineTask::Feed; })) {
                    line.task = LineTask::Feed;
                    return true;
                }
            }

            const std::vector<Sample> course = samplesOf(line);
            std::int32_t nearest = -1;
            std::int32_t least = kFar;
            for (std::int32_t p = 0; p < players; ++p) {
                const std::int32_t off =
                    edgeDistanceSub(course, plan.nodes[static_cast<std::size_t>(p)].centre);
                const bool taken = std::ranges::any_of(before, [&](const Line& other) {
                    return other.task == LineTask::Shield && other.shields == p;
                });
                if (!taken && off < least) {
                    least = off;
                    nearest = p;
                }
            }
            // Mines on a line that rests on this one, directly or through others, need it too.
            const bool carries = std::ranges::any_of(plan.deposits, [&](const Deposit& d) {
                std::int32_t on = d.line;
                while (on >= 0 && on != static_cast<std::int32_t>(l)) {
                    on = plan.lines[static_cast<std::size_t>(on)].joins;
                }
                return on >= 0;
            });
            if (nearest >= 0 && least <= kShieldReach * kSub) {
                line.task = LineTask::Shield;
                line.shields = nearest;
                return true;
            }
            if (carries) {
                line.task = LineTask::Carry;
                return true;
            }
            // The first line is the map's idea, and a map of both barriers keeps its second.
            if (l == 0 || (l == 1 && plan.intent.lead == Lead::Both)) {
                line.task = LineTask::Shield;
                line.shields = nearest;
                return true;
            }
            return false;
        }

    }

    Across acrossAt(const Line& line, Point at) {
        const std::vector<Sample> course = samplesOf(line);
        const auto nearest =
            std::ranges::min_element(course, {}, [&](const Sample& s) { return distanceSub(s.at, at); });
        const auto s = static_cast<std::size_t>(nearest->segment);
        const Point a = line.points[s];
        const Point b = line.points[s + 1];
        const std::int32_t length = std::max(distanceSub(a, b), 1);
        return {.at = nearest->at,
                .half = nearest->half,
                .along = {(b.x - a.x) * kSub / length, (b.y - a.y) * kSub / length}};
    }

    void giveLineTasks(Work& work) {
        Plan& plan = work.plan;
        bool dropped = false;
        for (std::size_t l = 0; l < plan.lines.size();) {
            if (giveTask(plan, l)) {
                ++l;
                continue;
            }
            dropLine(plan, l);
            plan.notes.emplace_back("a line left out: it repeats a task");
            dropped = true;
        }
        if (dropped) {
            settlePockets(work);
            floodRegions(plan);
        }
    }

    void planWays(Plan& plan) {
        Planner(plan).run();
    }

}
