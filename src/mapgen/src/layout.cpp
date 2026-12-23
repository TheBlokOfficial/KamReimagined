#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        // A point on the square outline `inset` tiles inside the map, `along` tiles from its top left corner.
        Point onOutline(std::int32_t size, std::int32_t inset, std::int32_t along) {
            const std::int32_t edge = size - 2 * inset;
            const std::int32_t t = along % edge;
            switch ((along / edge) % 4) {
            case 0:
                return {inset + t, inset};
            case 1:
                return {size - inset, inset + t};
            case 2:
                return {size - inset - t, size - inset};
            default:
                return {inset, size - inset - t};
            }
        }

        std::int32_t distance(Point a, Point b) {
            const std::int64_t dx = a.x - b.x;
            const std::int64_t dy = a.y - b.y;
            return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy)));
        }

    }

    bool layoutHomes(const Context& context, Plan& plan, std::int32_t& spacing) {
        const std::int32_t size = context.size;
        const std::int32_t players = context.players;
        core::RandomStream random = context.random(Pass::Layout, 0);
        // Many homes need a longer outline to stand on, so it moves out towards the edge and they stray
        // less from it.
        const std::int32_t crowd = std::max(players - 6, 0);
        const std::int32_t inset =
            random.between(size * (14 - crowd / 2) / 100, size * (22 - crowd) / 100) + 6;
        const std::int32_t perimeter = 4 * (size - 2 * inset);

        // The gaps along the outline between consecutive players; sides stand a little farther apart.
        std::vector<std::int32_t> gaps;
        std::int32_t total = 0;
        const bool grouped = context.teams < players;
        for (std::int32_t p = 0; p < players; ++p) {
            // A crowded outline has no room for one home to stand much closer than the rest.
            std::int32_t gap =
                100 + random.signedRange(plan.character.unevenness * 45 / 1000 * 6 / (6 + crowd));
            if (grouped && context.teamOf(p) != context.teamOf((p + 1) % players)) {
                gap += (30 + random.below(40)) * 6 / (6 + crowd);
            }
            gaps.push_back(gap);
            total += gap;
        }
        const std::int32_t offset = random.below(perimeter);
        const std::int32_t jitter = size / (14 + 2 * crowd);
        const std::int32_t low = std::max(size / 9, 18);
        std::int32_t passed = 0;
        plan.homes.clear();
        for (std::int32_t p = 0; p < players; ++p) {
            const auto along = static_cast<std::int32_t>(std::int64_t{perimeter} * passed / total);
            Point home = onOutline(size, inset, (offset + along) % perimeter);
            home.x = std::clamp(home.x + random.signedRange(jitter), low, size - low);
            home.y = std::clamp(home.y + random.signedRange(jitter), low, size - low);
            plan.homes.push_back({home.x * kSub, home.y * kSub});
            passed += gaps[at(p)];
        }

        spacing = size * 2;
        for (std::size_t i = 0; i < plan.homes.size(); ++i) {
            for (std::size_t j = i + 1; j < plan.homes.size(); ++j) {
                spacing = std::min(spacing, distance(plan.homes[i], plan.homes[j]) / kSub);
            }
        }
        return spacing >= context.numbers.minHomeSpacing;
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
            Tracer(const Context& context, Plan& plan)
                : m_plan(plan), m_n(context.side()), m_points(context.side() + 1),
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
                if (a == b) {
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
            plan.regions[at(region)].seeds.push_back(vertex);
            sources.push_back({vertex, region, cost});
        };
        for (std::int32_t p = 0; p < players; ++p) {
            plan.regions.push_back({.kind = RegionKind::Home, .player = p, .team = context.teamOf(p)});
            addSource(p, plan.homes[at(p)].x / kSub, plan.homes[at(p)].y / kSub, 0);
        }
        // Each side's field grows from a seed between each of its homes and the middle of the map, some of
        // them from a second one aside, which gives lobes and side valleys.
        const std::int32_t lateSides = context.teams;
        for (std::int32_t team = 0; team < lateSides; ++team) {
            plan.regions.push_back({.kind = RegionKind::Field, .team = team});
        }
        for (std::int32_t p = 0; p < players; ++p) {
            const std::int32_t region = players + context.teamOf(p);
            const std::int32_t hx = plan.homes[at(p)].x / kSub;
            const std::int32_t hy = plan.homes[at(p)].y / kSub;
            const std::int32_t inward = random.between(45, 75);
            const std::int32_t x = hx + (size / 2 - hx) * inward / 100 + random.signedRange(size / 10);
            const std::int32_t y = hy + (size / 2 - hy) * inward / 100 + random.signedRange(size / 10);
            // The head start keeps a field off the ground a town needs, however close its seed falls.
            addSource(region, x, y, budget * 4 / 5 + random.below(budget / 3));
            if (random.chance(1, 2)) {
                const std::int32_t swing = random.chance(1, 2) ? 1 : -1;
                addSource(region, hx - swing * (size / 2 - hy) / 2 + random.signedRange(size / 12),
                          hy + swing * (size / 2 - hx) / 2 + random.signedRange(size / 12),
                          budget * 3 / 4 + random.below(budget / 3));
            }
        }
        if (plan.character.middle >= 400) {
            plan.regions.push_back({.kind = RegionKind::Middle});
            addSource(static_cast<std::int32_t>(plan.regions.size()) - 1,
                      size / 2 + random.signedRange(size / 10), size / 2 + random.signedRange(size / 10),
                      std::max(budget - budget * plan.character.middle / 1000, budget / 2));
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
                const std::int32_t region = plan.regionOf[at(from)];
                // Ground runs along the NW-SE diagonal of the tiles, so regions stretch that way.
                const std::int32_t length = dx == 0 || dy == 0 ? 100 : (dx == dy ? 122 : 150);
                const std::int32_t step = length * grain[at(to)] / 1000 * pace[at(region)] / 100;
                const bool capped = plan.regions[at(region)].kind == RegionKind::Home;
                return capped && cost[at(from)] + step > budget ? -1 : step;
            },
            [&](std::int32_t from, std::int32_t to) { plan.regionOf[at(to)] = plan.regionOf[at(from)]; });
        for (const std::uint8_t region : plan.regionOf) {
            ++plan.regions[region].vertices;
        }
        plan.borders.clear();
        Tracer(context, plan).run();
    }

}
