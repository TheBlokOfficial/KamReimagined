#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>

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

        std::int32_t pointAt(const std::vector<std::int32_t>& arc, std::int32_t distance) {
            const auto found = std::lower_bound(arc.begin(), arc.end(), distance);
            return static_cast<std::int32_t>(
                std::min<std::ptrdiff_t>(found - arc.begin(), static_cast<std::ptrdiff_t>(arc.size()) - 1));
        }

        // How one border is to be closed.
        struct Barrier {
            Material material = Material::Rock;
            std::int32_t from = 0; // core radius at the front of the path, in sub-units
            std::int32_t to = 0;   // and at its back
            std::int32_t chain = -1;
            // The widest river or main ridge of another border meeting each end, which an opening keeps off.
            std::int32_t meetingFront = 0;
            std::int32_t meetingBack = 0;
        };

        // A passage asked for, at a distance along the border's path.
        struct Cut {
            std::int32_t centre = 0; // sub-units
            std::int32_t width = 0;  // walkable tiles
        };

        std::int32_t widestOpening(const Context& context, const Plan& plan) {
            const Range width = context.numbers.openingWidth;
            return width.low + (width.high - width.low) * plan.character.openness / 1000;
        }

        // The part of the path, in sub-units, in which an opening stays clear of the junctions at its ends.
        std::pair<std::int32_t, std::int32_t> openRoom(const Barrier& barrier, std::int32_t total,
                                                       std::int32_t widest) {
            const std::int32_t own = std::max(barrier.from, barrier.to);
            const std::int32_t spare = (widest / 2 + 4) * kSub;
            return {std::max(own, barrier.meetingFront) + spare,
                    total - std::max(own, barrier.meetingBack) - spare};
        }

        std::int32_t openingSpacing(const Plan& plan) {
            return 75 - plan.character.openness * 45 / 1000;
        }

        // The openings of a border that is crossed on its own, spread along it.
        std::vector<Cut> spreadCuts(const Context& context, const Plan& plan, const Barrier& barrier,
                                    std::int32_t total, core::RandomStream& random) {
            const std::int32_t widest = widestOpening(context, plan);
            const auto [low, high] = openRoom(barrier, total, widest);
            std::vector<Cut> cuts;
            if (high < low) {
                return cuts;
            }
            const std::int32_t margin = low / kSub;
            const std::int32_t usable = (high - low) / kSub;
            const std::int32_t spacing = openingSpacing(plan);
            std::int32_t count = std::max(1, (total / kSub + spacing / 2) / spacing);
            count = std::min(count, usable / context.numbers.openingSpacing + 1);
            const std::int32_t stride = count > 1 ? usable / (count - 1) : 0;
            const std::int32_t play = count > 1 ? (stride - context.numbers.openingSpacing) / 2 : usable / 3;
            for (std::int32_t i = 0; i < count; ++i) {
                const std::int32_t centre =
                    std::clamp((count > 1 ? margin + i * stride : margin + usable / 2) +
                                   random.signedRange(std::max(play, 0)),
                               margin, margin + usable);
                cuts.push_back({centre * kSub, random.between(context.numbers.openingWidth.low, widest)});
            }
            return cuts;
        }

        // The broad way through a barrier between friends, on a border long enough to stay a barrier.
        void friendlyCut(std::int32_t total, std::int32_t widest, core::RandomStream& random,
                         std::vector<Cut>& cuts) {
            const std::int32_t width = random.between(3 * widest / 2, 2 * widest);
            if (total >= (width + 20) * kSub) {
                cuts.push_back({total / 2, width});
            }
        }

        // The crossings of a river, spread along its whole course and not border by border, so that it runs
        // on unbroken past the junctions. Friends get a broad crossing on each long enough border they share.
        void cutRiver(const Context& context, const Plan& plan, const Chain& chain,
                      const std::vector<Barrier>& barriers, core::RandomStream& random,
                      std::vector<std::vector<Cut>>& cuts) {
            const std::int32_t widest = widestOpening(context, plan);
            struct Room {
                std::size_t border = 0;
                std::int32_t low = 0;
                std::int32_t tiles = 0;
            };
            std::vector<Room> rooms;
            std::int32_t usable = 0;
            std::int32_t tiles = 0;
            for (const std::int32_t index : chain.borders) {
                const std::size_t b = at(index);
                const std::int32_t total = arcs(plan.borders[b].path).back();
                const auto [low, high] = openRoom(barriers[b], total, widest);
                if (plan.borders[b].relation == Relation::Ally) {
                    friendlyCut(total, widest, random, cuts[b]);
                    continue;
                }
                tiles += total / kSub;
                if (high >= low) {
                    rooms.push_back({b, low, (high - low) / kSub});
                    usable += (high - low) / kSub;
                }
            }
            if (rooms.empty()) {
                return;
            }
            // Each crossing breaks the water, so a river has fewer than a ridge and keeps them far enough
            // apart that what lies between still reads as river and not as a pond.
            const std::int32_t spacing = openingSpacing(plan) * 3 / 2;
            // A single crossing between enemies is a stalemate, so the main river has two or more.
            std::int32_t count =
                std::max(chain.mouth == Mouth::Edge ? 2 : 1, (tiles + spacing / 2) / spacing);
            count = std::min(count, usable / (2 * context.numbers.openingSpacing) + 1);
            const std::int32_t stride = usable / count;
            for (std::int32_t i = 0; i < count; ++i) {
                std::int32_t along = i * stride + stride / 2 + random.signedRange(stride / 4);
                for (const Room& room : rooms) {
                    if (along <= room.tiles) {
                        cuts[room.border].push_back(
                            {room.low + along * kSub,
                             random.between(context.numbers.openingWidth.low, widest)});
                        break;
                    }
                    along -= room.tiles;
                }
            }
        }

        void cutBorder(const Context& context, Border& border, const Barrier& barrier,
                       std::vector<Cut> cuts) {
            const std::vector<std::int32_t> arc = arcs(border.path);
            const std::int32_t total = std::max(arc.back(), 1);
            const std::size_t last = border.path.size() - 1;
            const bool water = barrier.material == Material::Water;
            const auto radiusAt = [&](std::size_t k) {
                return barrier.from +
                       static_cast<std::int32_t>(std::int64_t{barrier.to - barrier.from} * arc[k] / total);
            };
            std::ranges::sort(cuts, {}, &Cut::centre);
            std::size_t first = 0;
            const auto close = [&](std::size_t end) {
                border.closed.push_back({first, end, barrier.material, radiusAt(first), radiusAt(end)});
            };
            for (const Cut& cut : cuts) {
                Opening opening;
                opening.index = static_cast<std::size_t>(pointAt(arc, cut.centre));
                opening.width = cut.width;
                opening.centre = border.path[opening.index];
                opening.river = water && opening.index > 0 && opening.index < last;
                // A causeway reads as laid across the river only while it is narrow.
                if (opening.river) {
                    opening.width = std::min(cut.width, context.numbers.openingWidth.low + 1);
                }
                // Water closes a tile more than its vertices and rock a tile less.
                opening.gap = radiusAt(opening.index) + (opening.width + (water ? 2 : 0)) * kSub / 2;
                // The river runs on unbroken: its crossing is cut out of the finished water.
                if (opening.river) {
                    border.openings.push_back(opening);
                    continue;
                }
                const auto before = static_cast<std::size_t>(pointAt(arc, cut.centre - opening.gap));
                const auto after = static_cast<std::size_t>(pointAt(arc, cut.centre + opening.gap));
                if (before > first) {
                    close(before - 1);
                }
                first = std::max(first, after);
                border.openings.push_back(opening);
            }
            if (first < last) {
                close(last);
            }
        }

        // Between friends at most a spur from one end, the rest open.
        void spur(const Context& context, const Plan& plan, Border& border, std::int32_t radius,
                  core::RandomStream& random) {
            const std::vector<std::int32_t> arc = arcs(border.path);
            const std::int32_t total = arc.back();
            const std::size_t last = border.path.size() - 1;
            if (total < 24 * kSub || !random.chance(1000 - plan.character.openness, 1000)) {
                return;
            }
            const std::int32_t reach = total * random.between(30, 60) / 100;
            const bool fromBack = onEdge(context, border.path.back());
            const auto cut = static_cast<std::size_t>(pointAt(arc, fromBack ? total - reach : reach));
            border.closed.push_back(
                {fromBack ? cut : 0, fromBack ? last : cut, Material::Rock, radius, radius});
        }

        // Material and width of every border: the chains' own, rock of a drawn width for the rest.
        std::vector<Barrier> barriersOf(const Context& context, const Plan& plan) {
            const GeneratorNumbers& numbers = context.numbers;
            // Barriers widen on a map larger than its players need, by about the root of the ratio.
            const std::int32_t recommended = recommendedEdge(context.players, numbers);
            const auto widening =
                std::clamp(static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(context.size) *
                                                                 10'000 / at(recommended))),
                           100, numbers.widthCapPercent);
            std::vector<Barrier> barriers(plan.borders.size());
            for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                core::RandomStream random =
                    context.random(Pass::Barriers, static_cast<std::int32_t>(b) + 0x10000);
                const Range width = numbers.ridgeWidth;
                const std::int32_t widest =
                    width.low + (width.high - width.low) * plan.character.ruggedness / 1000;
                const std::int32_t radius =
                    std::max(random.between(width.low, widest) * kSub / 2 * widening / 100, kSub * 5 / 2);
                barriers[b].from = barriers[b].to = radius;
            }
            for (std::size_t c = 0; c < plan.chains.size(); ++c) {
                const Chain& chain = plan.chains[c];
                const bool water = chain.material == Material::Water;
                std::int32_t total = 0;
                for (const std::int32_t b : chain.borders) {
                    total += arcs(plan.borders[at(b)].path).back() / kSub;
                }
                std::int32_t passed = 0;
                for (std::size_t i = 0; i < chain.borders.size(); ++i) {
                    Barrier& barrier = barriers[at(chain.borders[i])];
                    const std::int32_t tiles = arcs(plan.borders[at(chain.borders[i])].path).back() / kSub;
                    // A river is narrow at its source and broad at its mouth.
                    const auto radiusAt = [&](std::int32_t along) {
                        const std::int32_t percent = water ? 75 + 45 * along / std::max(total, 1) : 100;
                        return std::max(chain.radius * percent / 100, water ? kSub * 7 / 4 : kSub * 5 / 2);
                    };
                    const std::int32_t start = radiusAt(passed);
                    passed += tiles;
                    const std::int32_t end = radiusAt(passed);
                    barrier.material = chain.material;
                    barrier.from = chain.reversed[i] != 0 ? end : start;
                    barrier.to = chain.reversed[i] != 0 ? start : end;
                    barrier.chain = static_cast<std::int32_t>(c);
                }
            }
            for (std::size_t b = 0; b < plan.borders.size(); ++b) {
                const std::vector<Point>& path = plan.borders[b].path;
                for (std::size_t o = 0; o < plan.borders.size(); ++o) {
                    if (o == b || barriers[o].chain < 0) {
                        continue;
                    }
                    const std::vector<Point>& other = plan.borders[o].path;
                    if (other.front() == path.front() || other.back() == path.front()) {
                        barriers[b].meetingFront =
                            std::max(barriers[b].meetingFront,
                                     other.front() == path.front() ? barriers[o].from : barriers[o].to);
                    }
                    if (other.front() == path.back() || other.back() == path.back()) {
                        barriers[b].meetingBack =
                            std::max(barriers[b].meetingBack,
                                     other.front() == path.back() ? barriers[o].from : barriers[o].to);
                    }
                }
            }
            return barriers;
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
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            Border& border = plan.borders[b];
            const std::int32_t teamA = plan.regions[at(border.regionA)].team;
            const std::int32_t teamB = plan.regions[at(border.regionB)].team;
            border.relation = teamA < 0 || teamB < 0 ? Relation::Neutral
                              : teamA == teamB       ? Relation::Ally
                                                     : Relation::Enemy;
            bend(context, border.path, static_cast<std::int32_t>(b), plan.character.ruggedness);
        }
        plan.chains = chooseChains(context, plan);
        const std::vector<Barrier> barriers = barriersOf(context, plan);
        std::vector<std::vector<Cut>> cuts(plan.borders.size());
        for (std::size_t c = 0; c < plan.chains.size(); ++c) {
            if (plan.chains[c].material == Material::Water) {
                core::RandomStream random =
                    context.random(Pass::Barriers, static_cast<std::int32_t>(c) + 0x20000);
                cutRiver(context, plan, plan.chains[c], barriers, random, cuts);
            }
        }
        for (std::size_t b = 0; b < plan.borders.size(); ++b) {
            core::RandomStream random = context.random(Pass::Barriers, static_cast<std::int32_t>(b) + 1);
            Border& border = plan.borders[b];
            const Barrier& barrier = barriers[b];
            if (border.relation == Relation::Ally && barrier.chain < 0) {
                spur(context, plan, border, barrier.from, random);
                continue;
            }
            if (barrier.material == Material::Rock) {
                const std::int32_t total = arcs(border.path).back();
                cuts[b] = spreadCuts(context, plan, barrier, total, random);
                if (border.relation == Relation::Ally) {
                    cuts[b].clear();
                    friendlyCut(total, widestOpening(context, plan), random, cuts[b]);
                }
            }
            cutBorder(context, border, barrier, std::move(cuts[b]));
        }
    }

    namespace {

        // Dries every water body of fewer than kLeastWater vertices: the ragged fringe of a river drops
        // single vertices off its bank, and openings and crossings cut others loose, which would be drawn
        // as dark holes in the ground.
        void drainSpecks(VertexMask& barrier) {
            constexpr std::size_t kLeastWater = 3;
            constexpr std::array<std::array<std::int32_t, 2>, 4> kBeside{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
            VertexMask seen(barrier.side);
            std::vector<std::pair<std::int32_t, std::int32_t>> body;
            for (std::int32_t y = 0; y < barrier.side; ++y) {
                for (std::int32_t x = 0; x < barrier.side; ++x) {
                    if (barrier.at(x, y) != kWater || seen.at(x, y) != 0) {
                        continue;
                    }
                    body.assign(1, {x, y});
                    seen.at(x, y) = 1;
                    for (std::size_t next = 0; next < body.size(); ++next) {
                        for (const auto& [dx, dy] : kBeside) {
                            const std::int32_t nx = body[next].first + dx;
                            const std::int32_t ny = body[next].second + dy;
                            if (barrier.contains(nx, ny) && barrier.at(nx, ny) == kWater &&
                                seen.at(nx, ny) == 0) {
                                seen.at(nx, ny) = 1;
                                body.emplace_back(nx, ny);
                            }
                        }
                    }
                    if (body.size() < kLeastWater) {
                        for (const auto& [wx, wy] : body) {
                            barrier.at(wx, wy) = kNoBarrier;
                        }
                    }
                }
            }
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
                    const std::vector<std::int32_t> arc = arcs(border.path);
                    const std::int32_t span = std::max(arc[stretch.last] - arc[stretch.first], 1);
                    for (std::size_t k = stretch.first; k < stretch.last; ++k) {
                        const Point p = border.path[k];
                        const std::int32_t wave = swell.sample(p.x / kSub, p.y / kSub).toInt() - 128;
                        const std::int32_t even =
                            stretch.radius +
                            static_cast<std::int32_t>(std::int64_t{stretch.endRadius - stretch.radius} *
                                                      (arc[k] - arc[stretch.first]) / span);
                        const std::int32_t radius = std::max(even * (100 + wave * swing / 128) / 100, least);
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
                // A rounded corridor would bite holes into the banks of a river.
                if (opening.river) {
                    continue;
                }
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
        // Last, since a crossing is placed by the shape the water has in the end.
        layCrossings(context, plan, masks);
        drainSpecks(masks.barrier);
    }

}
