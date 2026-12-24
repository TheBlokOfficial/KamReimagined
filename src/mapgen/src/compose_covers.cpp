#include "compose_work.hpp"

#include <cstdlib>

namespace kr::mapgen::compose {

    namespace {

        using namespace parts;

        constexpr std::int32_t kStrip = 6 * kSub;    // of land between rock and water
        constexpr std::int32_t kCoalPatch = 185;     // vertices before each foot
        constexpr std::int32_t kStonePatch = 108;    // vertices per player
        constexpr std::int32_t kTownRadius = 11;     // vertices round a start without deposits
        constexpr std::int32_t kTownReach = 40;      // vertices from a start to its deposits, at most
        constexpr std::int32_t kSmallestGround = 70; // vertices; a smaller patch of wood or earth is a speck

        class Painter {
        public:
            explicit Painter(const Layout& layout)
                : m_layout(layout), m_side(std::max(layout.settings.width, layout.settings.height) + 1),
                  m_width(layout.settings.width), m_height(layout.settings.height), m_bays(noise(2, 12)),
                  m_ragged(noise(3, 5)), m_woods(noise(4, 21)) {
                m_covers.side = m_side;
                m_covers.values.assign(at(m_side) * at(m_side), Cover::Meadow);
            }

            Covers run() {
                paintMasses();
                clearTowns();
                for (const Cut& cut : m_layout.cuts) {
                    paintCut(cut);
                }
                for (const MineFoot& foot : m_layout.feet) {
                    paintFoot(foot);
                }
                joinTowns();
                for (const MineFoot& foot : m_layout.feet) {
                    const std::int32_t x = foot.centre.x / kSub;
                    const std::int32_t y = foot.centre.y / kSub;
                    patch(Cover::Coal, kCoalPatch, {x + m_bays.sample(x, y).toInt() % 13 - 6, y + 11}, 6,
                          tileOf(m_layout.homes[at(foot.player)]));
                }
                for (const Point& home : m_layout.homes) {
                    paintStone(tileOf(home));
                }
                paintGround();
                dropSpecks();
                return std::move(m_covers);
            }

        private:
            [[nodiscard]] core::ValueNoise noise(std::int32_t channel, std::int32_t cell) const {
                return mapgen::detail::fieldNoise(m_layout.settings.seed, 0, mapgen::detail::Pass::Compose,
                                                  channel, cell, m_side, m_side);
            }
            [[nodiscard]] std::size_t index(std::int32_t x, std::int32_t y) const {
                return at(y * m_side + x);
            }
            [[nodiscard]] Cover& cover(std::int32_t x, std::int32_t y) {
                return m_covers.values[index(x, y)];
            }
            [[nodiscard]] bool inMap(std::int32_t x, std::int32_t y, std::int32_t inset = 0) const {
                return x >= inset && y >= inset && x <= m_width - inset && y <= m_height - inset;
            }
            template <typename Visit> void forMap(const Visit& visit) {
                for (std::int32_t y = 0; y <= m_height; ++y) {
                    for (std::int32_t x = 0; x <= m_width; ++x) {
                        visit(x, y);
                    }
                }
            }
            // -100..100 at the vertex.
            [[nodiscard]] static std::int32_t swing(const core::ValueNoise& noise, std::int32_t x,
                                                    std::int32_t y) {
                return (noise.sample(x, y).toInt() - 128) * 100 / 128;
            }

            // Noise only roughens the last few tiles of an edge; the shape of a body is its stroke's. Below
            // 0 is inside. Where the edges bring rock and water together, rock gives way to a strip of land.
            void paintMasses() {
                std::array<std::vector<std::int32_t>, 2> field; // water, rock
                field.fill(std::vector<std::int32_t>(m_covers.values.size(), kFar));
                for (const Mass& mass : m_layout.masses) {
                    std::vector<std::int32_t>& own = field[mass.material == Material::Water ? 0 : 1];
                    for (std::size_t i = 0; i + 1 < mass.spine.size(); ++i) {
                        paintSegment(own, mass.spine[i], mass.spine[i + 1], mass.radius[i],
                                     mass.radius[i + 1]);
                    }
                }
                forMap([&](std::int32_t x, std::int32_t y) {
                    if (field[0][index(x, y)] < 0) {
                        cover(x, y) = Cover::Water;
                    } else if (field[1][index(x, y)] < 0 && field[0][index(x, y)] >= kStrip) {
                        cover(x, y) = rockAt(x, y);
                    }
                });
            }

            // The rock of the metal mined nearest, along a border that wanders.
            [[nodiscard]] Cover rockAt(std::int32_t x, std::int32_t y) const {
                const Point p{x * kSub + swing(m_bays, x, y), y * kSub + swing(m_woods, x, y)};
                const auto foot = std::ranges::min_element(
                    m_layout.feet, {}, [&](const MineFoot& other) { return squared(p, other.centre); });
                return foot == m_layout.feet.end() || foot->metal == Metal::Iron ? Cover::IronRock
                                                                                 : Cover::GoldRock;
            }
            void paintSegment(std::vector<std::int32_t>& field, Point a, Point b, std::int32_t ra,
                              std::int32_t rb) {
                const std::int32_t reach = std::max(ra, rb) * 3 / 2 + kStrip + 2 * kSub;
                const std::int64_t dx = b.x - a.x;
                const std::int64_t dy = b.y - a.y;
                const std::int64_t whole = std::max<std::int64_t>(dx * dx + dy * dy, 1);
                for (std::int32_t y = std::max((std::min(a.y, b.y) - reach) / kSub, 0);
                     y <= std::min((std::max(a.y, b.y) + reach) / kSub, m_height); ++y) {
                    for (std::int32_t x = std::max((std::min(a.x, b.x) - reach) / kSub, 0);
                         x <= std::min((std::max(a.x, b.x) + reach) / kSub, m_width); ++x) {
                        const Point p{x * kSub, y * kSub};
                        const std::int64_t along =
                            std::clamp<std::int64_t>((p.x - a.x) * dx + (p.y - a.y) * dy, 0, whole);
                        const auto radius = static_cast<std::int32_t>(ra + (rb - ra) * along / whole);
                        const auto away = static_cast<std::int32_t>(
                            core::isqrt(static_cast<std::uint64_t>(squaredToSegment(p, a, b))));
                        const std::int32_t edge = radius +
                                                  std::min(radius / 3, 52) * swing(m_bays, x, y) / 100 +
                                                  std::min(radius / 6, 20) * swing(m_ragged, x, y) / 100;
                        field[index(x, y)] = std::min(field[index(x, y)], away - edge);
                    }
                }
            }

            void clearTowns() {
                forMap([&](std::int32_t x, std::int32_t y) {
                    for (const Point& home : m_layout.homes) {
                        if (length(x - home.x / kSub, y - home.y / kSub) <
                            14 + swing(m_ragged, x, y) * 2 / 100) {
                            cover(x, y) = Cover::Meadow;
                        }
                    }
                });
            }

            void paintCut(const Cut& cut) {
                const Point a{cut.centre.x - cut.aside.x, cut.centre.y - cut.aside.y};
                const Point b{cut.centre.x + cut.aside.x, cut.centre.y + cut.aside.y};
                forMap([&](std::int32_t x, std::int32_t y) {
                    const std::int32_t half = cut.width * kSub / 2 + swing(m_ragged, x, y) * kSub / 100;
                    Cover& here = cover(x, y);
                    if (isClosed(here) &&
                        squaredToSegment({x * kSub, y * kSub}, a, b) < std::int64_t{half} * half) {
                        here = here == Cover::Water ? Cover::Ford : Cover::Earth;
                    }
                });
            }

            // The row nearest to (x, y) in which the rock of its column ends towards the south; `y` when
            // there is none near.
            [[nodiscard]] std::int32_t footRow(std::int32_t x, std::int32_t y) const {
                for (std::int32_t off = 0; off <= 8; ++off) {
                    for (const std::int32_t row : {y + off, y - off}) {
                        if (inMap(x, row) && inMap(x, row + 1) && isRock(m_covers.at(x, row)) &&
                            !isRock(m_covers.at(x, row + 1))) {
                            return row;
                        }
                    }
                }
                return y;
            }

            // Lays the ore along the slope as it runs, in three stretches each straight for the length of a
            // mine, with rock round it and open ground before it.
            void paintFoot(const MineFoot& foot) {
                const bool iron = foot.metal == Metal::Iron;
                const std::int32_t stretch = iron ? 5 : 4; // vertices
                const std::int32_t cx = foot.centre.x / kSub;
                const std::int32_t middle = footRow(cx, foot.centre.y / kSub);
                const auto beside = [&](std::int32_t x) {
                    return std::clamp(footRow(x, middle), middle - 2, middle + 2);
                };
                const std::array<std::int32_t, 3> rows{beside(cx - stretch), middle, beside(cx + stretch)};
                for (std::int32_t k = -2; k < 3 * stretch + 2; ++k) {
                    const std::int32_t x = cx - stretch * 3 / 2 + k;
                    const std::int32_t row = rows[at(std::clamp(k / stretch, 0, 2))];
                    const bool shoulder = k < 0 || k >= 3 * stretch;
                    // One uneven top for the whole zone, so that only its foot is stepped.
                    const std::int32_t end = std::min(k, 3 * stretch - 1 - k);
                    const std::int32_t top = middle - 10 + std::max(2 - end, 0) +
                                             swing(m_bays, x, middle) / 25 + swing(m_ragged, x, middle) / 25;
                    for (std::int32_t y = std::min(top, row) - 3; y <= row + 5; ++y) {
                        if (!inMap(x, y)) {
                            continue;
                        }
                        Cover& here = cover(x, y);
                        if (y > row) {
                            here = isRock(here) ? Cover::Meadow : here;
                        } else if (!shoulder && y >= top) {
                            here = iron ? Cover::IronOre : Cover::GoldOre;
                        } else if (!isRock(here) && here != Cover::Water) {
                            here = iron ? Cover::IronRock : Cover::GoldRock;
                        }
                    }
                }
            }
            // Opens a way between towns wherever the ragged edges have closed one the layout left open.
            void joinTowns() {
                std::vector<std::int32_t> cost(m_covers.values.size(), mapgen::detail::kUnreached);
                std::vector<std::int32_t> parent(cost.size(), -1);
                const auto vertex = [&](Point p) { return p.y / kSub * m_side + p.x / kSub; };
                cost[at(vertex(m_layout.homes.front()))] = 0;
                mapgen::detail::flood(
                    m_side, cost,
                    [&](std::int32_t, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                        const Cover there = m_covers.values[at(to)];
                        if (!inMap(to % m_side, to / m_side, 2) || there == Cover::IronOre ||
                            there == Cover::GoldOre) {
                            return -1;
                        }
                        return (dx == 0 || dy == 0 ? 10 : 14) *
                               (!isClosed(there) ? 1 : (there == Cover::Water ? 150 : 40));
                    },
                    [&](std::int32_t from, std::int32_t to) { parent[at(to)] = from; });
                for (const Point& home : m_layout.homes) {
                    for (std::int32_t node = vertex(home); node >= 0; node = parent[at(node)]) {
                        if (!isClosed(m_covers.values[at(node)])) {
                            continue;
                        }
                        for (std::int32_t dy = -2; dy <= 2; ++dy) {
                            for (std::int32_t dx = -2; dx <= 2; ++dx) {
                                Cover& here = cover(node % m_side + dx, node / m_side + dy);
                                here = isClosed(here) ? Cover::Earth : here;
                            }
                        }
                    }
                }
            }

            [[nodiscard]] static Point tileOf(Point p) { return {p.x / kSub, p.y / kSub}; }

            // Steps to the nearest vertex `is` names; 1000 when there is none.
            template <typename Is> [[nodiscard]] std::vector<std::int32_t> stepsTo(const Is& is) const {
                std::vector<std::int32_t> steps(m_covers.values.size());
                for (std::size_t i = 0; i < steps.size(); ++i) {
                    steps[i] = is(m_covers.values[i]) ? 0 : mapgen::detail::kUnreached;
                }
                mapgen::detail::flood(
                    m_side, steps, [](std::int32_t, std::int32_t, std::int32_t, std::int32_t) { return 1; },
                    [](std::int32_t, std::int32_t) {});
                std::ranges::replace(steps, mapgen::detail::kUnreached, 1000);
                return steps;
            }

            // Measures the ground a deposit of the town at `home` may take: within its reach, `apart` steps
            // from rock and the other deposits, a strip from water, off the towns.
            void measureGround(std::int32_t apart, Point home) {
                m_free.assign(m_covers.values.size(), 0);
                const std::vector<std::int32_t> wet =
                    stepsTo([](Cover here) { return here == Cover::Water || here == Cover::Ford; });
                const std::vector<std::int32_t> body =
                    stepsTo([](Cover here) { return here >= Cover::IronRock; });
                forMap([&](std::int32_t x, std::int32_t y) {
                    const std::size_t i = index(x, y);
                    m_free[i] = inMap(x, y, 4) && length(x - home.x, y - home.y) <= kTownReach &&
                                wet[i] > 6 && body[i] > apart &&
                                std::ranges::all_of(m_layout.homes, [&](Point town) {
                                    return length(x - town.x / kSub, y - town.y / kSub) >= kTownRadius;
                                });
                });
            }

            // Grows `count` vertices of a deposit through free ground, `apart` steps from other bodies, from
            // the free vertex nearest to `seed`, uneven all round. The ground must be measured or `apart`
            // above 0.
            void patch(Cover kind, std::int32_t count, Point seed, std::int32_t apart, Point home) {
                if (apart > 0) {
                    measureGround(apart, home);
                }
                std::int32_t left = count;
                while (left > 0) {
                    std::int32_t root = -1;
                    std::int32_t nearest = kFar;
                    forMap([&](std::int32_t x, std::int32_t y) {
                        const std::int32_t away = length(x - seed.x, y - seed.y);
                        if (away < nearest && m_free[index(x, y)] != 0) {
                            nearest = away;
                            root = y * m_side + x;
                        }
                    });
                    if (root < 0) {
                        return;
                    }
                    const std::vector<std::int32_t> grown = growth(root, left);
                    // A pocket too small for a deposit worth the walk stays bare.
                    if (static_cast<std::int32_t>(grown.size()) * 2 < std::min(left, count / 2)) {
                        continue;
                    }
                    for (const std::int32_t node : grown) {
                        m_covers.values[at(node)] = kind;
                    }
                    left -= static_cast<std::int32_t>(grown.size());
                }
            }

            // Up to `count` free vertices joined to `root`, nearest first; they are free no longer.
            [[nodiscard]] std::vector<std::int32_t> growth(std::int32_t root, std::int32_t count) {
                using Entry = std::pair<std::int32_t, std::int32_t>;
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                const auto offer = [&](std::int32_t node) {
                    if (m_free[at(node)] == 0) {
                        return;
                    }
                    m_free[at(node)] = 0;
                    const std::int32_t x = node % m_side;
                    const std::int32_t y = node / m_side;
                    const std::int32_t away = length((x - root % m_side) * 10, (y - root / m_side) * 15);
                    open.emplace(
                        away * (140 + swing(m_ragged, x, y) * 28 / 100 + swing(m_bays, x, y) * 45 / 100),
                        node);
                };
                std::vector<std::int32_t> grown;
                offer(root);
                while (static_cast<std::int32_t>(grown.size()) < count && !open.empty()) {
                    const std::int32_t node = open.top().second;
                    open.pop();
                    grown.push_back(node);
                    for (const std::int32_t step : {1, -1, m_side, -m_side}) {
                        offer(node + step);
                    }
                }
                return grown;
            }

            // Stone breaks out below the slopes, as close to rock as leaves clear ground, about 19 tiles
            // from the town.
            void paintStone(Point home) {
                measureGround(6, home);
                const std::vector<std::int32_t> rock = stepsTo([](Cover here) { return isRock(here); });
                Point best = home;
                std::int32_t lowest = kFar;
                forMap([&](std::int32_t x, std::int32_t y) {
                    const std::int32_t away = length(x - home.x, y - home.y);
                    const std::int32_t value = std::abs(away - 21) * 4 +
                                               std::abs(rock[index(x, y)] - 13) * 2 +
                                               m_bays.sample(x, y).toInt() / 10;
                    if (away <= 34 && m_free[index(x, y)] != 0 && value < lowest) {
                        lowest = value;
                        best = {x, y};
                    }
                });
                patch(Cover::Stone, kStonePatch, best, 0, home);
            }

            // Earth lies under coal and along the roads, whose bands run on into each other; woods stand
            // where the layout wants them.
            void paintGround() {
                const std::vector<std::int32_t> coal =
                    stepsTo([](Cover here) { return here == Cover::Coal; });
                std::vector<std::uint8_t> road(m_covers.values.size(), 0);
                for (const std::vector<Point>& way : m_layout.roads) {
                    for (std::size_t i = 0; i + 1 < way.size(); ++i) {
                        const std::int32_t reach = 5;
                        for (std::int32_t y = std::max(std::min(way[i].y, way[i + 1].y) / kSub - reach, 0);
                             y <= std::min(std::max(way[i].y, way[i + 1].y) / kSub + reach, m_height); ++y) {
                            for (std::int32_t x =
                                     std::max(std::min(way[i].x, way[i + 1].x) / kSub - reach, 0);
                                 x <= std::min(std::max(way[i].x, way[i + 1].x) / kSub + reach, m_width);
                                 ++x) {
                                const std::int64_t half = 40 + swing(m_ragged, x, y) * 10 / 100;
                                const Point p{x * kSub + swing(m_bays, x, y) * 24 / 100,
                                              y * kSub + swing(m_woods, x, y) * 24 / 100};
                                if (squaredToSegment(p, way[i], way[i + 1]) < half * half) {
                                    road[index(x, y)] = 1;
                                }
                            }
                        }
                    }
                }
                forMap([&](std::int32_t x, std::int32_t y) {
                    Cover& here = cover(x, y);
                    if (here != Cover::Meadow && here != Cover::Earth) {
                        return;
                    }
                    const Point p{x * kSub, y * kSub};
                    bool wood = false;
                    for (const Wood& place : m_layout.woods) {
                        wood = wood || stretched({p.x - place.centre.x, p.y - place.centre.y}) <
                                           place.radius + swing(m_bays, x, y) * 56 / 100 +
                                               swing(m_ragged, x, y) * 20 / 100;
                    }
                    if (road[index(x, y)] != 0 || coal[index(x, y)] <= 3) {
                        here = Cover::Earth;
                    } else if (here == Cover::Meadow && wood &&
                               lieAt(m_layout.settings, m_layout.homes, p).near > 18 * kSub) {
                        here = Cover::Wood;
                    }
                });
            }

            // The length of `off` in a measure in which a wood reaches farther along the mountains than
            // across them.
            [[nodiscard]] std::int32_t stretched(Point off) const {
                const Point way = direction(m_layout.intent.rangeHeading * 256);
                const std::int32_t along = (off.x * way.x + off.y * way.y) / 1024;
                const std::int32_t across = (off.y * way.x - off.x * way.y) / 1024;
                return length(along * 7 / 10, across * 14 / 10 + along * along / (90 * kSub));
            }

            void dropSpecks() {
                std::vector<std::uint8_t> seen(m_covers.values.size(), 0);
                forMap([&](std::int32_t x, std::int32_t y) {
                    const Cover kind = cover(x, y);
                    if ((kind != Cover::Wood && kind != Cover::Earth) || seen[index(x, y)] != 0) {
                        return;
                    }
                    std::vector<std::size_t> ground{index(x, y)};
                    seen[index(x, y)] = 1;
                    for (std::size_t next = 0; next < ground.size(); ++next) {
                        for (const std::size_t other :
                             {ground[next] + 1, ground[next] - 1, ground[next] + at(m_side),
                              ground[next] - at(m_side)}) {
                            if (other < seen.size() && seen[other] == 0 && m_covers.values[other] == kind) {
                                seen[other] = 1;
                                ground.push_back(other);
                            }
                        }
                    }
                    if (static_cast<std::int32_t>(ground.size()) < kSmallestGround) {
                        for (const std::size_t i : ground) {
                            m_covers.values[i] = Cover::Meadow;
                        }
                    }
                });
            }

            const Layout& m_layout;
            std::int32_t m_side;
            std::int32_t m_width;
            std::int32_t m_height;
            core::ValueNoise m_bays;
            core::ValueNoise m_ragged;
            core::ValueNoise m_woods;
            std::vector<std::uint8_t> m_free; // per vertex, from measureGround()
            Covers m_covers;
        };

    }

    Covers paintCovers(const Layout& layout) {
        return layout.homes.empty() ? Covers{} : Painter(layout).run();
    }

}
