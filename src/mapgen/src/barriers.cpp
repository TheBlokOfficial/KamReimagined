#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>

namespace kr::mapgen {

    void stampSegment(VertexMask& mask, Point a, Point b, std::int32_t radius, std::uint8_t value) {
        const std::int64_t dx = b.x - a.x;
        const std::int64_t dy = b.y - a.y;
        const std::int64_t length2 = dx * dx + dy * dy;
        const std::int64_t radius2 = std::int64_t{radius} * radius;
        const std::int32_t x0 = std::max((std::min(a.x, b.x) - radius) / kSub, 0);
        const std::int32_t y0 = std::max((std::min(a.y, b.y) - radius) / kSub, 0);
        const std::int32_t x1 = std::min((std::max(a.x, b.x) + radius) / kSub + 1, mask.side - 1);
        const std::int32_t y1 = std::min((std::max(a.y, b.y) + radius) / kSub + 1, mask.side - 1);
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const std::int64_t px = std::int64_t{x} * kSub - a.x;
                const std::int64_t py = std::int64_t{y} * kSub - a.y;
                const std::int64_t along =
                    length2 == 0 ? 0 : std::clamp(px * dx + py * dy, std::int64_t{0}, length2);
                const std::int64_t ox = length2 == 0 ? px : px - dx * along / length2;
                const std::int64_t oy = length2 == 0 ? py : py - dy * along / length2;
                if (ox * ox + oy * oy <= radius2) {
                    mask.at(x, y) = value;
                }
            }
        }
    }

    void stampPath(VertexMask& mask, std::span<const Point> path, std::int32_t radius, std::uint8_t value) {
        if (path.size() == 1) {
            stampSegment(mask, path.front(), path.front(), radius, value);
        }
        for (std::size_t i = 1; i < path.size(); ++i) {
            stampSegment(mask, path[i - 1], path[i], radius, value);
        }
    }

}

namespace kr::mapgen::detail {

    namespace {

        std::int32_t length(std::int32_t dx, std::int32_t dy) {
            return static_cast<std::int32_t>(
                core::isqrt(static_cast<std::uint64_t>(std::int64_t{dx} * dx + std::int64_t{dy} * dy)));
        }

        // Distance along the path to each of its points, in sub-units.
        std::vector<std::int32_t> arcs(const std::vector<Point>& path) {
            std::vector<std::int32_t> result{0};
            for (std::size_t i = 1; i < path.size(); ++i) {
                result.push_back(result.back() +
                                 length(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y));
            }
            return result;
        }

        // The unit normal of the path at point `k`, scaled to `scale`.
        Point normal(const std::vector<Point>& path, std::size_t k, std::int32_t scale) {
            const Point& a = path[k >= 4 ? k - 4 : 0];
            const Point& b = path[std::min(k + 4, path.size() - 1)];
            const std::int32_t dx = b.x - a.x;
            const std::int32_t dy = b.y - a.y;
            const std::int32_t len = std::max(length(dx, dy), 1);
            return {static_cast<std::int32_t>(std::int64_t{-dy} * scale / len),
                    static_cast<std::int32_t>(std::int64_t{dx} * scale / len)};
        }

        // Turns the lattice staircase into a curve: smoothed, then pushed aside by low-frequency noise inside
        // a band, with both ends fixed so that borders still meet.
        void bend(const Context& context, std::vector<Point>& path, std::int32_t index,
                  std::int32_t ruggedness) {
            for (int pass = 0; pass < 3; ++pass) {
                const std::vector<Point> source = path;
                for (std::size_t k = 1; k + 1 < path.size(); ++k) {
                    const std::size_t reach = std::min({std::size_t{3}, k, path.size() - 1 - k});
                    std::int32_t x = 0;
                    std::int32_t y = 0;
                    for (std::size_t j = k - reach; j <= k + reach; ++j) {
                        x += source[j].x;
                        y += source[j].y;
                    }
                    const auto count = static_cast<std::int32_t>(2 * reach + 1);
                    path[k] = {x / count, y / count};
                }
            }
            const std::vector<Point> smooth = path;
            const std::vector<std::int32_t> arc = arcs(smooth);
            const std::int32_t total = arc.back();
            const std::int32_t amplitude = context.numbers.bend * kSub * (400 + ruggedness) / 1000;
            const core::ValueNoise noise(
                {.seed = context.seed,
                 .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                 .salt = static_cast<std::uint16_t>(static_cast<std::int32_t>(Pass::Barriers) << 8),
                 .nonce = context.nonce() + static_cast<std::uint32_t>(index) * 65536U},
                14, total / kSub + 1, 1);
            const std::int32_t high = context.size * kSub;
            for (std::size_t k = 1; k + 1 < path.size(); ++k) {
                const std::int32_t fade = std::min({arc[k], total - arc[k], 10 * kSub});
                const std::int32_t push =
                    (noise.sample(arc[k] / kSub, 0).toInt() - 128) * amplitude / 128 * fade / (10 * kSub);
                const Point aside = normal(smooth, k, push);
                path[k] = {std::clamp(smooth[k].x + aside.x, 0, high),
                           std::clamp(smooth[k].y + aside.y, 0, high)};
            }
        }

        bool onEdge(const Context& context, Point p) {
            const std::int32_t high = context.size * kSub;
            return p.x <= 0 || p.y <= 0 || p.x >= high || p.y >= high;
        }

        // Rivers run as chains of whole borders, from a map edge where there is one, across the grain of the
        // tiles where they can: a ridge there would be jagged. The rest stays rock.
        std::vector<Material> chooseMaterials(const Context& context, const Plan& plan) {
            std::vector<Material> materials(plan.borders.size(), Material::Rock);
            std::vector<std::int32_t> size(plan.borders.size(), 0);
            std::int64_t total = 0;
            for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                if (plan.borders[b].relation != Relation::Ally) {
                    size[b] = arcs(plan.borders[b].path).back() / kSub;
                    total += size[b];
                }
            }
            std::int64_t left = total * plan.character.wetness / 1000;
            core::RandomStream random = context.random(Pass::Barriers, 0);
            const auto usable = [&](std::size_t b) {
                return materials[b] == Material::Rock && size[b] >= 12;
            };
            while (left > 20) {
                std::int32_t best = -1;
                std::int32_t bestScore = 0;
                for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                    if (!usable(b)) {
                        continue;
                    }
                    const Point a = plan.borders[b].path.front();
                    const Point z = plan.borders[b].path.back();
                    std::int32_t score = 1 + random.below(1000);
                    score += onEdge(context, a) || onEdge(context, z) ? 1200 : 0;
                    score += std::int64_t{z.x - a.x} * (z.y - a.y) < 0 ? 600 : 0;
                    if (score > bestScore) {
                        best = static_cast<std::int32_t>(b);
                        bestScore = score;
                    }
                }
                if (best < 0) {
                    break;
                }
                materials[at(best)] = Material::Water;
                left -= size[at(best)];
                const Border& first = plan.borders[at(best)];
                Point end = onEdge(context, first.path.back()) ? first.path.front() : first.path.back();
                Point from = end == first.path.back() ? first.path.front() : first.path.back();
                // Downstream: on through the straightest border at each junction.
                while (left > 0 && !onEdge(context, end)) {
                    std::int32_t next = -1;
                    std::int64_t straightest = 0;
                    Point far{};
                    for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                        const std::vector<Point>& path = plan.borders[b].path;
                        if (!usable(b) || (path.front() != end && path.back() != end)) {
                            continue;
                        }
                        const Point other = path.front() == end ? path.back() : path.front();
                        const std::int32_t ax = end.x - from.x;
                        const std::int32_t ay = end.y - from.y;
                        const std::int32_t bx = other.x - end.x;
                        const std::int32_t by = other.y - end.y;
                        const std::int64_t cosine =
                            (std::int64_t{ax} * bx + std::int64_t{ay} * by) * 1000 /
                            std::max(std::int64_t{length(ax, ay)} * length(bx, by), std::int64_t{1});
                        if (next < 0 || cosine > straightest) {
                            next = static_cast<std::int32_t>(b);
                            straightest = cosine;
                            far = other;
                        }
                    }
                    if (next < 0) {
                        break;
                    }
                    materials[at(next)] = Material::Water;
                    left -= size[at(next)];
                    from = end;
                    end = far;
                }
            }
            return materials;
        }

        std::int32_t pointAt(const std::vector<std::int32_t>& arc, std::int32_t distance) {
            const auto found = std::lower_bound(arc.begin(), arc.end(), distance);
            return static_cast<std::int32_t>(
                std::min<std::ptrdiff_t>(found - arc.begin(), static_cast<std::ptrdiff_t>(arc.size()) - 1));
        }

        void cutBorder(const Context& context, const Plan& plan, Border& border, Material material,
                       std::int32_t radius, core::RandomStream& random) {
            const GeneratorNumbers& numbers = context.numbers;
            const std::vector<std::int32_t> arc = arcs(border.path);
            const std::int32_t total = arc.back();
            const std::size_t last = border.path.size() - 1;
            const std::int32_t openness = plan.character.openness;

            if (border.relation == Relation::Ally) {
                // Between friends at most a spur from one end, the rest open.
                if (total < 24 * kSub || !random.chance(1000 - openness, 1000)) {
                    return;
                }
                const std::int32_t reach = total * random.between(30, 60) / 100;
                const bool fromBack = onEdge(context, border.path.back());
                const auto cut = static_cast<std::size_t>(pointAt(arc, fromBack ? total - reach : reach));
                border.closed.push_back({fromBack ? cut : 0, fromBack ? last : cut, Material::Rock, radius});
                return;
            }

            const Range width = numbers.openingWidth;
            const std::int32_t widest = width.low + (width.high - width.low) * openness / 1000;
            const std::int32_t tiles = total / kSub;
            const std::int32_t margin = radius / kSub + widest / 2 + 4;
            const std::int32_t usable = tiles - 2 * margin;
            std::size_t first = 0;
            if (usable >= 0) {
                const std::int32_t spacing = 75 - openness * 45 / 1000;
                std::int32_t count = std::max(1, (tiles + spacing / 2) / spacing);
                count = std::min(count, usable / numbers.openingSpacing + 1);
                const std::int32_t stride = count > 1 ? usable / (count - 1) : 0;
                const std::int32_t play = count > 1 ? (stride - numbers.openingSpacing) / 2 : usable / 3;
                for (std::int32_t i = 0; i < count; ++i) {
                    const std::int32_t centre =
                        std::clamp((count > 1 ? margin + i * stride : margin + usable / 2) +
                                       random.signedRange(std::max(play, 0)),
                                   margin, margin + usable);
                    Opening opening;
                    opening.index = static_cast<std::size_t>(pointAt(arc, centre * kSub));
                    opening.centre = border.path[opening.index];
                    opening.width = random.between(width.low, widest);
                    // Water closes a tile more than its vertices and rock a tile less.
                    opening.gap = radius + (opening.width + (material == Material::Water ? 2 : 0)) * kSub / 2;
                    const auto before = static_cast<std::size_t>(pointAt(arc, centre * kSub - opening.gap));
                    const auto after = static_cast<std::size_t>(pointAt(arc, centre * kSub + opening.gap));
                    if (before > first) {
                        border.closed.push_back({first, before - 1, material, radius});
                    }
                    first = std::max(first, after);
                    border.openings.push_back(opening);
                }
            }
            if (first < last) {
                border.closed.push_back({first, last, material, radius});
            }
        }

    }

    void routeWays(const Context& context, Plan& plan, Masks& masks) {
        const std::int32_t side = context.side();
        const core::ValueNoise noise = context.noise(Pass::Space, 0, 14);
        // A way keeps its width off the mountains and outcrops already laid, so its line is priced by what
        // lies that close to it.
        std::vector<std::uint8_t> crowded(masks.stamped.values.size(), 0);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                if (masks.stamped.at(x, y) != kBlocking) {
                    continue;
                }
                for (std::int32_t dy = -2; dy <= 2; ++dy) {
                    for (std::int32_t dx = -2; dx <= 2; ++dx) {
                        if (masks.stamped.contains(x + dx, y + dy)) {
                            crowded[cell(side, x + dx, y + dy)] = 1;
                        }
                    }
                }
            }
        }
        VertexMask ways(side);
        plan.ways.clear();
        for (std::size_t r = 0; r < plan.regions.size(); ++r) {
            std::vector<Point> targets;
            for (const Border& border : plan.borders) {
                if (at(border.regionA) == r || at(border.regionB) == r) {
                    for (const Opening& opening : border.openings) {
                        targets.push_back(opening.centre);
                    }
                }
            }
            if (targets.empty() || plan.regions[r].seeds.empty()) {
                continue;
            }
            std::vector<std::int32_t> cost(at(side) * at(side), kUnreached);
            std::vector<std::int32_t> parent(cost.size(), -1);
            const Point seed = plan.regions[r].seeds.front();
            cost[cell(side, seed.x, seed.y)] = 0;
            flood(
                side, cost,
                [&](std::int32_t, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                    if (masks.barrier.values[at(to)] != kNoBarrier) {
                        return -1;
                    }
                    const std::int32_t straight = dx == 0 || dy == 0 ? 10 : 14;
                    const std::int32_t price =
                        straight * (60 + noise.sample(to % side, to / side).toInt()) / 100;
                    return crowded[at(to)] != 0 ? price * 12 : price;
                },
                [&](std::int32_t from, std::int32_t to) { parent[at(to)] = from; });
            for (const Point& target : targets) {
                Way way{.region = static_cast<std::int32_t>(r), .width = 2};
                auto tile = static_cast<std::int32_t>(
                    cell(side, (target.x + kSub / 2) / kSub, (target.y + kSub / 2) / kSub));
                for (std::int32_t step = 0; tile >= 0; ++step) {
                    if (step % 3 == 0 || parent[at(tile)] < 0) {
                        way.points.push_back({tile % side * kSub, tile / side * kSub});
                    }
                    tile = parent[at(tile)];
                }
                std::reverse(way.points.begin(), way.points.end());
                stampPath(ways, way.points, way.width * kSub, 1);
                plan.ways.push_back(std::move(way));
            }
        }
        for (std::size_t i = 0; i < ways.values.size(); ++i) {
            masks.keepOpen.values[i] |= ways.values[i];
        }
    }

    void closeBorders(const Context& context, Plan& plan) {
        const GeneratorNumbers& numbers = context.numbers;
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            Border& border = plan.borders[b];
            const std::int32_t teamA = plan.regions[at(border.regionA)].team;
            const std::int32_t teamB = plan.regions[at(border.regionB)].team;
            border.relation = teamA < 0 || teamB < 0 ? Relation::Neutral
                              : teamA == teamB       ? Relation::Ally
                                                     : Relation::Enemy;
            bend(context, border.path, static_cast<std::int32_t>(b), plan.character.ruggedness);
        }
        const std::vector<Material> materials = chooseMaterials(context, plan);
        // Barriers widen on a map larger than its players need, by about the root of the ratio.
        const std::int32_t recommended = recommendedEdge(context.players, numbers);
        const auto widening =
            std::clamp(static_cast<std::int32_t>(
                           core::isqrt(static_cast<std::uint64_t>(context.size) * 10'000 / at(recommended))),
                       100, numbers.widthCapPercent);
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            core::RandomStream random = context.random(Pass::Barriers, static_cast<std::int32_t>(b) + 1);
            const bool water = materials[b] == Material::Water;
            const Range width = water ? numbers.riverWidth : numbers.ridgeWidth;
            const std::int32_t widest =
                water ? width.high : width.low + (width.high - width.low) * plan.character.ruggedness / 1000;
            const std::int32_t radius =
                std::max(random.between(width.low, widest) * kSub / 2 * widening / 100,
                         water ? kSub * 7 / 4 : kSub * 5 / 2);
            cutBorder(context, plan, plan.borders[b], materials[b], radius, random);
        }
    }

    void rasterise(const Context& context, Plan& plan, Masks& masks) {
        const std::int32_t side = context.side();
        masks.barrier = VertexMask(side);
        masks.keepOpen = VertexMask(side);
        masks.stamped = VertexMask(side);
        VertexMask fringe(side);
        const core::ValueNoise swell = context.noise(Pass::Barriers, 1, 11);
        const core::ValueNoise ragged = context.noise(Pass::Barriers, 2, 5);
        // Rock first, so that a river cuts through a ridge where they meet.
        for (const Material material : {Material::Rock, Material::Water}) {
            const bool water = material == Material::Water;
            const std::uint8_t value = water ? kWater : kRock;
            const std::int32_t least = water ? kSub * 3 / 2 : kSub * 9 / 4;
            const std::int32_t swing = water ? 25 : 55;
            for (const Border& border : plan.borders) {
                for (const ClosedStretch& stretch : border.closed) {
                    if (stretch.material != material) {
                        continue;
                    }
                    for (std::size_t k = stretch.first; k < stretch.last; ++k) {
                        const Point p = border.path[k];
                        const std::int32_t wave = swell.sample(p.x / kSub, p.y / kSub).toInt() - 128;
                        const std::int32_t radius =
                            std::max(stretch.radius * (100 + wave * swing / 128) / 100, least);
                        stampSegment(masks.barrier, p, border.path[k + 1], radius, value);
                        stampSegment(fringe, p, border.path[k + 1], radius + (water ? kSub : kSub * 5 / 2),
                                     value);
                    }
                }
            }
            for (std::int32_t y = 0; y < side; ++y) {
                for (std::int32_t x = 0; x < side; ++x) {
                    if (fringe.at(x, y) == value && ragged.sample(x, y).toInt() > (water ? 170 : 148)) {
                        masks.barrier.at(x, y) = value;
                    }
                }
            }
        }

        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const Point aside = normal(border.path, opening.index, opening.gap + 3 * kSub);
                const Point from{opening.centre.x - aside.x, opening.centre.y - aside.y};
                const Point to{opening.centre.x + aside.x, opening.centre.y + aside.y};
                stampSegment(masks.keepOpen, from, to, (opening.width + 1) * kSub / 2, 1);
            }
        }
        for (const Point& home : plan.homes) {
            stampSegment(masks.keepOpen, home, home, (context.numbers.coreRadius + 2) * kSub, 1);
        }
        for (std::size_t i = 0; i < masks.barrier.values.size(); ++i) {
            if (masks.keepOpen.values[i] != 0) {
                masks.barrier.values[i] = kNoBarrier;
            }
        }
    }

}
