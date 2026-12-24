#include "compose_work.hpp"

#include <cstdlib>

namespace kr::mapgen::compose {

    namespace {

        using namespace parts;

        constexpr std::int32_t kTownClear = 19 * kSub; // from a town to rock or water, at least
        constexpr std::int32_t kFootApart = 18 * kSub; // between two mine feet
        constexpr std::int32_t kFootFar = 37;          // tiles from a town to its mines, at most
        constexpr std::int32_t kApart = 8 * kSub;      // clear ground between two bodies
        constexpr std::int32_t kJoined = 4 * kSub;     // how deep two bodies of one rock overlap at least
        constexpr std::int32_t kCutsApart = 44 * kSub; // between two ways through bodies
        constexpr std::int32_t kGrowth = 380;          // tenths of a tile a town grows, at most
        constexpr std::int32_t kUsedClear = 5 * kSub;  // beside ground that serves somebody
        constexpr std::int32_t kMostClosed = 300;      // of the map by rock and water, per mille
        constexpr std::int32_t kBroadest = 20 * kSub;  // of a sea or massif at the map's edge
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
                cutWays();
                layRoads();
                closeDeadGround();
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
                    drawCentre(stream, from, thin);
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

            // A body with the outline of a shore that has a direction. From its broadest place, of radius
            // `size`, it runs out long and even to one side and draws in to a headland before a smaller bay
            // on the other. `place(step)` is where it lies `step` steps along, -3..3, and `most(p)` how far
            // it may reach there; it ends where that is too little.
            template <typename Place, typename Most>
            [[nodiscard]] Mass shored(Mass body, std::int32_t size, const Place& place, const Most& most,
                                      core::RandomStream& stream) const {
                const std::array<std::int32_t, 3> bays{stream.between(38, 52), stream.between(62, 82),
                                                       stream.between(35, 55)};
                const std::array<std::int32_t, 3> calm{stream.between(75, 88), stream.between(55, 68),
                                                       stream.between(35, 48)};
                const std::int32_t hand = stream.below(2) == 0 ? 1 : -1;
                body.spine = {place(0)};
                body.radius = {size};
                for (const std::int32_t sense : {-1, 1}) {
                    const std::array<std::int32_t, 3>& profile = sense == hand ? bays : calm;
                    for (std::int32_t i = 0; i < 3; ++i) {
                        const Point p = place(sense * (i + 1));
                        const std::int32_t radius = std::min(size * profile[at(i)] / 100, most(p));
                        if (!(inside(p) == p) || radius < 4 * kSub) {
                            break;
                        }
                        body.spine.insert(sense < 0 ? body.spine.begin() : body.spine.end(), p);
                        body.radius.insert(sense < 0 ? body.radius.begin() : body.radius.end(), radius);
                    }
                }
                if (body.spine.size() == 1) {
                    const Point p = body.spine.front();
                    body.spine.push_back(inside({p.x + 2 * kSub, p.y + 2 * kSub}));
                    body.radius.push_back(size);
                }
                return body;
            }

            // A lake or a massif between the sides, which the ways go round; a lake may run out in a river
            // to the map's edge.
            void drawCentre(core::RandomStream& stream, std::int32_t edge, std::int32_t thin) {
                const auto border = [&](Point p) {
                    return std::min(
                        {p.x, p.y, m_settings.width * kSub - p.x, m_settings.height * kSub - p.y});
                };
                std::int32_t best = 0;
                std::int32_t score = kFar;
                for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                    const Point p = m_grid.point(node);
                    const Lie there = lie(p);
                    const std::int32_t value = there.rim * 2 - std::min(there.near, 60 * kSub) +
                                               std::max(34 * kSub - border(p), 0) * 2 +
                                               stream.below(6 * kSub);
                    if (value < score) {
                        score = value;
                        best = node;
                    }
                }
                const Point centre = m_grid.point(best);
                const bool water = m_layout.intent.material == Material::Water;
                const Point way = direction(water ? stream.below(kTurn) : m_layout.intent.rangeHeading * 256);
                const std::int32_t size =
                    std::clamp(allowed(centre) - 5 * kSub, 7 * kSub, stream.between(15, 22) * kSub);
                const std::int32_t bow = stream.signedRange(size / 6);
                add(shored(
                    {.material = m_layout.intent.material}, size,
                    [&](std::int32_t step) {
                        const std::int32_t along = step * size * 7 / 10;
                        const std::int32_t aside = step * step * bow;
                        return Point{centre.x + (way.x * along - way.y * aside) / 1024,
                                     centre.y + (way.y * along + way.x * aside) / 1024};
                    },
                    [&](Point p) { return std::min(allowed(p) - 3 * kSub, border(p) - 14 * kSub); }, stream));
                if (water && stream.below(100) < 70) {
                    const Point root = m_layout.masses.back().spine.back();
                    std::vector<Point> line = frontier(m_grid.nodeAt(root), edge, stream);
                    line.front() = root;
                    add(bodied(line, thin, 0, stream.between(12, 24) * kSub, 34 * kSub, stream));
                }
            }

            // From `p` to the nearest mass of the material, in sub-units; negative inside one.
            [[nodiscard]] std::int32_t clear(Point p, Material material) const {
                std::int32_t nearest = kFar;
                for (const Mass& mass : m_layout.masses) {
                    nearest = mass.material == material ? std::min(nearest, clearance(mass, p)) : nearest;
                }
                return nearest;
            }

            // What stands on every vertex of the map, row-major.
            enum class Stand : std::uint8_t { Open, Water, Rock };
            using Field = std::vector<Stand>;

            void lay(Field& field, const Mass& mass) const {
                const std::int32_t side = m_settings.width + 1;
                segments(mass, [&](Point a, Point b, std::int32_t radius) {
                    for (std::int32_t y = std::max((std::min(a.y, b.y) - radius) / kSub, 0);
                         y <= std::min((std::max(a.y, b.y) + radius) / kSub, m_settings.height); ++y) {
                        for (std::int32_t x = std::max((std::min(a.x, b.x) - radius) / kSub, 0);
                             x <= std::min((std::max(a.x, b.x) + radius) / kSub, m_settings.width); ++x) {
                            if (squaredToSegment({x * kSub, y * kSub}, a, b) <
                                std::int64_t{radius} * radius) {
                                field[at(y * side + x)] =
                                    mass.material == Material::Water ? Stand::Water : Stand::Rock;
                            }
                        }
                    }
                });
            }

            // Whether the slope of rock whose lowest vertex in its column is (x, y) goes on for `half`
            // columns to both sides without a step too steep for mines, with rock behind it and open ground
            // before it.
            [[nodiscard]] bool slopeHolds(const Field& field, std::int32_t x, std::int32_t y,
                                          std::int32_t half) const {
                const auto stands = [&](std::int32_t vx, std::int32_t vy) {
                    return field[at(vy * (m_settings.width + 1) + vx)];
                };
                const auto open = [&](std::int32_t vx, std::int32_t from, std::int32_t to) {
                    for (std::int32_t vy = from; vy <= to; ++vy) {
                        if (stands(vx, vy) != Stand::Open) {
                            return false;
                        }
                    }
                    return true;
                };
                if (stands(x, y - 8) != Stand::Rock || !open(x, y + 1, y + 11)) {
                    return false;
                }
                for (const std::int32_t sense : {-1, 1}) {
                    std::int32_t row = y;
                    for (std::int32_t i = 1; i <= half; ++i) {
                        const std::int32_t column = x + sense * i;
                        const std::int32_t before = row;
                        for (const std::int32_t step : {0, 1, -1, 2, -2}) {
                            if (stands(column, before + step) == Stand::Rock &&
                                stands(column, before + step + 1) == Stand::Open) {
                                row = before + step;
                                break;
                            }
                        }
                        if (stands(column, row) != Stand::Rock || std::abs(row - y) > i ||
                            stands(column, row - (i == half ? 3 : 5)) != Stand::Rock ||
                            !open(column, row + 1, row + 5)) {
                            return false;
                        }
                    }
                }
                return true;
            }

            // For each metal the player has no mines of yet, the slope best placed for them, when there is
            // one. The second is sought beside the first, so that one mountain carries both.
            [[nodiscard]] std::vector<MineFoot> seekFeet(const Field& field, std::int32_t player) const {
                const Point home = m_layout.homes[at(player)];
                std::vector<MineFoot> feet = m_layout.feet;
                for (const Metal metal : {Metal::Iron, Metal::Gold}) {
                    if (std::ranges::any_of(m_layout.feet, [&](const MineFoot& foot) {
                            return foot.player == player && foot.metal == metal;
                        })) {
                        continue;
                    }
                    MineFoot best{.player = player, .metal = metal};
                    std::int32_t lowest = kFar;
                    for (std::int32_t x = std::max(home.x / kSub - kFootFar, 11);
                         x <= std::min(home.x / kSub + kFootFar, m_settings.width - 11); x += 2) {
                        for (std::int32_t y = std::max(home.y / kSub - kFootFar, 12);
                             y <= std::min(home.y / kSub + 14, m_settings.height - 18); ++y) {
                            const std::size_t i = at(y * (m_settings.width + 1) + x);
                            if (field[i] != Stand::Rock ||
                                field[i + at(m_settings.width + 1)] != Stand::Open) {
                                continue;
                            }
                            const Point foot{x * kSub, y * kSub};
                            const std::int32_t away = apart(foot, home);
                            std::int32_t value = away;
                            bool free = away >= 14 * kSub && away <= kFootFar * kSub &&
                                        lie(foot).near + 10 * kSub >= away;
                            for (const MineFoot& other : feet) {
                                const std::int32_t between = apart(foot, other.centre);
                                free = free && between >= kFootApart;
                                value += other.player == player ? between / 2 : 0;
                                // Neighbouring mines of one metal keep a mountain from stripes.
                                value += other.metal != metal && between < 30 * kSub ? 8 * kSub : 0;
                            }
                            if (free && value < lowest &&
                                slopeHolds(field, x, y, metal == Metal::Iron ? 7 : 6)) {
                                lowest = value;
                                best.centre = foot;
                            }
                        }
                    }
                    if (lowest != kFar) {
                        feet.push_back(best);
                    }
                }
                feet.erase(feet.begin(), feet.begin() + static_cast<std::ptrdiff_t>(m_layout.feet.size()));
                return feet;
            }

            // Which way the water nearest to `p` runs there, or the way of the map's mountains when none is
            // near.
            [[nodiscard]] Point wayAt(Point p, core::RandomStream& stream) const {
                Point way = direction(m_layout.intent.rangeHeading * 256 + stream.signedRange(kTurn / 40));
                std::int64_t nearest = std::int64_t{34 * kSub} * (34 * kSub);
                for (const Mass& mass : m_layout.masses) {
                    if (mass.material != Material::Water) {
                        continue;
                    }
                    segments(mass, [&](Point a, Point b, std::int32_t) {
                        const std::int64_t away = squaredToSegment(p, a, b);
                        const std::int32_t run = apart(a, b);
                        if (away < nearest && run > 0) {
                            nearest = away;
                            way = {(b.x - a.x) * 1024 / run, (b.y - a.y) * 1024 / run};
                        }
                    });
                }
                return way;
            }

            // A mountain in the manner of the map that bounds the town's ground on one side, mostly the
            // north, cut short where it would crowd something; without points where it does not fit.
            // `percent` is of the usual length. It joins other rock well or stays clear of it.
            [[nodiscard]] Mass raiseMountain(Point home, std::int32_t percent,
                                             core::RandomStream& stream) const {
                const Intent& manner = m_layout.intent;
                // A short one in a crowded place is as slight as mines allow.
                const std::int32_t half = (percent < 70 ? 8 : manner.rangeHalf) * kSub;
                const std::int32_t off = half + kTownClear + stream.between(0, 9) * kSub;
                const bool flank = stream.below(100) < 30;
                const Point centre =
                    inside(flank ? Point{home.x + (stream.below(2) == 0 ? off : -off),
                                         home.y - stream.between(0, 24) * kSub}
                                 : Point{home.x + stream.signedRange((percent < 70 ? 36 : 28) * kSub),
                                         home.y - off});
                const Point way = wayAt(centre, stream);
                const std::int32_t reach =
                    std::max(manner.rangeLength * percent * stream.between(85, 120) / 10000 / 16, 1);
                const std::int32_t bow = stream.signedRange(9 * kSub);
                Mass mountain{.role = Role::Range};
                for (const std::int32_t sense : {-1, 1}) {
                    for (std::int32_t i = sense < 0 ? 0 : 1; i <= reach; ++i) {
                        const std::int32_t along = sense * i * 8 * kSub;
                        const std::int32_t aside = bow * i * i / (reach * reach);
                        const Point p{centre.x + (way.x * along - way.y * aside) / 1024,
                                      centre.y + (way.y * along + way.x * aside) / 1024};
                        const std::int32_t usual =
                            half * (i == reach ? 70 : 100) / 100 * stream.between(85, 122) / 100;
                        const std::int32_t radius =
                            std::min({usual, allowed(p), clear(p, Material::Water) - kApart});
                        if (!(inside(p) == p) || radius < 5 * kSub) {
                            break;
                        }
                        mountain.spine.insert(sense < 0 ? mountain.spine.begin() : mountain.spine.end(), p);
                        mountain.radius.insert(sense < 0 ? mountain.radius.begin() : mountain.radius.end(),
                                               radius);
                    }
                    if (mountain.spine.empty()) {
                        return mountain;
                    }
                }
                std::int32_t closest = kFar;
                for (std::size_t i = 0; i < mountain.spine.size(); ++i) {
                    closest =
                        std::min(closest, clear(mountain.spine[i], Material::Rock) - mountain.radius[i]);
                }
                if (closest < kApart && closest > (percent < 70 ? 0 : -kJoined)) {
                    mountain.spine.clear();
                }
                return mountain;
            }

            // Finds slopes for the player's mines on the rock already there, or raises up to three mountains
            // that have them; false when that does not give both metals.
            bool carryMinesOf(std::int32_t player, core::RandomStream& stream) {
                Field field(at((m_settings.width + 1) * (m_settings.height + 1)), Stand::Open);
                for (const Mass& mass : m_layout.masses) {
                    lay(field, mass);
                }
                std::vector<MineFoot> found = seekFeet(field, player);
                std::size_t count = found.size();
                m_layout.feet.insert(m_layout.feet.end(), found.begin(), found.end());
                for (std::int32_t raised = 0; raised < 3 && count < 2; ++raised) {
                    Mass best;
                    std::int32_t most = 0;
                    std::int32_t fits = 0;
                    for (std::int32_t tries = 0; tries < 400 && fits < 12; ++tries) {
                        Mass mountain = raiseMountain(m_layout.homes[at(player)],
                                                      tries < 80 ? 100 : (tries < 160 ? 70 : 45), stream);
                        if (mountain.spine.size() < 3) {
                            continue;
                        }
                        Field with = field;
                        lay(with, mountain);
                        std::vector<MineFoot> feet = seekFeet(with, player);
                        const std::int32_t value = static_cast<std::int32_t>(feet.size()) * 100 +
                                                   static_cast<std::int32_t>(mountain.spine.size());
                        if (feet.empty() || value <= most) {
                            continue;
                        }
                        ++fits;
                        most = value;
                        best = std::move(mountain);
                        found = std::move(feet);
                    }
                    if (most == 0) {
                        break;
                    }
                    lay(field, best);
                    add(std::move(best));
                    count += found.size();
                    m_layout.feet.insert(m_layout.feet.end(), found.begin(), found.end());
                }
                return count == 2;
            }

            void carryMines() {
                core::RandomStream stream = draws(Draw::Ranges);
                // From the edges inwards, so that the towns inside find the mountains of the others.
                std::vector<std::pair<std::int32_t, std::int32_t>> order;
                for (std::int32_t p = 0; p < m_settings.players; ++p) {
                    const Point home = m_layout.homes[at(p)];
                    order.emplace_back(std::min({home.x, home.y, m_settings.width * kSub - home.x}), p);
                }
                std::ranges::sort(order);
                const std::vector<Mass> before = m_layout.masses;
                Layout best;
                for (std::int32_t round = 0; round < 4; ++round) {
                    m_layout.masses = before;
                    m_layout.feet.clear();
                    m_layout.failures.clear();
                    std::size_t shut = order.size();
                    for (std::size_t i = 0; i < order.size(); ++i) {
                        const std::int32_t player = order[i].second;
                        if (!carryMinesOf(player, stream)) {
                            m_layout.failures.push_back("no rock for the mines of player " +
                                                        std::to_string(player + 1));
                            shut = std::min(shut, i);
                        }
                    }
                    if (round == 0 || m_layout.failures.size() < best.failures.size()) {
                        best = m_layout;
                    }
                    if (best.failures.empty()) {
                        break;
                    }
                    // The town left without room chooses first in the next round.
                    std::rotate(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(shut),
                                order.begin() + static_cast<std::ptrdiff_t>(shut) + 1);
                }
                m_layout = std::move(best);
            }

            // The nodes of land that serves somebody: as much ground nearest to each town as the poorest of
            // them has to grow into, the ways between any two towns and the ground before the mines.
            [[nodiscard]] std::vector<Point> usedGround() const {
                const std::size_t towns = m_layout.homes.size();
                std::vector<std::vector<std::int32_t>> walks;
                for (const Point& home : m_layout.homes) {
                    walks.push_back(m_grid.walk({m_grid.nodeAt(home)}));
                }
                std::vector<std::vector<std::pair<std::int32_t, std::int32_t>>> rooms(towns);
                for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                    std::size_t nearest = 0;
                    for (std::size_t town = 1; town < towns; ++town) {
                        nearest = walks[town][at(node)] < walks[nearest][at(node)] ? town : nearest;
                    }
                    if (walks[nearest][at(node)] <= kGrowth &&
                        clearance(m_layout.masses, m_grid.point(node)) > 0) {
                        rooms[nearest].emplace_back(walks[nearest][at(node)], node);
                    }
                }
                const std::size_t least =
                    std::ranges::min_element(rooms, {}, [](const auto& room) { return room.size(); })->size();
                std::vector<Point> used;
                for (std::size_t town = 0; town < towns; ++town) {
                    std::ranges::sort(rooms[town]);
                    rooms[town].resize(std::min(rooms[town].size(), least * 12 / 10));
                    for (const auto& [away, node] : rooms[town]) {
                        used.push_back(m_grid.point(node));
                    }
                    for (std::size_t other = 0; other < town; ++other) {
                        for (const std::int32_t node :
                             m_grid.trace(walks[town], m_grid.nodeAt(m_layout.homes[other]))) {
                            used.push_back(m_grid.point(node));
                        }
                    }
                }
                for (const MineFoot& foot : m_layout.feet) {
                    used.push_back({foot.centre.x, foot.centre.y + 6 * kSub});
                }
                return used;
            }

            // The point `along` the map's edge from its north west corner, clockwise.
            [[nodiscard]] Point rim(std::int32_t along) const {
                const std::int32_t x = m_settings.width * kSub;
                const std::int32_t y = m_settings.height * kSub;
                const std::int32_t way = (along + 2 * (x + y)) % (2 * (x + y));
                return way < x           ? Point{way, 0}
                       : way < x + y     ? Point{x, way - x}
                       : way < 2 * x + y ? Point{2 * x + y - way, y}
                                         : Point{0, 2 * (x + y) - way};
            }

            // Gives land that serves nobody to seas and massifs that come in from the map's edge, and what
            // is left of it to woods.
            void closeDeadGround() {
                core::RandomStream stream = draws(Draw::Areas);
                const std::vector<Point> used = usedGround();
                const auto depth = [&](Point p) {
                    std::int64_t nearest = std::numeric_limits<std::int64_t>::max();
                    for (const Point& other : used) {
                        nearest = std::min(nearest, squared(p, other));
                    }
                    return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(nearest))) -
                           kUsedClear;
                };
                const std::int32_t around = 2 * (m_settings.width + m_settings.height) * kSub;
                std::vector<std::int32_t> rims;
                for (std::int32_t along = 0; along < around; along += kCellTiles * kSub) {
                    rims.push_back(depth(rim(along)));
                }
                bool sea = false;
                for (std::int32_t body = 0; body < 8; ++body) {
                    std::int32_t closed = 0;
                    for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                        closed += clearance(m_layout.masses, m_grid.point(node)) < 0 ? 1 : 0;
                    }
                    if (closed * 1000 > kMostClosed * m_grid.nodes()) {
                        break;
                    }
                    std::int32_t root = 0;
                    std::int32_t widest = 0;
                    for (std::size_t i = 0; i < rims.size(); ++i) {
                        const std::int32_t along = static_cast<std::int32_t>(i) * kCellTiles * kSub;
                        const std::int32_t wide = std::min(rims[i], kBroadest) + stream.below(3 * kSub);
                        if (wide > widest && clearance(m_layout.masses, rim(along)) > 4 * kSub) {
                            widest = wide;
                            root = along;
                        }
                    }
                    if (widest < 8 * kSub) {
                        break;
                    }
                    const bool water = clearance(m_layout.masses, rim(root)) > kApart + 10 * kSub &&
                                       stream.below(100) < (sea ? 20 : 75);
                    sea = sea || water;
                    const auto most = [&](Point p) {
                        const std::int32_t other =
                            water ? clearance(m_layout.masses, p) : clear(p, Material::Water);
                        return std::min(depth(p), other - kApart);
                    };
                    const std::int32_t size = std::min(most(rim(root)), kBroadest);
                    if (size < 5 * kSub) {
                        continue;
                    }
                    add(shored(
                        {.role = Role::Area, .material = water ? Material::Water : Material::Rock}, size,
                        [&](std::int32_t step) { return rim(root + step * size * 9 / 10); }, most, stream));
                }
                std::vector<std::int32_t> spare;
                for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                    const Point p = m_grid.point(node);
                    spare.push_back(std::min(depth(p), clearance(m_layout.masses, p)));
                }
                for (auto deepest = std::ranges::max_element(spare); *deepest >= 3 * kSub;
                     deepest = std::ranges::max_element(spare)) {
                    const Wood wood{.centre =
                                        m_grid.point(static_cast<std::int32_t>(deepest - spare.begin())),
                                    .radius = std::min(*deepest + 2 * kSub, 16 * kSub)};
                    m_layout.woods.push_back(wood);
                    for (std::int32_t node = 0; node < m_grid.nodes(); ++node) {
                        spare[at(node)] = std::min(spare[at(node)], apart(m_grid.point(node), wood.centre) -
                                                                        wood.radius * 2 / 3);
                    }
                }
                closeGrid();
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

        Intent drawIntent(const Settings& settings) {
            core::RandomStream stream = random(settings.seed, Draw::Intent);
            const std::int32_t roll = stream.below(100);
            Intent intent;
            intent.task = roll < 45   ? Task::Part
                          : roll < 68 ? Task::Flanks
                          : roll < 86 ? Task::Lead
                                      : Task::None;
            intent.material = stream.below(2) == 0 ? Material::Water : Material::Rock;

            // Long mountains are thick, short ones slight.
            const std::int32_t grandeur = stream.below(1001);
            intent.rangeLength = 36 + grandeur * 34 / 1000;
            intent.rangeHalf = 8 + grandeur * 4 / 1000 + stream.below(2);
            // Mines lie on southern slopes, which a mountain that runs north hardly has.
            intent.rangeHeading = (32 + stream.signedRange(10)) % 32;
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
            Layout layout{.settings = settings, .intent = drawIntent(settings)};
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
