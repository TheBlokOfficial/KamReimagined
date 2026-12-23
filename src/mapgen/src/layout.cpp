#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kSearchStep = 4; // tiles between the spots a home is sought at
        // Tiles a town keeps from the main feature, past its core: its deposits need the ground.
        constexpr std::int32_t kElementRoom = 12;

        std::int32_t distance(Point a, Point b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy)));
        }

        // Whether the sketch's main feature covers the vertex at tile (x, y).
        bool inElement(const Sketch& sketch, std::int32_t x, std::int32_t y) {
            return !sketch.element.area.empty() && x >= 0 && y >= 0 && x <= sketch.width &&
                   y <= sketch.height && sketch.element.area[cell(sketch.width + 1, x, y)] != 0;
        }

        bool nearElement(const Sketch& sketch, Point tile, std::int32_t reach) {
            for (std::int32_t dy = -reach; dy <= reach; dy += 3) {
                for (std::int32_t dx = -reach; dx <= reach; dx += 3) {
                    if (dx * dx + dy * dy <= reach * reach && inElement(sketch, tile.x + dx, tile.y + dy)) {
                        return true;
                    }
                }
            }
            return false;
        }

        // Picks the homes, in tiles, one by one, each drawn among the spots nearly as far from those
        // picked as any spot is.
        std::vector<Point> seekHomes(const Context& context, const Plan& plan, core::RandomStream& random) {
            const std::int32_t size = context.size;
            // A margin of its own for each search, or the homes beside the edges would lie on the same rows
            // of every map. Many towns need the ground beside the edges too.
            const std::int32_t crowd = std::max(context.players - 6, 0);
            const std::int32_t low = std::max(size * (random.between(13, 21) - crowd) / 100, 18);
            // Spots on a bare lattice would line the towns up.
            const std::int32_t offsetX = random.below(kSearchStep);
            const std::int32_t offsetY = random.below(kSearchStep);
            std::vector<Point> spots;
            std::vector<Point> crowded; // beside the main feature, for a map without other room
            for (std::int32_t y = low + offsetY; y <= size - low; y += kSearchStep) {
                for (std::int32_t x = low + offsetX; x <= size - low; x += kSearchStep) {
                    const Point spot{std::min(x + random.below(3), size - low),
                                     std::min(y + random.below(3), size - low)};
                    const std::int32_t room = context.numbers.coreRadius + kElementRoom;
                    (nearElement(plan.sketch, spot, room) ? crowded : spots).push_back(spot);
                }
            }
            if (static_cast<std::int32_t>(spots.size()) < context.players) {
                spots.insert(spots.end(), crowded.begin(), crowded.end());
            }
            // Per mille of the largest distance at which a spot may still be drawn: the more uneven the
            // character, the less often two towns face each other from corner to corner.
            const std::int32_t enough = 950 - plan.character.unevenness * 3 / 10;
            std::vector<std::int32_t> nearest(spots.size(), size * 2);
            std::vector<Point> homes{spots[at(random.below(static_cast<std::int32_t>(spots.size())))]};
            std::vector<std::size_t> far;
            while (static_cast<std::int32_t>(homes.size()) < context.players) {
                std::int32_t best = 0;
                for (std::size_t s = 0; s < spots.size(); ++s) {
                    nearest[s] = std::min(nearest[s], distance(spots[s], homes.back()));
                    best = std::max(best, nearest[s]);
                }
                far.clear();
                for (std::size_t s = 0; s < spots.size(); ++s) {
                    if (nearest[s] * 1000 >= best * enough) {
                        far.push_back(s);
                    }
                }
                homes.push_back(spots[far[at(random.below(static_cast<std::int32_t>(far.size())))]]);
            }
            return homes;
        }

        // Orders the homes by player so that teammates, who are consecutive, stand together: each team
        // grows from the outermost home still free by the free homes nearest to it.
        void groupTeams(const Context& context, std::vector<Point>& homes) {
            if (context.teams >= context.players) {
                return;
            }
            Point middle{};
            for (const Point& home : homes) {
                middle.x += home.x;
                middle.y += home.y;
            }
            middle = {middle.x / context.players, middle.y / context.players};
            std::vector<Point> free = homes;
            homes.clear();
            for (std::int32_t p = 0; p < context.players; ++p) {
                const bool first = p == 0 || context.teamOf(p) != context.teamOf(p - 1);
                auto next = free.begin();
                if (first) {
                    next = std::ranges::max_element(
                        free, {}, [&](const Point& home) { return distance(home, middle); });
                } else {
                    // Nearest to the team as a whole, so that it does not trail off in a line.
                    const auto away = [&](const Point& home) {
                        std::int32_t sum = 0;
                        for (std::int32_t mate = p - 1;
                             mate >= 0 && context.teamOf(mate) == context.teamOf(p); --mate) {
                            sum += distance(home, homes[at(mate)]);
                        }
                        return sum;
                    };
                    next = std::ranges::min_element(free, {}, away);
                }
                homes.push_back(*next);
                free.erase(next);
            }
        }

        // Whether the straight line between two tiles runs over the main feature.
        bool parted(const Sketch& sketch, Point a, Point b) {
            const std::int32_t steps = distance(a, b) / 4;
            for (std::int32_t s = 1; s < steps; ++s) {
                if (inElement(sketch, a.x + (b.x - a.x) * s / steps, a.y + (b.y - a.y) * s / steps)) {
                    return true;
                }
            }
            return false;
        }

        // A home needs a back: some quarter or so of its horizon from which no enemy near it comes. The
        // main feature shelters from those beyond it.
        bool exposed(const Context& context, const Sketch& sketch, const std::vector<Point>& homes,
                     std::int32_t player) {
            // Sixteen directions round the horizon, in thousandths.
            constexpr std::array<std::array<std::int32_t, 2>, 16> kTurn{{{1000, 0},
                                                                         {924, 383},
                                                                         {707, 707},
                                                                         {383, 924},
                                                                         {0, 1000},
                                                                         {-383, 924},
                                                                         {-707, 707},
                                                                         {-924, 383},
                                                                         {-1000, 0},
                                                                         {-924, -383},
                                                                         {-707, -707},
                                                                         {-383, -924},
                                                                         {0, -1000},
                                                                         {383, -924},
                                                                         {707, -707},
                                                                         {924, -383}}};
            constexpr std::int32_t kBack = 3; // directions in a row
            const Point home = homes[at(player)];
            std::int32_t closest = context.size * 2;
            for (std::int32_t p = 0; p < context.players; ++p) {
                if (context.teamOf(p) != context.teamOf(player)) {
                    closest = std::min(closest, distance(home, homes[at(p)]));
                }
            }
            std::array<bool, 16> threatened{};
            for (std::int32_t p = 0; p < context.players; ++p) {
                const Point enemy = homes[at(p)];
                // One twice as far as the nearest stands behind others.
                if (context.teamOf(p) == context.teamOf(player) || distance(home, enemy) > 2 * closest ||
                    parted(sketch, home, enemy)) {
                    continue;
                }
                std::size_t towards = 0;
                std::int32_t best = 0;
                for (std::size_t d = 0; d < kTurn.size(); ++d) {
                    const std::int32_t along =
                        kTurn[d][0] * (enemy.x - home.x) + kTurn[d][1] * (enemy.y - home.y);
                    if (d == 0 || along > best) {
                        best = along;
                        towards = d;
                    }
                }
                for (const std::size_t beside : {towards + 15, towards, towards + 1}) {
                    threatened[beside % 16] = true;
                }
            }
            std::int32_t run = 0;
            for (std::size_t d = 0; d < 16 + kBack; ++d) {
                run = threatened[d % 16] ? 0 : run + 1;
                if (run == kBack) {
                    return false;
                }
            }
            return true;
        }

        // A player with allies stands alone when the nearest of them is much farther than the nearest
        // enemy, or when the way to them leads past an enemy's door.
        bool alone(const Context& context, const std::vector<Point>& homes, std::int32_t player) {
            const Point home = homes[at(player)];
            std::int32_t ally = -1;
            std::int32_t enemy = context.size * 2;
            for (std::int32_t p = 0; p < context.players; ++p) {
                const std::int32_t away = distance(home, homes[at(p)]);
                if (context.teamOf(p) != context.teamOf(player)) {
                    enemy = std::min(enemy, away);
                } else if (p != player && (ally < 0 || away < distance(home, homes[at(ally)]))) {
                    ally = p;
                }
            }
            if (ally < 0) {
                return false;
            }
            const Point mate = homes[at(ally)];
            if (distance(home, mate) * 100 > enemy * 125) {
                return true;
            }
            for (std::int32_t quarter = 1; quarter < 4; ++quarter) {
                const Point on{home.x + (mate.x - home.x) * quarter / 4,
                               home.y + (mate.y - home.y) * quarter / 4};
                const std::int32_t own = std::min(distance(on, home), distance(on, mate));
                for (std::int32_t p = 0; p < context.players; ++p) {
                    if (context.teamOf(p) != context.teamOf(player) && distance(on, homes[at(p)]) < own) {
                        return true;
                    }
                }
            }
            return false;
        }

    }

    bool layoutHomes(const Context& context, Plan& plan, std::int32_t& spacing) {
        core::RandomStream random = context.random(Pass::Layout, 0);
        std::vector<Point> homes = seekHomes(context, plan, random);
        groupTeams(context, homes);

        spacing = context.size * 2;
        for (std::size_t i = 0; i < homes.size(); ++i) {
            for (std::size_t j = i + 1; j < homes.size(); ++j) {
                spacing = std::min(spacing, distance(homes[i], homes[j]));
            }
        }
        bool fits = spacing >= context.numbers.minHomeSpacing;
        for (std::int32_t p = 0; p < context.players && fits; ++p) {
            if (exposed(context, plan.sketch, homes, p) || alone(context, homes, p)) {
                fits = false;
                spacing = context.numbers.minHomeSpacing - 1;
            }
        }
        plan.homes.clear();
        for (const Point& home : homes) {
            plan.homes.push_back({home.x * kSub, home.y * kSub});
        }
        return fits;
    }
    namespace {

        struct Source {
            Point vertex;
            std::int32_t region = 0;
            std::int32_t cost = 0;
        };

        // Borders are traced on the lattice between the vertices: the lattice point (i, j) is the corner
        // shared by vertices i-1..i, j-1..j, and a lattice edge separates two vertices.
        class Tracer {
        public:
            // No border is traced against region `outside`; -1 when every region has borders.
            Tracer(const Context& context, Plan& plan, std::int32_t outside)
                : m_plan(plan), m_n(context.side()), m_points(context.side() + 1), m_outside(outside),
                  m_used(at(m_points) * at(m_points) * 2, false) {}

            void run() {
                for (std::int32_t j = 0; j < m_points; ++j) {
                    for (std::int32_t i = 0; i < m_points; ++i) {
                        if (isNode(i, j)) {
                            for (std::int32_t direction = 0; direction < 4; ++direction) {
                                trace(i, j, direction);
                            }
                        }
                    }
                }
                // What is left are closed loops round a region that touches one neighbour only.
                for (std::int32_t j = 0; j < m_points; ++j) {
                    for (std::int32_t i = 0; i < m_points; ++i) {
                        for (std::int32_t direction = 0; direction < 4; ++direction) {
                            trace(i, j, direction);
                        }
                    }
                }
            }

        private:
            static constexpr std::array<std::int32_t, 4> kDx{1, 0, -1, 0};
            static constexpr std::array<std::int32_t, 4> kDy{0, 1, 0, -1};

            [[nodiscard]] std::int32_t region(std::int32_t x, std::int32_t y) const {
                return m_plan.regionOf[cell(m_n, x, y)];
            }

            // The two regions the lattice edge from (i, j) in `direction` separates, lower first; {-1, -1}
            // when there is no such edge or it separates nothing.
            [[nodiscard]] std::pair<std::int32_t, std::int32_t> edge(std::int32_t i, std::int32_t j,
                                                                     std::int32_t direction) const {
                if (direction == 2) {
                    --i;
                } else if (direction == 3) {
                    --j;
                }
                const bool horizontal = direction % 2 == 0;
                std::int32_t a = -1;
                std::int32_t b = -1;
                if (horizontal && i >= 0 && i < m_n && j >= 1 && j < m_n) {
                    a = region(i, j - 1);
                    b = region(i, j);
                } else if (!horizontal && j >= 0 && j < m_n && i >= 1 && i < m_n) {
                    a = region(i - 1, j);
                    b = region(i, j);
                }
                if (a == b || a == m_outside || b == m_outside) {
                    return {-1, -1};
                }
                return {std::min(a, b), std::max(a, b)};
            }

            [[nodiscard]] bool isNode(std::int32_t i, std::int32_t j) const {
                std::int32_t degree = 0;
                std::pair<std::int32_t, std::int32_t> first{-1, -1};
                bool mixed = false;
                for (std::int32_t direction = 0; direction < 4; ++direction) {
                    const auto pair = edge(i, j, direction);
                    if (pair.first < 0) {
                        continue;
                    }
                    mixed = mixed || (degree > 0 && pair != first);
                    first = pair;
                    ++degree;
                }
                return degree > 0 && (degree != 2 || mixed);
            }

            [[nodiscard]] std::size_t slot(std::int32_t i, std::int32_t j, std::int32_t direction) const {
                if (direction == 2) {
                    --i;
                } else if (direction == 3) {
                    --j;
                }
                return cell(m_points, i, j) * 2 + at(direction % 2);
            }

            [[nodiscard]] Point point(std::int32_t i, std::int32_t j) const {
                const std::int32_t high = (m_n - 1) * kSub;
                return {std::clamp(i * kSub - kSub / 2, 0, high), std::clamp(j * kSub - kSub / 2, 0, high)};
            }

            void trace(std::int32_t i, std::int32_t j, std::int32_t direction) {
                const auto pair = edge(i, j, direction);
                if (pair.first < 0 || m_used[slot(i, j, direction)]) {
                    return;
                }
                Border border{.regionA = pair.first, .regionB = pair.second};
                border.path.push_back(point(i, j));
                while (true) {
                    m_used[slot(i, j, direction)] = true;
                    i += kDx[at(direction)];
                    j += kDy[at(direction)];
                    border.path.push_back(point(i, j));
                    if (isNode(i, j)) {
                        break;
                    }
                    std::int32_t next = -1;
                    for (std::int32_t turn = 0; turn < 4; ++turn) {
                        if (turn != (direction + 2) % 4 && edge(i, j, turn) == pair) {
                            next = turn;
                        }
                    }
                    if (next < 0 || m_used[slot(i, j, next)]) {
                        break;
                    }
                    direction = next;
                }
                m_plan.borders.push_back(std::move(border));
            }

            Plan& m_plan;
            std::int32_t m_n;
            std::int32_t m_points;
            std::int32_t m_outside;
            std::vector<bool> m_used;
        };

    }

    void partition(const Context& context, Plan& plan) {
        const std::int32_t side = context.side();
        const std::int32_t size = context.size;
        const std::int32_t players = context.players;
        core::RandomStream random = context.random(Pass::Layout, 1);
        const std::int32_t budget = context.numbers.homeRadius * 10;

        std::vector<Source> sources;
        plan.regions.clear();
        const auto addSource = [&](std::int32_t region, std::int32_t x, std::int32_t y, std::int32_t cost) {
            const Point vertex{std::clamp(x, 2, size - 2), std::clamp(y, 2, size - 2)};
            if (inElement(plan.sketch, vertex.x, vertex.y)) {
                return;
            }
            plan.regions[at(region)].seeds.push_back(vertex);
            sources.push_back({vertex, region, cost});
        };
        for (std::int32_t p = 0; p < players; ++p) {
            plan.regions.push_back({.kind = RegionKind::Home, .player = p, .team = context.teamOf(p)});
            addSource(p, plan.homes[at(p)].x / kSub, plan.homes[at(p)].y / kSub, 0);
        }
        // Each side's field grows from the free places nearer to its homes than to any enemy's.
        for (std::int32_t team = 0; team < context.teams; ++team) {
            plan.regions.push_back({.kind = RegionKind::Field, .team = team});
        }
        for (const Place& place : plan.sketch.places) {
            const Point tile{place.centre.x / kSub, place.centre.y / kSub};
            if (place.player >= 0 || tile.x < 0 || tile.y < 0 || tile.x > size || tile.y > size) {
                continue;
            }
            const auto owner = std::ranges::min_element(
                plan.homes, {}, [&](const Point& home) { return distance(home, place.centre); });
            const auto player = static_cast<std::int32_t>(owner - plan.homes.begin());
            // The head start keeps a field off the ground a town needs, however close its seed falls.
            addSource(players + context.teamOf(player), tile.x, tile.y,
                      budget * 4 / 5 + random.below(budget / 3));
        }
        const Point centre{size / 2 * kSub, size / 2 * kSub};
        const bool centreFree = std::ranges::all_of(plan.homes, [&](const Point& home) {
            return distance(home, centre) > context.numbers.homeRadius * kSub;
        });
        if (plan.character.middle >= 400 && centreFree) {
            plan.regions.push_back({.kind = RegionKind::Middle});
            addSource(static_cast<std::int32_t>(plan.regions.size()) - 1,
                      size / 2 + random.signedRange(size / 10), size / 2 + random.signedRange(size / 10),
                      std::max(budget - budget * plan.character.middle / 1000, budget / 2));
        }
        std::int32_t outside = -1;
        if (!plan.sketch.element.area.empty()) {
            outside = static_cast<std::int32_t>(plan.regions.size());
            plan.regions.push_back({.kind = RegionKind::Element});
        }
        std::vector<std::int32_t> cost(at(side) * at(side), kUnreached);
        plan.regionOf.assign(cost.size(), 0);
        for (const Source& source : sources) {
            const std::size_t i = cell(side, source.vertex.x, source.vertex.y);
            if (cost[i] == kUnreached || source.cost < cost[i]) {
                cost[i] = source.cost;
                plan.regionOf[i] = static_cast<std::uint8_t>(source.region);
            }
        }
        std::vector<std::int32_t> pace;
        for (std::size_t r = 0; r < plan.regions.size(); ++r) {
            pace.push_back(random.between(85, 120));
        }
        // Noise at about the size of a region keeps equal seeds from giving a mosaic of equal cells.
        const core::ValueNoise broad = context.noise(Pass::Layout, 0, std::max(size / 8, 20));
        const core::ValueNoise fine = context.noise(Pass::Layout, 1, 9);
        std::vector<std::int32_t> grain(cost.size());
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                grain[cell(side, x, y)] =
                    30 + broad.sample(x, y).toInt() * 100 / 255 + fine.sample(x, y).toInt() * 40 / 255;
            }
        }
        flood(
            side, cost,
            [&](std::int32_t from, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                if (outside >= 0 && plan.sketch.element.area[at(to)] != 0) {
                    return -1;
                }
                const std::int32_t region = plan.regionOf[at(from)];
                // Ground runs along the NW-SE diagonal of the tiles, so regions stretch that way.
                const std::int32_t length = dx == 0 || dy == 0 ? 100 : (dx == dy ? 122 : 150);
                const std::int32_t step = length * grain[at(to)] / 1000 * pace[at(region)] / 100;
                const bool capped = plan.regions[at(region)].kind == RegionKind::Home;
                return capped && cost[at(from)] + step > budget ? -1 : step;
            },
            [&](std::int32_t from, std::int32_t to) { plan.regionOf[at(to)] = plan.regionOf[at(from)]; });
        // Ground past every town's reach with no field beside it goes to whatever region is nearest, or
        // it would be a way between enemies with no border on it.
        const std::vector<std::int32_t> first = cost;
        flood(
            side, cost,
            [&](std::int32_t, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                if (first[at(to)] != kUnreached || (outside >= 0 && plan.sketch.element.area[at(to)] != 0)) {
                    return -1;
                }
                return dx == 0 || dy == 0 ? 10 : 14;
            },
            [&](std::int32_t from, std::int32_t to) { plan.regionOf[at(to)] = plan.regionOf[at(from)]; });
        // What is left is the main feature and whatever it shuts in.
        for (std::size_t i = 0; outside >= 0 && i < cost.size(); ++i) {
            if (cost[i] == kUnreached) {
                plan.regionOf[i] = static_cast<std::uint8_t>(outside);
            }
        }
        for (const std::uint8_t region : plan.regionOf) {
            ++plan.regions[region].vertices;
        }
        plan.borders.clear();
        Tracer(context, plan, outside).run();
    }

}
