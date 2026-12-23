#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>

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

            // A blob of `tiles` deposit tiles of `resource` about `walk` tiles from the player's start.
            void blob(std::int32_t player, DepositResource resource, std::int32_t tiles, std::int32_t walk,
                      std::int32_t subject) {
                // The radius of a disc that holds the tiles with some spare: tiles * 1.6 / pi.
                const std::int32_t radius = static_cast<std::int32_t>(core::isqrt(at(tiles) * 51 / 100)) + 1;
                const bool coal = resource == DepositResource::Coal;
                // A way or a ridge may take a bite out of a blob; most of its disc has to be free.
                const auto fits = [&](Spot spot) {
                    if (!clear(
                            spot.x - radius, spot.y - radius, spot.x + radius, spot.y + radius,
                            [](std::int32_t, std::int32_t) { return false; }, coal)) {
                        return false;
                    }
                    std::int32_t disc = 0;
                    std::int32_t open = 0;
                    for (std::int32_t y = spot.y - radius; y <= spot.y + radius; ++y) {
                        for (std::int32_t x = spot.x - radius; x <= spot.x + radius; ++x) {
                            if (distance(x - spot.x, y - spot.y) > radius) {
                                continue;
                            }
                            if (m_masks.stamped.at(x, y) != 0) {
                                return false;
                            }
                            ++disc;
                            open += paintable(x, y, coal) ? 1 : 0;
                        }
                    }
                    return open * 100 >= disc * 82;
                };
                const auto spot = search(player, walk + radius, radius + 1, subject, fits);
                if (!spot) {
                    return;
                }
                const TerrainKind kind = coal ? TerrainKind::Coal : TerrainKind::Stone;
                for (std::int32_t y = spot->y - radius - 3; y <= spot->y + radius + 3; ++y) {
                    for (std::int32_t x = spot->x - radius - 3; x <= spot->x + radius + 3; ++x) {
                        if (x < 0 || y < 0 || x >= m_side || y >= m_side) {
                            continue;
                        }
                        const std::size_t i = cell(m_side, x, y);
                        const std::int32_t d = distance((x - spot->x) * 8, (y - spot->y) * 8) +
                                               (m_shape.sample(x, y).toInt() - 128) * 24 / 128;
                        if (!paintable(x, y, coal) || m_masks.stamped.values[i] != 0) {
                            continue;
                        }
                        if (coal && d <= (radius + 3) * 8) {
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Dirt);
                        }
                        if (d <= radius * 8 + 4) {
                            m_content.kind[i] = kindByte(kind);
                            if (!coal) {
                                m_content.height[i] = byte(m_content.under[i] + 4);
                            }
                            m_masks.stamped.values[i] = 1;
                        }
                    }
                }
                fill(resource, kind, spot->x - radius - 1, spot->y - radius - 1, spot->x + radius,
                     spot->y + radius, spot->x, spot->y, tiles);
            }

            // A mountain with a straight south foot for mines, its ore above the foot.
            void massif(std::int32_t player, DepositResource resource, std::int32_t foot, std::int32_t tiles,
                        std::int32_t walk, std::int32_t subject) {
                const bool iron = resource == DepositResource::Iron;
                const TerrainKind ore = iron ? TerrainKind::Iron : TerrainKind::Gold;
                const TerrainKind barren = iron ? TerrainKind::IronMount : TerrainKind::GoldMount;
                const std::int32_t wider = std::max(0, (12 - foot) / 2);
                const auto fits = [&](Spot spot) {
                    const std::int32_t left = spot.x - wider - 2;
                    const std::int32_t right = spot.x + foot + wider + 2;
                    const bool ground = clear(
                        left, spot.y - kMassifRows, right, spot.y + kFootRoom,
                        [&](std::int32_t x, std::int32_t y) {
                            const bool oreOrFoot =
                                y >= spot.y || (x >= spot.x - wider && x <= spot.x + foot + wider &&
                                                y > spot.y - kMassifRows);
                            // The rest of the massif may lie on a ridge and join it, never on water.
                            return oreOrFoot || m_masks.barrier.at(x, y) != kRock;
                        },
                        false);
                    return ground;
                };
                const auto spot = search(player, walk + 5, 7, subject, fits, Spot{-foot / 2, 4});
                if (!spot) {
                    return;
                }
                const std::int32_t level = m_content.under[cell(m_side, spot->x + foot / 2, spot->y)];

                // The mountain: its foot exact, its sides and top ragged.
                std::vector<std::uint8_t> inside(m_content.kind.size(), 0);
                for (std::int32_t row = 0; row <= kMassifRows; ++row) {
                    const std::int32_t y = spot->y - row;
                    const std::int32_t taper = std::max(0, row - (kMassifRows - 3)) * 2;
                    for (std::int32_t x = spot->x - wider - 4; x <= spot->x + foot + wider + 4; ++x) {
                        if (x < 0 || y < 0 || x >= m_side) {
                            continue;
                        }
                        const std::int32_t ragged = (m_shape.sample(x, y).toInt() - 128) * 3 / 128;
                        const std::int32_t spread = row == 0 ? 0 : std::min(row, wider + 2) + ragged;
                        if (x >= spot->x - spread + taper && x <= spot->x + foot + spread - taper) {
                            inside[cell(m_side, x, y)] = 1;
                        }
                    }
                }
                const std::vector<std::int32_t> depth = depths(m_side, inside);
                for (std::int32_t y = std::max(spot->y - kMassifRows, 0); y <= spot->y; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        if (inside[i] == 0 || m_masks.barrier.values[i] != kNoBarrier) {
                            continue;
                        }
                        const std::int32_t row = spot->y - y;
                        const bool ores = row == 0 ? x >= spot->x && x <= spot->x + foot
                                                   : x >= spot->x - wider && x <= spot->x + foot + wider &&
                                                         row <= kMassifRows - 1;
                        m_content.kind[i] = kindByte(ores ? ore : barren);
                        m_content.ground[i] = kindByte(TerrainKind::Grass);
                        m_content.under[i] = byte(level);
                        // The first row rises less than a mine's slope limit.
                        m_content.height[i] = byte(level + std::min(row * 8, climb(depth[i] + 2)));
                        m_masks.stamped.values[i] = 1;
                    }
                }
                // Free, flat ground in front of the foot.
                for (std::int32_t y = spot->y; y <= spot->y + kFootRoom + 1; ++y) {
                    for (std::int32_t x = spot->x - 2; x <= spot->x + foot + 2; ++x) {
                        if (x < 0 || x >= m_side || y >= m_side) {
                            continue;
                        }
                        const std::size_t i = cell(m_side, x, y);
                        if (y > spot->y || x < spot->x || x > spot->x + foot) {
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Grass);
                            m_content.under[i] = m_content.height[i] = byte(level);
                        }
                        m_masks.stamped.values[i] = 1;
                        m_masks.keepOpen.values[i] = 1;
                    }
                }
                fill(resource, ore, spot->x - wider, spot->y - kMassifRows + 1, spot->x + foot + wider - 1,
                     spot->y - 1, spot->x + foot / 2, spot->y - 4, tiles);
            }

        private:
            // Whether a deposit may be laid on the vertex. Coal is walked over, so it may lie on a way.
            [[nodiscard]] bool paintable(std::int32_t x, std::int32_t y, bool walked) const {
                return m_masks.barrier.at(x, y) == kNoBarrier && (walked || m_masks.keepOpen.at(x, y) == 0);
            }

            // Whether every vertex of the rectangle lies well inside the map and every one `covers` names is
            // free of other stamps and, unless `overWays`, of what must stay open.
            template <typename Covers>
            [[nodiscard]] bool clear(std::int32_t x0, std::int32_t y0, std::int32_t x1, std::int32_t y1,
                                     const Covers& covers, bool overWays) const {
                if (x0 < 2 || y0 < 2 || x1 > m_side - 3 || y1 > m_side - 3) {
                    return false;
                }
                for (std::int32_t y = y0; y <= y1; ++y) {
                    for (std::int32_t x = x0; x <= x1; ++x) {
                        if (!covers(x, y)) {
                            continue;
                        }
                        if (m_masks.stamped.at(x, y) != 0 || m_masks.barrier.at(x, y) == kWater ||
                            (!overWays && m_masks.keepOpen.at(x, y) != 0) ||
                            m_masks.barrier.at(x, y) == kRock) {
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
            depositor.blob(p, DepositResource::Stone, stone.tiles, stone.walk, p * 8 + 2);
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.blob(p, DepositResource::Coal, coal.tiles / 2, coal.walk, p * 8 + 3);
            depositor.blob(p, DepositResource::Coal, coal.tiles - coal.tiles / 2, coal.walk + 4, p * 8 + 4);
        }
    }

}
