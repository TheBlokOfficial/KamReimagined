#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>
#include <queue>

namespace kr::mapgen::detail {

    namespace {

        using data::DepositResource;
        using sim::TerrainKind;

        constexpr std::int32_t kBaseHeight = 32;
        constexpr std::int32_t kShoreStep = 6; // the shore steps down to the water by about this much
        constexpr std::int32_t kMassifRows = 10;
        constexpr std::int32_t kFootRoom = 4; // flat, free rows south of a mine foot

        std::uint8_t byte(std::int32_t value) {
            return static_cast<std::uint8_t>(std::clamp(value, 0, 100));
        }

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        std::int32_t distance(std::int32_t dx, std::int32_t dy) {
            return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy)));
        }

        // How far a mountain rises `depth` vertices in from its outline.
        std::int32_t climb(std::int32_t depth) {
            constexpr std::array<std::int32_t, 6> kClimb{0, 3, 13, 23, 31, 36};
            return kClimb[at(std::min(depth, 5))];
        }

        // Steps of each masked vertex from the nearest one outside the mask.
        std::vector<std::int32_t> depths(std::int32_t side, const std::vector<std::uint8_t>& inside) {
            std::vector<std::int32_t> depth(inside.size(), kUnreached);
            for (std::size_t i = 0; i < inside.size(); ++i) {
                if (inside[i] == 0) {
                    depth[i] = 0;
                }
            }
            flood(
                side, depth,
                [&](std::int32_t, std::int32_t to, std::int32_t, std::int32_t) {
                    return inside[at(to)] != 0 ? 1 : -1;
                },
                [](std::int32_t, std::int32_t) {});
            return depth;
        }

        void buildRelief(const Context& context, const Plan& plan, Content& content) {
            const std::int32_t side = context.side();
            const core::ValueNoise broad = context.noise(Pass::Relief, 0, 36);
            const core::ValueNoise hills = context.noise(Pass::Relief, 1, 12);
            core::RandomStream grain = context.random(Pass::Relief, 0);
            const std::size_t vertices = at(side) * at(side);
            content.kind.assign(vertices, kindByte(TerrainKind::Grass));
            content.ground = content.kind;
            content.height.assign(vertices, 0);
            for (std::int32_t y = 0; y < side; ++y) {
                for (std::int32_t x = 0; x < side; ++x) {
                    content.height[cell(side, x, y)] =
                        byte(kBaseHeight + (broad.sample(x, y).toInt() - 128) * 16 / 128 +
                             (hills.sample(x, y).toInt() - 128) * 7 / 128 + grain.below(3) - 1);
                }
            }
            const std::int32_t core = context.numbers.coreRadius + 2;
            constexpr std::int32_t kBlend = 10;
            for (const Point& home : plan.homes) {
                const std::int32_t hx = home.x / kSub;
                const std::int32_t hy = home.y / kSub;
                const std::int32_t level = content.height[cell(side, hx, hy)];
                const std::int32_t reach = core + kBlend;
                for (std::int32_t y = std::max(hy - reach, 0); y <= std::min(hy + reach, side - 1); ++y) {
                    for (std::int32_t x = std::max(hx - reach, 0); x <= std::min(hx + reach, side - 1); ++x) {
                        const std::int32_t d = distance(x - hx, y - hy);
                        if (d < reach) {
                            const std::int32_t weight = std::min(reach - d, kBlend);
                            std::uint8_t& height = content.height[cell(side, x, y)];
                            height = byte((level * weight + height * (kBlend - weight)) / kBlend);
                        }
                    }
                }
            }
            content.under = content.height;
            content.object.assign(at(context.size) * at(context.size), sim::Terrain::kNoObject);
            content.deposit.assign(content.object.size(), sim::kDepositNone);
        }

        void buildBarriers(const Context& context, const Plan& plan, const Masks& masks, Content& content) {
            const std::int32_t side = context.side();
            std::vector<std::uint8_t> rock(masks.barrier.values.size(), 0);
            for (std::size_t i = 0; i < rock.size(); ++i) {
                rock[i] = masks.barrier.values[i] == kRock ? 1 : 0;
            }
            const std::vector<std::int32_t> depth = depths(side, rock);
            const core::ValueNoise crest = context.noise(Pass::Barriers, 3, 6);
            // Near a home a ridge is stone: a south edge of barren ore mountain would offer a mine with no
            // ore under it.
            const std::int32_t stoneReach = context.numbers.homeRadius + 12;
            for (std::int32_t y = 0; y < side; ++y) {
                for (std::int32_t x = 0; x < side; ++x) {
                    const std::size_t i = cell(side, x, y);
                    if (masks.barrier.values[i] == kWater) {
                        content.kind[i] = content.ground[i] = kindByte(TerrainKind::Water);
                        content.height[i] = content.under[i] = byte(content.height[i] - kShoreStep);
                    } else if (masks.barrier.values[i] == kRock) {
                        const bool near = std::any_of(plan.homes.begin(), plan.homes.end(), [&](Point home) {
                            return distance(x - home.x / kSub, y - home.y / kSub) <= stoneReach;
                        });
                        content.kind[i] = kindByte(near ? TerrainKind::Stone : TerrainKind::IronMount);
                        const std::int32_t swell = (crest.sample(x, y).toInt() - 128) * 14 / 128;
                        content.height[i] =
                            byte(content.under[i] + climb(depth[i]) + (depth[i] >= 2 ? swell : 0));
                    }
                }
            }
        }

        struct Spot {
            std::int32_t x = 0; // blob centre, or the left end of a foot
            std::int32_t y = 0; // blob centre, or the row of a foot
        };

        class Depositor {
        public:
            Depositor(const Context& context, const Plan& plan, Masks& masks, Content& content)
                : m_context(context), m_plan(plan), m_masks(masks), m_content(content),
                  m_side(context.side()), m_shape(context.noise(Pass::Homes, 0, 4)) {}

            // A patch of `tiles` deposit tiles of `resource` about `walk` tiles from the player's start. It
            // grows into the free ground round a seed, stretched along a drawn direction, so it takes the
            // shape the room left between ridges, rivers and mountains allows.
            void patch(std::int32_t player, DepositResource resource, std::int32_t tiles, std::int32_t walk,
                       std::int32_t subject) {
                const bool coal = resource == DepositResource::Coal;
                const auto radius = static_cast<std::int32_t>(core::isqrt(at(tiles) / 3)) + 1;
                const std::int32_t target = walk + radius;
                const std::int32_t tolerance = m_context.numbers.walkTolerance;
                const std::int32_t reach = target + 6 * tolerance;
                core::RandomStream random = m_context.random(Pass::Homes, subject);
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;

                std::vector<std::pair<std::int32_t, std::int32_t>> seeds; // penalty, vertex
                for (std::int32_t draw = 0; draw < 4000 && seeds.size() < 40; ++draw) {
                    const std::int32_t dx = random.signedRange(reach);
                    const std::int32_t dy = random.signedRange(reach);
                    const std::int32_t off = std::abs(distance(dx, dy) - target);
                    // Farther than planned rather than not at all.
                    if (off > (draw < 1000 ? tolerance : (draw < 2000 ? 3 * tolerance : 6 * tolerance))) {
                        continue;
                    }
                    const std::int32_t x = hx + dx;
                    const std::int32_t y = hy + dy;
                    // Seeds near the edge of the start's reach would grow out of it.
                    if (distance(dx, dy) > kNearby - 12 || !free(x, y, coal)) {
                        continue;
                    }
                    const bool abroad = m_plan.regionOf[cell(m_side, x, y)] != player;
                    seeds.emplace_back(off + (abroad ? 20 : 0),
                                       static_cast<std::int32_t>(cell(m_side, x, y)));
                }
                std::stable_sort(seeds.begin(), seeds.end(),
                                 [](const auto& a, const auto& b) { return a.first < b.first; });

                Patch best;
                for (const auto& [penalty, seed] : seeds) {
                    Patch grown = grow(player, seed, tiles, coal, random);
                    if (grown.tiles.size() > best.tiles.size()) {
                        best = std::move(grown);
                    }
                    if (best.tiles.size() >= at(tiles)) {
                        break;
                    }
                }
                if (best.tiles.empty()) {
                    return;
                }
                lay(resource, best, tiles);
            }

            // A mountain with a straight south foot for mines, its ore above the foot.
            void massif(std::int32_t player, DepositResource resource, std::int32_t foot, std::int32_t tiles,
                        std::int32_t walk, std::int32_t subject) {
                const bool iron = resource == DepositResource::Iron;
                const TerrainKind ore = iron ? TerrainKind::Iron : TerrainKind::Gold;
                const TerrainKind barren = iron ? TerrainKind::IronMount : TerrainKind::GoldMount;
                core::RandomStream shape = m_context.random(Pass::Homes, subject + 0x10000);
                std::int32_t wider = std::max(0, (12 - foot) / 2) + shape.below(3);
                std::int32_t rows = shape.between(kMassifRows - 1, kMassifRows + 1);
                // Where the west and east flanks start to draw in towards the top.
                const std::int32_t shoulderWest = shape.between(1, 5);
                const std::int32_t shoulderEast = shape.between(1, 5);
                std::int32_t margin = 2; // free ground beside the mountain
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;
                const auto fits = [&](Spot spot) {
                    // Ore past the start's reach would not count as the player's.
                    if (distance(spot.x + foot / 2 - hx, spot.y - 4 - hy) > kNearby - 9) {
                        return false;
                    }
                    // The foot and the ground before it must be free. Higher up the massif may lean on a
                    // ridge, as long as the ridge leaves nearly all of the ore's ground.
                    if (!clear(spot.x - wider - margin, spot.y - rows, spot.x + foot + wider + margin,
                               spot.y + kFootRoom, [&](std::int32_t x, std::int32_t y) {
                                   return y >= spot.y || m_masks.barrier.at(x, y) != kRock;
                               })) {
                        return false;
                    }
                    std::int32_t box = 0;
                    std::int32_t rock = 0;
                    for (std::int32_t y = spot.y - rows + 1; y < spot.y; ++y) {
                        for (std::int32_t x = spot.x - wider; x <= spot.x + foot + wider; ++x) {
                            ++box;
                            rock += m_masks.barrier.at(x, y) == kRock ? 1 : 0;
                        }
                    }
                    return rock * 100 <= box * 15;
                };
                auto spot = search(player, walk + 5, 7, subject, fits, Spot{-foot / 2, 4});
                if (!spot) {
                    // A narrower and lower mountain, closer to its neighbours, still holds the quota.
                    wider = std::max(0, (12 - foot) / 2);
                    rows = kMassifRows - 2;
                    margin = 0;
                    spot = search(player, walk + 5, 7, subject, fits, Spot{-foot / 2, 4});
                }
                if (!spot) {
                    return;
                }
                const std::int32_t level = m_content.under[cell(m_side, spot->x + foot / 2, spot->y)];

                // The mountain: its foot exact, its sides and top ragged.
                std::vector<std::uint8_t> inside(m_content.kind.size(), 0);
                for (std::int32_t row = 0; row <= rows; ++row) {
                    const std::int32_t y = spot->y - row;
                    const std::int32_t drawnWest = std::max(0, row - (rows - shoulderWest)) * 3 / 2;
                    const std::int32_t drawnEast = std::max(0, row - (rows - shoulderEast)) * 3 / 2;
                    for (std::int32_t x = spot->x - wider - 5; x <= spot->x + foot + wider + 5; ++x) {
                        if (x < 0 || y < 0 || x >= m_side) {
                            continue;
                        }
                        const std::int32_t ragged = (m_shape.sample(x, y).toInt() - 128) * 4 / 128;
                        const std::int32_t spread = row == 0 ? 0 : std::min(row, wider + 2) + ragged;
                        // The flanks vary the outline but never cut into the ore's ground.
                        const std::int32_t side = std::min(row, wider);
                        const bool core =
                            row <= rows - 2 && x >= spot->x - side && x <= spot->x + foot + side;
                        if (core ||
                            (x >= spot->x - spread + drawnWest && x <= spot->x + foot + spread - drawnEast)) {
                            inside[cell(m_side, x, y)] = 1;
                        }
                    }
                }
                const std::vector<std::int32_t> depth = depths(m_side, inside);
                for (std::int32_t y = std::max(spot->y - rows, 0); y <= spot->y; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        // The ragged flanks may reach a neighbour, whose ore and free front stay theirs.
                        if (inside[i] == 0 || m_masks.barrier.values[i] != kNoBarrier ||
                            m_masks.stamped.values[i] != 0) {
                            continue;
                        }
                        const std::int32_t row = spot->y - y;
                        const bool ores =
                            row == 0 ? x >= spot->x && x <= spot->x + foot
                                     : x >= spot->x - wider && x <= spot->x + foot + wider && row <= rows - 1;
                        m_content.kind[i] = kindByte(ores ? ore : barren);
                        m_content.ground[i] = kindByte(TerrainKind::Grass);
                        m_content.under[i] = byte(level);
                        // The first row rises less than a mine's slope limit.
                        m_content.height[i] = byte(level + std::min(row * 8, climb(depth[i] + 2)));
                        m_masks.stamped.values[i] = kBlocking;
                    }
                }
                // Free, flat ground in front of the foot.
                for (std::int32_t y = spot->y; y <= spot->y + kFootRoom + 1; ++y) {
                    for (std::int32_t x = spot->x - 2; x <= spot->x + foot + 2; ++x) {
                        if (x < 0 || x >= m_side || y >= m_side) {
                            continue;
                        }
                        const std::size_t i = cell(m_side, x, y);
                        // The last row may reach a barrier, which must stay whole.
                        if (m_masks.barrier.values[i] != kNoBarrier) {
                            continue;
                        }
                        if (y > spot->y || x < spot->x || x > spot->x + foot) {
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Grass);
                            m_content.under[i] = m_content.height[i] = byte(level);
                        }
                        if (y > spot->y) {
                            m_masks.stamped.values[i] = kWalked;
                        }
                        m_masks.keepOpen.values[i] = 1;
                    }
                }
                fill(resource, ore, spot->x - wider, spot->y - rows + 1, spot->x + foot + wider - 1,
                     spot->y - 1, spot->x + foot / 2, spot->y - 4, tiles);
            }

        private:
            struct Patch {
                std::vector<std::int32_t> vertices; // in the order they were taken, nearest first
                std::vector<std::int32_t> tiles;    // tiles whose four corners are taken, in that order
            };

            // Whether a patch may take the vertex: paintable, a vertex clear of other stamps and outside
            // every start core.
            [[nodiscard]] bool free(std::int32_t x, std::int32_t y, bool walked) const {
                if (x < 2 || y < 2 || x > m_side - 3 || y > m_side - 3 || !paintable(x, y, walked)) {
                    return false;
                }
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        if (m_masks.stamped.at(x + dx, y + dy) != 0) {
                            return false;
                        }
                    }
                }
                const std::int32_t core = m_context.numbers.coreRadius;
                return std::none_of(m_plan.homes.begin(), m_plan.homes.end(), [&](Point home) {
                    return distance(x - home.x / kSub, y - home.y / kSub) <= core;
                });
            }

            // Takes free vertices from `seed` outwards until they hold `tiles` whole tiles or none is left.
            [[nodiscard]] Patch grow(std::int32_t player, std::int32_t seed, std::int32_t tiles, bool walked,
                                     core::RandomStream& random) const {
                constexpr std::array<std::array<std::int32_t, 2>, 8> kAxes{
                    {{10, 0}, {9, 4}, {7, 7}, {4, 9}, {0, 10}, {-4, 9}, {-7, 7}, {-9, 4}}};
                const auto [ax, ay] = kAxes[at(random.below(8))];
                const std::int32_t stretch = random.between(130, 230); // length against breadth, percent
                const std::int32_t sx = seed % m_side;
                const std::int32_t sy = seed / m_side;
                const auto price = [&](std::int32_t x, std::int32_t y) {
                    const std::int32_t along = ((x - sx) * ax + (y - sy) * ay) * 16 / 10;
                    const std::int32_t across = ((y - sy) * ax - (x - sx) * ay) * 16 / 10 * stretch / 100;
                    const bool abroad = m_plan.regionOf[cell(m_side, x, y)] != player;
                    return distance(along, across) + (m_shape.sample(x, y).toInt() - 128) * 56 / 128 +
                           (abroad ? 24 : 0);
                };

                using Entry = std::pair<std::int32_t, std::int32_t>;
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                std::vector<std::uint8_t> state(m_content.kind.size(), 0); // 1 queued, 2 taken
                Patch patch;
                open.emplace(0, seed);
                state[at(seed)] = 1;
                while (!open.empty() && patch.tiles.size() < at(tiles)) {
                    const std::int32_t vertex = open.top().second;
                    open.pop();
                    const std::int32_t x = vertex % m_side;
                    const std::int32_t y = vertex / m_side;
                    state[at(vertex)] = 2;
                    patch.vertices.push_back(vertex);
                    for (std::int32_t ty = y - 1; ty <= y; ++ty) {
                        for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                            if (state[cell(m_side, tx, ty)] == 2 && state[cell(m_side, tx + 1, ty)] == 2 &&
                                state[cell(m_side, tx, ty + 1)] == 2 &&
                                state[cell(m_side, tx + 1, ty + 1)] == 2) {
                                patch.tiles.push_back(ty * m_context.size + tx);
                            }
                        }
                    }
                    for (const auto& [dx, dy] :
                         {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                        const std::size_t next = cell(m_side, x + dx, y + dy);
                        if (state[next] == 0 && free(x + dx, y + dy, walked) &&
                            distance(x + dx - m_plan.homes[at(player)].x / kSub,
                                     y + dy - m_plan.homes[at(player)].y / kSub) < kNearby - 1) {
                            state[next] = 1;
                            open.emplace(price(x + dx, y + dy), static_cast<std::int32_t>(next));
                        }
                    }
                }
                return patch;
            }

            void lay(DepositResource resource, const Patch& patch, std::int32_t tiles) {
                const bool coal = resource == DepositResource::Coal;
                const std::uint8_t kind = kindByte(coal ? TerrainKind::Coal : TerrainKind::Stone);
                const std::uint8_t mark = coal ? kWalked : kBlocking;
                for (const std::int32_t vertex : patch.vertices) {
                    const std::size_t i = at(vertex);
                    m_content.kind[i] = kind;
                    if (coal) {
                        m_content.ground[i] = kindByte(TerrainKind::Dirt);
                    } else {
                        m_content.height[i] = byte(m_content.under[i] + 4);
                    }
                }
                // Coal lies on dirt, which spreads a little past it.
                for (const std::int32_t vertex : patch.vertices) {
                    const std::int32_t x = vertex % m_side;
                    const std::int32_t y = vertex / m_side;
                    const std::int32_t skirt = 1 + (m_shape.sample(x, y).toInt() > 128 ? 2 : 0);
                    for (std::int32_t dy = -skirt; coal && dy <= skirt; ++dy) {
                        for (std::int32_t dx = -skirt; dx <= skirt; ++dx) {
                            if (free(x + dx, y + dy, true)) {
                                const std::size_t i = cell(m_side, x + dx, y + dy);
                                if (m_content.kind[i] == kindByte(TerrainKind::Grass)) {
                                    m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Dirt);
                                }
                            }
                        }
                    }
                }
                for (const std::int32_t vertex : patch.vertices) {
                    m_masks.stamped.values[at(vertex)] = mark;
                }
                const std::size_t count = std::min(patch.tiles.size(), at(tiles));
                for (std::size_t i = 0; i < count; ++i) {
                    const std::int32_t stage = i * 3 < count ? 5 : (i * 3 < count * 2 ? 4 : 3);
                    m_content.deposit[at(patch.tiles[i])] =
                        sim::encodeDeposit({resource, static_cast<std::uint8_t>(stage), false});
                }
            }

            // Whether a deposit may be laid on the vertex. Coal is walked over, so it may lie on a way.
            [[nodiscard]] bool paintable(std::int32_t x, std::int32_t y, bool walked) const {
                return m_masks.barrier.at(x, y) == kNoBarrier && (walked || m_masks.keepOpen.at(x, y) == 0);
            }

            // Whether every vertex of the rectangle lies well inside the map and every one `covers` names is
            // free of other stamps, of barriers and of what must stay open.
            template <typename Covers>
            [[nodiscard]] bool clear(std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1,
                                     const Covers& covers) const {
                if (x0 < 2 || y0 < 2 || x1 > m_side - 3 || y1 > m_side - 3) {
                    return false;
                }
                for (std::int32_t y = y0; y <= y1; ++y) {
                    for (std::int32_t x = x0; x <= x1; ++x) {
                        if (!covers(x, y)) {
                            continue;
                        }
                        if (m_masks.stamped.at(x, y) != 0 || m_masks.barrier.at(x, y) != kNoBarrier ||
                            m_masks.keepOpen.at(x, y) != 0) {
                            return false;
                        }
                    }
                }
                for (const Point& home : m_plan.homes) {
                    const std::int32_t hx = home.x / kSub;
                    const std::int32_t hy = home.y / kSub;
                    if (distance(std::clamp(hx, x0, x1) - hx, std::clamp(hy, y0, y1) - hy) <=
                        m_context.numbers.coreRadius) {
                        return false;
                    }
                }
                return true;
            }

            // A spot whose point `anchor` lies about `target` tiles from the start, inside the player's
            // region where one is found: the closest to that among a number of random draws that fit.
            template <typename Fits>
            [[nodiscard]] std::optional<Spot> search(std::int32_t player, std::int32_t target,
                                                     std::int32_t spread, std::int32_t subject,
                                                     const Fits& fits, Spot anchor = {}) const {
                core::RandomStream random = m_context.random(Pass::Homes, subject);
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;
                const std::int32_t tolerance = m_context.numbers.walkTolerance;
                const std::int32_t reach = target + spread + 6 * tolerance;
                std::optional<Spot> best;
                std::int32_t bestPenalty = 0;
                std::int32_t found = 0;
                for (std::int32_t draw = 0; draw < 6000 && found < 24; ++draw) {
                    // Farther than planned rather than not at all.
                    if (draw >= 3000 && found > 0) {
                        break;
                    }
                    const std::int32_t dx = random.signedRange(reach);
                    const std::int32_t dy = random.signedRange(reach);
                    const std::int32_t off = std::abs(distance(dx, dy) - target);
                    if (off > (draw < 1500 ? tolerance : (draw < 3000 ? 3 * tolerance : 6 * tolerance))) {
                        continue;
                    }
                    const Spot spot{hx + dx + anchor.x, hy + dy + anchor.y};
                    if (!fits(spot)) {
                        continue;
                    }
                    ++found;
                    const std::int32_t x = std::clamp(hx + dx, 0, m_side - 1);
                    const std::int32_t y = std::clamp(hy + dy, 0, m_side - 1);
                    const bool abroad = m_plan.regionOf[cell(m_side, x, y)] != player;
                    const std::int32_t penalty = off + (abroad ? 20 : 0);
                    if (!best || penalty < bestPenalty) {
                        best = spot;
                        bestPenalty = penalty;
                    }
                }
                return best;
            }

            // Lays up to `tiles` deposits on the tiles of the rectangle whose corners are all of `kind`, the
            // nearest to the centre first, richer in the middle.
            void fill(DepositResource resource, TerrainKind kind, std::int32_t x0, std::int32_t y0,
                      std::int32_t x1, std::int32_t y1, std::int32_t cx, std::int32_t cy,
                      std::int32_t tiles) {
                std::vector<std::pair<std::int32_t, std::int32_t>> found; // distance, tile
                const std::uint8_t wanted = kindByte(kind);
                for (std::int32_t y = std::max(y0, 0); y <= std::min(y1, m_context.size - 1); ++y) {
                    for (std::int32_t x = std::max(x0, 0); x <= std::min(x1, m_context.size - 1); ++x) {
                        if (m_content.kind[cell(m_side, x, y)] == wanted &&
                            m_content.kind[cell(m_side, x + 1, y)] == wanted &&
                            m_content.kind[cell(m_side, x, y + 1)] == wanted &&
                            m_content.kind[cell(m_side, x + 1, y + 1)] == wanted) {
                            found.emplace_back(distance((x - cx) * 8, (y - cy) * 8), y * m_context.size + x);
                        }
                    }
                }
                std::sort(found.begin(), found.end());
                const std::size_t count = std::min(found.size(), at(tiles));
                for (std::size_t i = 0; i < count; ++i) {
                    const std::int32_t stage = i * 3 < count ? 5 : (i * 3 < count * 2 ? 4 : 3);
                    m_content.deposit[at(found[i].second)] =
                        sim::encodeDeposit({resource, static_cast<std::uint8_t>(stage), false});
                }
            }

            const Context& m_context;
            const Plan& m_plan;
            Masks& m_masks;
            Content& m_content;
            std::int32_t m_side;
            core::ValueNoise m_shape;
        };

    }

    void buildHomes(const Context& context, const Plan& plan, Masks& masks, Content& content) {
        const GeneratorNumbers& numbers = context.numbers;
        buildRelief(context, plan, content);
        buildBarriers(context, plan, masks, content);

        const auto& [stone, coal, iron, gold] = numbers.deposits;
        Depositor depositor(context, plan, masks, content);
        // Every player's largest stamp first: it is the hardest to place.
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.massif(p, DepositResource::Iron, numbers.ironFoot, iron.tiles, iron.walk, p * 8);
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.massif(p, DepositResource::Gold, numbers.goldFoot, gold.tiles, gold.walk, p * 8 + 1);
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.patch(p, DepositResource::Stone, stone.tiles, stone.walk, p * 8 + 2);
        }
        // Coal last: it needs the most ground and takes whatever shape is left.
        for (std::int32_t p = 0; p < context.players; ++p) {
            const std::int32_t first =
                coal.tiles * context.random(Pass::Homes, p * 8 + 5).between(40, 70) / 100;
            depositor.patch(p, DepositResource::Coal, first, coal.walk, p * 8 + 3);
            depositor.patch(p, DepositResource::Coal, coal.tiles - first, coal.walk + 4, p * 8 + 4);
        }
    }

}
