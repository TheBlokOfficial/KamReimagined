#include "compose_work.hpp"

#include <cstdlib>

namespace kr::mapgen::compose {

    namespace {

        using namespace parts;

        constexpr std::int32_t kTownClear = 19 * kSub; // from a town to rock or water, at least
        constexpr std::int32_t kFootApart = 17 * kSub; // between two mine feet
        constexpr std::int32_t kFootHalf = 6 * kSub;   // half the level stretch a mine foot needs
        constexpr std::int32_t kApart = 8 * kSub;      // clear ground between two bodies
        constexpr std::int32_t kJoined = 4 * kSub;     // how deep two bodies of one rock overlap at least
        constexpr std::int32_t kCutsApart = 44 * kSub; // between two ways through bodies
        constexpr std::int32_t kEmptiest = 21 * kSub;  // the most open country without anything in it
        constexpr std::int32_t kLeastRadius = 5 * kSub / 2;

        // Composes one layout; the steps run in the order of run().
        class Composer {
        public:
            Composer(Layout& layout, std::int32_t attempt)
                : m_layout(layout), m_settings(layout.settings), m_attempt(attempt), m_grid(layout.settings) {
            }

            void run() {
                drawForm();
                carryMines();
                fillAreas();
                fillMeadows();
                nameMetals();
                cutWays();
                layRoads();
            }
            [[nodiscard]] const Grid& grid() const { return m_grid; }

        private:
            [[nodiscard]] core::RandomStream draws(Draw draw) const {
                return random(m_settings.seed, draw, m_attempt);
            }
            [[nodiscard]] Lie lie(Point p) const { return lieAt(m_settings, m_layout.homes, p); }
            [[nodiscard]] Point inside(Point p) const {
                return {std::clamp(p.x, 0, m_settings.width * kSub),
                        std::clamp(p.y, 0, m_settings.height * kSub)};
            }
            [[nodiscard]] static std::int32_t apart(Point a, Point b) { return length(a.x - b.x, a.y - b.y); }
            // The most a mass may reach from `p` before it crowds a town or the ground before a mine.
            [[nodiscard]] std::int32_t allowed(Point p) const {
                std::int32_t most = lie(p).near - kTownClear;
                for (const MineFoot& foot : m_layout.feet) {
                    most = std::min(most, apart(p, {foot.centre.x, foot.centre.y + 8 * kSub}) - 9 * kSub);
                }
                return most;
            }
            void add(Mass mass) {
                if (mass.spine.size() >= 2) {
                    m_layout.masses.push_back(std::move(mass));
                }
            }

            // The nodes at the map's edge that lie about evenly between two sides.
            [[nodiscard]] std::vector<std::int32_t> rimEnds() const {
                std::vector<std::pair<std::int32_t, std::int32_t>> found;
                for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                    const std::int32_t x = node % m_grid.width;
                    const std::int32_t y = node / m_grid.width;
                    if (x == 0 || y == 0 || x == m_grid.width - 1 || y == m_grid.height - 1) {
                        const Lie there = lie(m_grid.point(node));
                        found.emplace_back(there.rim + std::max(28 * kSub - there.near, 0) * 4, node);
                    }
                }
                std::ranges::sort(found);
                std::vector<std::int32_t> nodes;
                for (const auto& [rim, node] : found) {
                    if (rim <= std::max(found.front().first * 2, 14 * kSub)) {
                        nodes.push_back(node);
                    }
                }
                return nodes;
            }

            // A winding line between two nodes along the ground halfway between the sides, a point about
            // every 9 tiles. An end at the map's edge is carried on to it.
            [[nodiscard]] std::vector<Point> frontier(std::int32_t from, std::int32_t to,
                                                      core::RandomStream& stream) const {
                using Entry = std::pair<std::int32_t, std::int32_t>;
                const core::ValueNoise bends = mapgen::detail::fieldNoise(
                    m_settings.seed, static_cast<std::uint32_t>(m_attempt), mapgen::detail::Pass::Compose, 0,
                    7, m_grid.width, m_grid.height);
                std::vector<std::int32_t> cost(at(m_grid.nodes()), kFar);
                std::vector<std::int32_t> parent(cost.size(), -1);
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                cost[at(from)] = 0;
                open.emplace(0, from);
                while (!open.empty()) {
                    const auto [reached, node] = open.top();
                    open.pop();
                    for (std::size_t step = 0; step < 8 && reached == cost[at(node)]; ++step) {
                        const std::int32_t next = m_grid.next(node, step);
                        if (next < 0) {
                            continue;
                        }
                        const Lie there = lie(m_grid.point(next));
                        const std::int32_t rough =
                            20 + std::min(there.rim / kSub, 60) * 2 +
                            std::max(27 - there.near / kSub, 0) * 60 +
                            std::abs(bends.sample(next % m_grid.width, next / m_grid.width).toInt() - 128);
                        const std::int32_t sum = reached + rough * (step % 2 == 0 ? 5 : 7);
                        if (sum < cost[at(next)]) {
                            cost[at(next)] = sum;
                            parent[at(next)] = node;
                            open.emplace(sum, next);
                        }
                    }
                }
                std::vector<std::int32_t> nodes;
                for (std::int32_t node = to; node >= 0; node = parent[at(node)]) {
                    nodes.push_back(node);
                }
                std::vector<Point> line;
                for (std::size_t i = 0; i < nodes.size(); ++i) {
                    const bool end = i == 0 || i + 1 == nodes.size();
                    if (!end && (i % 2 != 0 || i + 2 >= nodes.size())) {
                        continue;
                    }
                    Point p = m_grid.point(nodes[i]);
                    if (end) {
                        const std::int32_t x = nodes[i] % m_grid.width;
                        const std::int32_t y = nodes[i] / m_grid.width;
                        p.x = x == 0 ? 0 : (x == m_grid.width - 1 ? m_settings.width * kSub : p.x);
                        p.y = y == 0 ? 0 : (y == m_grid.height - 1 ? m_settings.height * kSub : p.y);
                    } else {
                        p.x += stream.signedRange(2 * kSub);
                        p.y += stream.signedRange(2 * kSub);
                    }
                    line.push_back(p);
                }
                std::ranges::reverse(line);
                return line;
            }

            // A body along `line`, `thin` in general and up to `head` and `tail` broad within `reach` of
            // its two ends, held off the towns all along. All in sub-units.
            [[nodiscard]] Mass bodied(const std::vector<Point>& line, std::int32_t thin, std::int32_t head,
                                      std::int32_t tail, std::int32_t reach,
                                      core::RandomStream& stream) const {
                Mass mass{.material = m_layout.intent.material};
                const std::vector<std::int32_t> arc = mapgen::detail::arcs(line);
                for (std::size_t i = 0; i < line.size(); ++i) {
                    std::int32_t radius = thin * stream.between(80, 135) / 100;
                    for (const auto& [size, away] :
                         {std::pair{head, arc[i]}, std::pair{tail, arc.back() - arc[i]}}) {
                        const std::int32_t part = std::max(reach - away, 0) * 3 / 2;
                        radius = std::max(radius, std::min(size, thin + std::max(size - thin, 0) / kSub *
                                                                            part / (reach / kSub)));
                    }
                    mass.spine.push_back(line[i]);
                    mass.radius.push_back(
                        std::clamp(allowed(line[i]), kLeastRadius, std::max(radius, kLeastRadius)));
                }
                return mass;
            }

            void drawForm() {
                const Task task = m_layout.intent.task;
                if (task == Task::None) {
                    return;
                }
                core::RandomStream stream = draws(Draw::Form);
                const bool water = m_layout.intent.material == Material::Water;
                const std::int32_t thin =
                    water ? stream.between(46, 66) : m_layout.intent.rangeHalf * kSub * 4 / 5;
                const std::vector<std::int32_t> ends = rimEnds();
                const std::int32_t from = ends[at(stream.below(static_cast<std::int32_t>(ends.size())))];
                std::int64_t farthest = 0;
                for (const std::int32_t node : ends) {
                    farthest = std::max(farthest, squared(m_grid.point(from), m_grid.point(node)));
                }
                std::vector<std::int32_t> far;
                for (const std::int32_t node : ends) {
                    if (squared(m_grid.point(from), m_grid.point(node)) * 2 >= farthest) {
                        far.push_back(node);
                    }
                }
                const std::int32_t to = far[at(stream.below(static_cast<std::int32_t>(far.size())))];
                const std::int32_t head = stream.between(13, 27) * kSub;
                const std::int32_t tail = stream.between(13, 27) * kSub;
                const std::int32_t reach = stream.between(26, 48) * kSub;
                if (task == Task::Lead) {
                    drawArc(stream, from, thin);
                    return;
                }
                const std::vector<Point> line = frontier(from, to, stream);
                const auto count = static_cast<std::int32_t>(line.size());
                if (task == Task::Flanks && count >= 7) {
                    const std::int32_t open = std::max(count * stream.between(38, 60) / 100, 3);
                    const std::int32_t first =
                        std::clamp((count - open) * stream.between(30, 70) / 100, 2, count - open - 2);
                    // Water that ends in open country ends as a lake.
                    const std::int32_t inner = water ? 9 * kSub : 0;
                    add(bodied({line.begin(), line.begin() + first}, thin, head, inner, reach, stream));
                    add(bodied({line.begin() + first + open, line.end()}, thin, inner, tail, reach, stream));
                    return;
                }
                // A ridge may stop short of the far edge, which leaves a way round it.
                const std::int32_t shorter = water ? 0 : std::max(stream.between(-20, 32), 0);
                Mass mass = bodied({line.begin(), line.end() - count * shorter / 100}, thin, head,
                                   stream.below(3) == 0 ? tail : 0, reach, stream);
                // A wide place on the way: a lake on the river, a knot in the ridge.
                const auto points = static_cast<std::int32_t>(mass.spine.size());
                if (stream.below(100) < 65 && points > 7) {
                    const std::int32_t knot = stream.between(points / 3, points * 2 / 3);
                    const std::int32_t most = stream.between(10, 19) * kSub;
                    for (std::int32_t i = 1; i + 1 < points; ++i) {
                        const std::int32_t size = most * (3 - std::abs(i - knot)) / 3;
                        mass.radius[at(i)] = std::max(mass.radius[at(i)],
                                                      std::min(size, allowed(mass.spine[at(i)]) - 5 * kSub));
                    }
                }
                add(std::move(mass));
            }

            // A body bent round an open space between the sides, and a river or ridge that carries it on
            // to the map's edge.
            void drawArc(core::RandomStream& stream, std::int32_t edge, std::int32_t thin) {
                std::int32_t best = 0;
                std::int32_t score = kFar;
                for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                    const Point p = m_grid.point(node);
                    const Lie there = lie(p);
                    const std::int32_t border =
                        std::min({p.x, p.y, m_settings.width * kSub - p.x, m_settings.height * kSub - p.y});
                    const std::int32_t value = there.rim * 2 - std::min(there.near, 60 * kSub) +
                                               std::max(34 * kSub - border, 0) * 2 + stream.below(6 * kSub);
                    if (value < score) {
                        score = value;
                        best = node;
                    }
                }
                const Point centre = m_grid.point(best);
                const std::int32_t room = std::clamp(lie(centre).near - 22 * kSub, 13 * kSub, 36 * kSub);
                const std::int32_t thick = std::clamp(room / 3, 5 * kSub, 10 * kSub);
                const std::int32_t sweep = kTurn * stream.between(28, 62) / 100;
                const std::int32_t start = stream.below(kTurn);
                constexpr std::int32_t kSteps = 8;
                Mass arc{.material = m_layout.intent.material};
                for (std::int32_t i = 0; i <= kSteps; ++i) {
                    const Point way = direction(start + sweep * i / kSteps);
                    const std::int32_t out = (room - thick) * stream.between(86, 114) / 100;
                    const std::int32_t full = 65 + 60 * (kSteps - std::abs(2 * i - kSteps)) / kSteps;
                    arc.spine.push_back(
                        inside({centre.x + way.x * out / 1024, centre.y + way.y * out / 1024}));
                    arc.radius.push_back(std::max(thick * full / 100, 3 * kSub));
                }
                const Point root = arc.spine[at(kSteps / 2)];
                add(std::move(arc));
                if (stream.below(100) < 70) {
                    std::vector<Point> line = frontier(m_grid.nodeAt(root), edge, stream);
                    line.front() = root;
                    add(bodied(line, thin, 0, stream.between(12, 24) * kSub, 34 * kSub, stream));
                }
            }

            // The mass whose body holds `p`, or -1.
            [[nodiscard]] std::int32_t massAt(Point p) const {
                for (std::size_t m = 0; m < m_layout.masses.size(); ++m) {
                    bool held = false;
                    segments(m_layout.masses[m], [&](Point a, Point b, std::int32_t radius) {
                        held = held || squaredToSegment(p, a, b) < std::int64_t{radius} * radius;
                    });
                    if (held) {
                        return static_cast<std::int32_t>(m);
                    }
                }
                return -1;
            }
            [[nodiscard]] bool footFits(Point foot) const {
                return foot.x >= 11 * kSub && foot.x <= (m_settings.width - 11) * kSub &&
                       foot.y >= 13 * kSub && foot.y <= (m_settings.height - 12) * kSub &&
                       std::ranges::all_of(m_layout.feet, [&](const MineFoot& other) {
                           return apart(foot, other.centre) >= kFootApart;
                       });
            }

            // Takes the nearest south slope of rock already there that can hold the player's mines.
            bool seekFoot(std::int32_t player, Metal metal) {
                const Point home = m_layout.homes[at(player)];
                MineFoot best{.player = player, .metal = metal};
                std::int32_t shortest = 37 * kSub;
                for (std::int32_t column = -36; column <= 36; column += 3) {
                    const std::int32_t x = home.x + column * kSub;
                    std::int32_t open = 0;
                    for (std::int32_t y = std::min(home.y + 14 * kSub, m_settings.height * kSub);
                         y >= std::max(home.y - 36 * kSub, 0); y -= kSub) {
                        const std::int32_t mass = massAt({x, y});
                        if (mass < 0) {
                            ++open;
                            continue;
                        }
                        const std::int32_t before = std::exchange(open, 0);
                        const Mass& body = m_layout.masses[at(mass)];
                        const std::int32_t away = apart({x, y}, home);
                        const auto same = [&](std::int32_t aside, std::int32_t down) {
                            return massAt({x + aside, y + down * kSub}) == mass;
                        };
                        const auto free = [&](std::int32_t aside) {
                            return massAt({x + aside, y + 4 * kSub}) < 0;
                        };
                        if (before < 10 || away >= shortest || away < 14 * kSub ||
                            body.material != Material::Rock ||
                            (body.metal != Metal::None && body.metal != metal) || !footFits({x, y}) ||
                            !same(0, -7) || !same(-kFootHalf, -3) || !same(kFootHalf, -3) ||
                            !free(-kFootHalf) || !free(kFootHalf) || lie({x, y}).near + 5 * kSub < away) {
                            continue;
                        }
                        shortest = away;
                        best.mass = mass;
                        best.centre = {x, y};
                    }
                }
                if (best.mass < 0) {
                    return false;
                }
                m_layout.masses[at(best.mass)].metal = metal;
                m_layout.feet.push_back(best);
                return true;
            }

            // Fits a new range between the bodies already there. From its third point on it narrows where it
            // would crowd something and ends where too little is left. False when its foot does not fit or
            // it would come close to a rock of its own metal without joining it.
            [[nodiscard]] bool settle(Mass& range) const {
                const auto own = [&](const Mass& other) {
                    return other.material == Material::Rock &&
                           (other.metal == Metal::None || other.metal == range.metal);
                };
                for (std::size_t i = 0; i < range.spine.size(); ++i) {
                    std::int32_t most = allowed(range.spine[i]);
                    for (const Mass& other : m_layout.masses) {
                        most =
                            own(other) ? most : std::min(most, clearance({other}, range.spine[i]) - kApart);
                    }
                    if (i < 2 && most < range.radius[i]) {
                        return false;
                    }
                    if (most < 7 * kSub / 2) {
                        range.spine.resize(i);
                        range.radius.resize(i);
                        break;
                    }
                    range.radius[i] = std::min(range.radius[i], most);
                }
                return std::ranges::all_of(m_layout.masses, [&](const Mass& other) {
                    std::int32_t closest = kFar;
                    for (std::size_t i = 0; i < range.spine.size() && own(other); ++i) {
                        closest = std::min(closest, clearance({other}, range.spine[i]) - range.radius[i]);
                    }
                    return closest >= kApart || closest <= -kJoined;
                });
            }

            // The points of a mountain in the manner of the map, from `from` on, `percent` of its usual
            // length, to the side `out` of north and south says. Its breadth swells and falls a little.
            void runOn(Mass& mountain, Point from, std::int32_t out, std::int32_t percent,
                       core::RandomStream& stream) const {
                const Intent& manner = m_layout.intent;
                const Point way = direction((manner.rangeHeading + stream.signedRange(2)) * 256 +
                                            (out < 0 ? kTurn / 2 : 0));
                const std::int32_t steps =
                    std::max(manner.rangeLength * percent * stream.between(85, 120) / 10000 / 9, 1);
                Point p = from;
                for (std::int32_t i = 1; i <= steps; ++i) {
                    const Point to{p.x + way.x * 9 * kSub / 1024 + stream.signedRange(2 * kSub),
                                   p.y + way.y * 9 * kSub / 1024 + stream.signedRange(2 * kSub)};
                    p = inside(to);
                    mountain.spine.push_back(p);
                    const std::int32_t taper = i == steps && p == to ? 70 : 100;
                    mountain.radius.push_back(manner.rangeHalf * kSub * taper / 100 *
                                              stream.between(85, 125) / 100);
                    if (!(p == to)) {
                        return;
                    }
                }
            }

            // Raises rock for the player's mines on the given side of the town, in the manner of the map's
            // mountains; shorter where no full one fits.
            bool raiseRange(std::int32_t player, Metal metal, std::int32_t side, core::RandomStream& stream) {
                const Point home = m_layout.homes[at(player)];
                for (std::int32_t attempt = 0; attempt < 500; ++attempt) {
                    const std::int32_t hand = attempt % 3 == 2 ? -side : side;
                    const bool flank = stream.below(100) < 35;
                    // Any slope within reach once the usual places are taken.
                    const bool pressed = attempt >= 90;
                    const std::int32_t aside = pressed
                                                   ? stream.between(0, 35)
                                                   : (flank ? stream.between(21, 31) : stream.between(6, 20));
                    const std::int32_t north = pressed
                                                   ? stream.between(-12, 34)
                                                   : (flank ? stream.between(0, 13) : stream.between(16, 26));
                    const Point foot{home.x + hand * aside * kSub, home.y - north * kSub};
                    if (!footFits(foot) ||
                        clearance(m_layout.masses, {foot.x, foot.y + 5 * kSub}) < 8 * kSub) {
                        continue;
                    }
                    Mass range{.role = Role::Range, .metal = metal};
                    const std::int32_t thick =
                        pressed ? 80 : std::clamp(m_layout.intent.rangeHalf * kSub, 80, 112);
                    // The heading runs from east by south to west, so its far sense climbs away north.
                    const std::int32_t out = m_layout.intent.rangeHeading < 4 || attempt % 4 == 3 ? hand : -1;
                    const std::int32_t east =
                        direction(m_layout.intent.rangeHeading * 256).x * out < 0 ? -1 : 1;
                    range.spine = {{foot.x - east * 6 * kSub, foot.y - thick},
                                   {foot.x + east * 6 * kSub, foot.y - thick}};
                    range.radius = {thick * stream.between(80, 100) / 100, thick};
                    runOn(range, range.spine.back(), out, attempt < 50 ? 100 : (attempt < 90 ? 45 : 12),
                          stream);
                    if (!settle(range)) {
                        continue;
                    }
                    m_layout.feet.push_back({.player = player,
                                             .mass = static_cast<std::int32_t>(m_layout.masses.size()),
                                             .metal = metal,
                                             .centre = foot});
                    m_layout.masses.push_back(std::move(range));
                    return true;
                }
                return false;
            }

            void carryMines() {
                core::RandomStream stream = draws(Draw::Ranges);
                // From the edges inwards, so that the towns inside find the ranges of the others.
                std::vector<std::pair<std::int32_t, std::int32_t>> order;
                for (std::int32_t p = 0; p < m_settings.players; ++p) {
                    const Point home = m_layout.homes[at(p)];
                    order.emplace_back(std::min({home.x, home.y, m_settings.width * kSub - home.x}), p);
                }
                std::ranges::sort(order);
                std::vector<std::string> fewest;
                std::vector<Mass> masses;
                std::vector<MineFoot> feet;
                const std::vector<Mass> before = m_layout.masses;
                for (std::int32_t round = 0; round < 6; ++round) {
                    std::vector<std::string> failures;
                    m_layout.masses = before;
                    m_layout.feet.clear();
                    std::size_t shut = order.size();
                    for (std::size_t i = 0; i < order.size(); ++i) {
                        const std::int32_t player = order[i].second;
                        if (!carryMinesOf(player, stream)) {
                            failures.push_back("no rock for the mines of player " +
                                               std::to_string(player + 1));
                            shut = std::min(shut, i);
                        }
                    }
                    if (round == 0 || failures.size() < fewest.size()) {
                        fewest = failures;
                        masses = m_layout.masses;
                        feet = m_layout.feet;
                    }
                    if (failures.empty()) {
                        break;
                    }
                    // The town left without room chooses first in the next round.
                    std::rotate(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(shut),
                                order.begin() + static_cast<std::ptrdiff_t>(shut) + 1);
                }
                m_layout.masses = masses;
                m_layout.feet = feet;
                m_layout.failures.insert(m_layout.failures.end(), fewest.begin(), fewest.end());
            }

            // Finds or raises rock for both metals of a player; false when one of them has no room.
            bool carryMinesOf(std::int32_t player, core::RandomStream& stream) {
                std::array<Metal, 2> metals{Metal::Iron, Metal::Gold};
                if (stream.below(2) == 0) {
                    std::swap(metals[0], metals[1]);
                }
                bool all = true;
                std::int32_t side = stream.below(2) == 0 ? 1 : -1;
                for (const Metal metal : metals) {
                    if (!seekFoot(player, metal) && !raiseRange(player, metal, side, stream)) {
                        all = false;
                        continue;
                    }
                    side = m_layout.feet.back().centre.x < m_layout.homes[at(player)].x ? 1 : -1;
                }
                return all;
            }

            // Massifs and lakes that close the edge of the map where ground is to spare, until the map has
            // its share.
            void fillAreas() {
                core::RandomStream stream = draws(Draw::Areas);
                for (std::int32_t area = 0; area < 16; ++area) {
                    std::int32_t wet = 0;
                    std::int32_t hard = 0;
                    for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                        const std::int32_t mass = massAt(m_grid.point(node));
                        if (mass >= 0) {
                            ++(m_layout.masses[at(mass)].material == Material::Water ? wet : hard);
                        }
                    }
                    if ((wet + hard) * 1000 >= m_layout.intent.share * m_grid.nodes()) {
                        return;
                    }
                    const bool water = stream.below(100) < (wet * 2 < hard ? 75 : 12);
                    const auto spare = [&](Point p) {
                        return std::min(allowed(p) - 2 * kSub, clearance(m_layout.masses, p) - kApart);
                    };
                    Point root{};
                    std::int32_t room = 0;
                    for (std::int32_t i = 0; i < 24; ++i) {
                        const bool level = stream.below(2) == 0;
                        const bool far = stream.below(2) == 0;
                        const Point p = level ? Point{stream.below(m_settings.width * kSub),
                                                      far ? m_settings.height * kSub : 0}
                                              : Point{far ? m_settings.width * kSub : 0,
                                                      stream.below(m_settings.height * kSub)};
                        if (spare(p) > room) {
                            room = spare(p);
                            root = p;
                        }
                    }
                    if (room < 7 * kSub) {
                        continue;
                    }
                    Mass body{.role = Role::Area, .material = water ? Material::Water : Material::Rock};
                    if (water) {
                        coast(body, root, std::min(room, stream.between(13, 25) * kSub), stream);
                    } else {
                        // A mountain that comes in from outside the map.
                        body.spine.push_back(root);
                        body.radius.push_back(std::min(room, m_layout.intent.rangeHalf * kSub * 5 / 4));
                        const Point way = direction(m_layout.intent.rangeHeading * 256);
                        const std::int64_t inwards =
                            std::int64_t{way.x} * (m_settings.width * kSub / 2 - root.x) +
                            std::int64_t{way.y} * (m_settings.height * kSub / 2 - root.y);
                        runOn(body, root, inwards < 0 ? -1 : 1, 100, stream);
                        if (!settle(body)) {
                            continue;
                        }
                    }

                    if (water && stream.below(100) < 60) {
                        leadRiver(body, stream);
                    }
                    add(std::move(body));
                }
            }

            // A water that lies along the map's edge and is broadest at `root`: to one side it draws in to a
            // headland and opens again into a smaller bay, to the other it runs out long and even.
            void coast(Mass& sea, Point root, std::int32_t size, core::RandomStream& stream) const {
                const bool level = root.y == 0 || root.y == m_settings.height * kSub;
                const std::int32_t hand = stream.below(2) == 0 ? 1 : -1;
                const std::array<std::int32_t, 4> bays{stream.between(35, 50), stream.between(60, 80),
                                                       stream.between(35, 55), 0};
                const std::array<std::int32_t, 4> calm{stream.between(75, 88), stream.between(55, 68),
                                                       stream.between(35, 48), 0};
                std::vector<std::pair<Point, std::int32_t>> shore{{root, size}};
                for (const auto& [profile, sense] : {std::pair{&bays, hand}, std::pair{&calm, -hand}}) {
                    for (std::int32_t i = 0; i < 3; ++i) {
                        const std::int32_t off = sense * (i + 1) * size * 9 / 10;
                        const Point p = level ? Point{root.x + off, root.y} : Point{root.x, root.y + off};
                        const std::int32_t radius = std::min({size * (*profile)[at(i)] / 100, allowed(p),
                                                              clearance(m_layout.masses, p) - kApart});
                        if (!(inside(p) == p) || radius < 4 * kSub) {
                            break;
                        }
                        shore.insert(sense == hand ? shore.end() : shore.begin(), {p, radius});
                    }
                }
                if (shore.size() == 1) {
                    shore.emplace_back(inside({root.x + 2 * kSub, root.y + 2 * kSub}), size);
                }
                for (const auto& [p, radius] : shore) {
                    sea.spine.push_back(p);
                    sea.radius.push_back(radius);
                }
            }

            // Carries a water on as a river to another edge of the map, where the way there is free.

            void leadRiver(Mass& lake, core::RandomStream& stream) const {
                const Point from = lake.spine.back();
                const Point root = lake.spine.front();
                for (std::int32_t tries = 0; tries < 40; ++tries) {
                    const std::int32_t along = stream.below(1025);
                    const std::int32_t x = m_settings.width * kSub;
                    const std::int32_t y = m_settings.height * kSub;
                    const std::int32_t border = stream.below(4);
                    const Point goal = border < 2 ? Point{x * along / 1024, border == 0 ? 0 : y}
                                                  : Point{border == 2 ? 0 : x, y * along / 1024};
                    const std::int32_t away = apart(goal, from);
                    if (away < 30 * kSub || away > 100 * kSub || apart(goal, root) < 60 * kSub) {
                        continue;
                    }
                    const Point side{(goal.y - from.y) / 5, (from.x - goal.x) / 5};
                    const std::int32_t bow = stream.signedRange(100);
                    const std::int32_t steps = away / (8 * kSub);
                    std::vector<Point> way;
                    bool free = true;
                    for (std::int32_t i = 1; i <= steps; ++i) {
                        const std::int32_t swell = bow * 4 * i * (steps - i) / (steps * steps);
                        const Point p =
                            inside({from.x + (goal.x - from.x) * i / steps + side.x * swell / 100,
                                    from.y + (goal.y - from.y) * i / steps + side.y * swell / 100});
                        way.push_back(p);
                        free = free && allowed(p) >= 5 * kSub &&
                               clearance(m_layout.masses, p) >= kApart + 4 * kSub;
                    }
                    if (!free) {
                        continue;
                    }
                    for (const Point& p : way) {
                        lake.spine.push_back(p);
                        lake.radius.push_back(stream.between(42, 58));
                    }
                    return;
                }
            }

            // Gives open country something of its own wherever a wide stretch has nothing: woods, knolls and
            // ponds. The ground of the towns stays calm.
            void fillMeadows() {
                core::RandomStream stream = draws(Draw::Meadows);
                bool knoll = stream.below(2) == 0;
                for (std::int32_t place = 0; place < 60; ++place) {
                    std::int32_t widest = 0;
                    Point centre{};
                    for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                        const Point p = m_grid.point(node);
                        std::int32_t free = std::min(lie(p).near - 6 * kSub, clearance(m_layout.masses, p));
                        for (const Wood& other : m_layout.woods) {
                            free = std::min(free, apart(p, other.centre) - other.radius);
                        }
                        if (free > widest) {
                            widest = free;
                            centre = p;
                        }
                    }
                    if (widest < kEmptiest) {
                        return;
                    }
                    centre = inside(
                        {centre.x + stream.signedRange(5 * kSub), centre.y + stream.signedRange(5 * kSub)});
                    const std::int32_t size = std::min(widest - 6 * kSub, stream.between(9, 18) * kSub);
                    const std::int32_t roll = stream.below(100);
                    if (roll < 62 || allowed(centre) < 14 * kSub ||
                        clearance(m_layout.masses, centre) < 20 * kSub) {
                        m_layout.woods.push_back({.centre = centre, .radius = size});
                        continue;
                    }
                    Mass body{.role = Role::Outcrop, .material = knoll ? Material::Rock : Material::Water};
                    knoll = !knoll;
                    const Point way = direction(stream.below(kTurn));
                    const std::int32_t half = stream.between(3, 8) * kSub;
                    for (const std::int32_t along : {-1, 0, 1}) {
                        body.spine.push_back(
                            inside({centre.x + way.x * along * half / 1024 + stream.signedRange(40),
                                    centre.y + way.y * along * half / 1024 + stream.signedRange(40)}));
                        body.radius.push_back(stream.between(4, 7) * kSub);
                    }
                    add(std::move(body));
                }
            }

            void nameMetals() {
                core::RandomStream stream = draws(Draw::Metals);
                const Metal form = stream.below(100) < 60 ? Metal::Iron : Metal::Gold;
                for (Mass& mass : m_layout.masses) {
                    if (mass.material == Material::Rock && mass.metal == Metal::None) {
                        const bool gold = stream.below(100) < 45;
                        mass.metal = mass.role == Role::Form ? form : (gold ? Metal::Gold : Metal::Iron);
                    }
                }
            }

            void closeGrid() {
                m_grid = Grid(m_settings);
                for (const Mass& mass : m_layout.masses) {
                    m_grid.close(mass);
                }
                for (const Cut& cut : m_layout.cuts) {
                    m_grid.open(cut);
                }
            }

            // Cuts the mass through at spine point `point`, drawing water in to what a bridge spans.
            void cutAt(std::int32_t index, std::int32_t point) {
                Mass& mass = m_layout.masses[at(index)];
                const Point before = mass.spine[at(point - 1)];
                const Point after = mass.spine[at(point + 1)];
                const std::int32_t along = std::max(apart(after, before), 1);
                const bool water = mass.material == Material::Water;
                if (water) {
                    mass.radius[at(point)] = std::min(mass.radius[at(point)], 50);
                    mass.radius[at(point - 1)] = std::min(mass.radius[at(point - 1)], 6 * kSub);
                    mass.radius[at(point + 1)] = std::min(mass.radius[at(point + 1)], 6 * kSub);
                }
                const std::int32_t half = mass.radius[at(point)] + 7 * kSub;
                m_layout.cuts.push_back(
                    {.mass = index,
                     .centre = mass.spine[at(point)],
                     .aside = {static_cast<std::int32_t>(std::int64_t{before.y - after.y} * half / along),
                               static_cast<std::int32_t>(std::int64_t{after.x - before.x} * half / along)},
                     .width = water ? 5 : 8});
                closeGrid();
            }

            // Cuts through the mass nearest to where a way is shut. False when another cut is in sight.
            bool cutNear(Point p) {
                std::int32_t mass = -1;
                std::int32_t point = -1;
                std::int32_t nearest = 60 * kSub;
                for (std::size_t m = 0; m < m_layout.masses.size(); ++m) {
                    const Mass& body = m_layout.masses[m];
                    for (std::size_t i = 1; i + 1 < body.spine.size(); ++i) {
                        const Point q = body.spine[i];
                        const std::int32_t away = apart(p, q) + body.radius[i];
                        const bool taken = std::ranges::any_of(m_layout.cuts,
                                                               [&](const Cut& cut) {
                                                                   return apart(cut.centre, q) < kCutsApart;
                                                               }) ||
                                           std::ranges::any_of(m_layout.feet, [&](const MineFoot& foot) {
                                               return apart(foot.centre, q) < 15 * kSub;
                                           });
                        if (!taken && away < nearest) {
                            nearest = away;
                            mass = static_cast<std::int32_t>(m);
                            point = static_cast<std::int32_t>(i);
                        }
                    }
                }
                if (mass < 0) {
                    return false;
                }
                cutAt(mass, point);
                return true;
            }

            // Cuts only where a town is shut off, on the shortest way to it, and once more through a long
            // form that parts the sides, far from the first, so that no single crossing decides a map.
            void cutWays() {
                closeGrid();
                const auto node = [&](std::size_t town) { return m_grid.nodeAt(m_layout.homes[town]); };
                for (std::size_t town = 1; town < m_layout.homes.size(); ++town) {
                    for (std::int32_t round = 0; round < 4; ++round) {
                        const std::vector<std::int32_t> side = m_grid.sides();
                        if (side[at(node(0))] == side[at(node(town))]) {
                            break;
                        }
                        const std::int32_t shut = m_grid.firstShut(m_grid.walk({node(0)}), node(town));
                        if (shut < 0 || !cutNear(m_grid.point(shut))) {
                            break;
                        }
                    }
                }
                const auto own =
                    std::ranges::count_if(m_layout.cuts, [](const Cut& cut) { return cut.mass == 0; });
                if (m_layout.intent.task != Task::Part || own != 1 ||
                    m_layout.masses.front().role != Role::Form) {
                    return;
                }
                const Mass& form = m_layout.masses.front();
                std::int32_t best = -1;
                std::int32_t score = -kFar;
                for (std::int32_t i = 2; i + 2 < static_cast<std::int32_t>(form.spine.size()); ++i) {
                    const Point p = form.spine[at(i)];
                    std::int32_t away = 80 * kSub;
                    for (const Cut& cut : m_layout.cuts) {
                        away = std::min(away, apart(p, cut.centre));
                    }
                    const std::int32_t value = away - 2 * form.radius[at(i)] - lie(p).near;
                    if (away >= kCutsApart && value > score) {
                        score = value;
                        best = i;
                    }
                }
                if (best >= 0) {
                    cutAt(0, best);
                }
            }

            // The walked ways from every town to its nearest enemy and its nearest ally.
            void layRoads() {
                std::vector<std::pair<std::int32_t, std::int32_t>> laid;
                const auto towns = static_cast<std::int32_t>(m_layout.homes.size());
                const auto node = [&](std::int32_t town) { return m_grid.nodeAt(m_layout.homes[at(town)]); };
                for (std::int32_t p = 0; p < towns; ++p) {
                    const std::vector<std::int32_t> cost = m_grid.walk({node(p)});
                    std::array<std::int32_t, 2> goals{-1, -1};
                    for (std::int32_t q = 0; q < towns; ++q) {
                        std::int32_t& goal = goals[m_settings.teamOf(q) == m_settings.teamOf(p) ? 1 : 0];
                        if (q != p && (goal < 0 || cost[at(node(q))] < cost[at(node(goal))])) {
                            goal = q;
                        }
                    }
                    for (const std::int32_t goal : goals) {
                        const std::pair pair{std::min(p, goal), std::max(p, goal)};
                        if (goal < 0 || std::ranges::find(laid, pair) != laid.end()) {
                            continue;
                        }
                        laid.push_back(pair);
                        const std::vector<std::int32_t> way = m_grid.trace(cost, node(goal));
                        std::vector<Point> road;
                        for (std::size_t i = 0; i < way.size(); ++i) {
                            if (i % 3 == 0 || i + 1 == way.size()) {
                                road.push_back(m_grid.point(way[i]));
                            }
                        }
                        m_layout.roads.push_back(std::move(road));
                    }
                }
            }

            Layout& m_layout;
            const Settings& m_settings;
            std::int32_t m_attempt;
            Grid m_grid;
        };

        Intent drawIntent(const Settings& settings, const Numbers& numbers) {
            core::RandomStream stream = random(settings.seed, Draw::Intent);
            const std::int32_t roll = stream.below(100);
            Intent intent;
            intent.task = roll < 45   ? Task::Part
                          : roll < 68 ? Task::Flanks
                          : roll < 86 ? Task::Lead
                                      : Task::None;
            intent.material = stream.below(2) == 0 ? Material::Water : Material::Rock;
            intent.share = stream.between(numbers.shareLow, numbers.shareHigh);
            // Long mountains are thick, short ones slight.
            const std::int32_t grandeur = stream.below(1001);
            intent.rangeLength = 24 + grandeur * 46 / 1000;
            intent.rangeHalf = 6 + grandeur * 5 / 1000 + stream.below(2);
            intent.rangeHeading = stream.below(32);
            return intent;
        }

    }

    Layout composeLayout(const Settings& settings, const Numbers& numbers) {
        Layout best{.settings = settings};
        const auto edge = [](std::int32_t tiles) { return tiles >= 96 && tiles <= 256; };
        if (!edge(settings.width) || !edge(settings.height) || settings.players < 2 ||
            settings.players > 12 || settings.teams == 1 || settings.teams < 0 ||
            settings.teams > settings.players) {
            best.failures.emplace_back("settings out of range");
            return best;
        }
        best.failures.emplace_back("the towns do not fit");
        std::int32_t spread = kFar;
        for (std::int32_t attempt = 0; attempt < numbers.attempts; ++attempt) {
            Towns towns = chooseTowns(settings, numbers, attempt);
            if (towns.nodes.empty()) {
                continue;
            }
            Layout layout{.settings = settings, .intent = drawIntent(settings, numbers)};
            const Grid empty(settings);
            for (const std::int32_t node : towns.nodes) {
                layout.homes.push_back(empty.point(node));
            }
            Composer composer(layout, attempt);
            composer.run();
            std::erase_if(towns.failures,
                          [](const std::string& failure) { return failure != "towns stand too close"; });
            judgeTowns(layout, numbers, composer.grid(), towns);
            layout.failures.insert(layout.failures.end(), towns.failures.begin(), towns.failures.end());
            if (best.homes.empty() || layout.failures.size() < best.failures.size() ||
                (layout.failures.size() == best.failures.size() && towns.spread < spread)) {
                best = std::move(layout);
                spread = towns.spread;
            }
            if (best.failures.empty()) {
                break;
            }
        }
        return best;
    }

}
