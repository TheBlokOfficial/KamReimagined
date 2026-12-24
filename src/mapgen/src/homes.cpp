#include "work.hpp"

#include <kr/content/mine_sites.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/data/house_footprint.hpp>

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <iterator>
#include <queue>
#include <set>

namespace kr::mapgen::detail {

    namespace {

        using data::DepositResource;
        using sim::TerrainKind;

        constexpr std::int32_t kMassifRows = 10;
        constexpr std::int32_t kFootRoom = 4; // flat, free rows south of a mine foot
        // Shares of a coal field's tiles below stages 2, 3 and 4, percent; the rest are stage 4. The full
        // stage is left out: it is solid black and reads as a square cut out of the ground.
        constexpr std::array<std::size_t, 3> kCoalShares{21, 43, 70};
        constexpr std::int32_t kStoneRagged = 14; // tenths of a vertex an outcrop's outline may stray
        constexpr std::int32_t kLongestRun = 3;   // tiles of an outcrop's outline in one straight line
        // The fewest vertices between stone and water: with less, no ring of grass fits beside the shore.
        constexpr std::int32_t kLeastBankGap = 3;
        constexpr std::int32_t kBareGap = 2;        // vertices an outcrop keeps from the coal's earth
        constexpr std::int32_t kStrayPercent = 2;   // of a field's coal, in lone tiles beside it
        constexpr std::int32_t kSpreadPercent = 95; // of its planned tiles that a field covers at least
        constexpr std::int32_t kMaxFields = 4;      // of coal per player
        constexpr std::int32_t kSeedsTried = 8;     // per coal field, before the roomiest is taken
        constexpr std::int32_t kFar = 100000;       // tenths of a tile, for ground that cannot be walked to
        constexpr std::int32_t kEvenRounds = 6;     // of laying all coal again until the amounts agree
        constexpr std::int32_t kBeltRock = 4;       // tiles of ore rock from coal that earth runs up to

        std::uint8_t byte(std::int32_t value) {
            return static_cast<std::uint8_t>(std::clamp(value, 0, 150));
        }

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        std::int32_t distance(std::int32_t dx, std::int32_t dy) {
            return static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(dx * dx + dy * dy)));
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

        // The barren mountain of every rock vertex: iron, with gold on a ridge here and there. A ridge is
        // of one metal as a whole, because a seam between two beside grass puts three kinds on a tile; the
        // largest stays iron so that gold never takes over a map.
        std::vector<std::uint8_t> ridgeMetals(const Context& context, const std::vector<std::uint8_t>& rock) {
            const std::int32_t side = context.side();
            std::vector<std::vector<std::int32_t>> ridges;
            std::vector<std::uint8_t> seen(rock.size(), 0);
            for (std::size_t first = 0; first < rock.size(); ++first) {
                if (rock[first] == 0 || seen[first] != 0) {
                    continue;
                }
                std::vector<std::int32_t> ridge{static_cast<std::int32_t>(first)};
                seen[first] = 1;
                for (std::size_t next = 0; next < ridge.size(); ++next) {
                    const std::int32_t x = ridge[next] % side;
                    const std::int32_t y = ridge[next] / side;
                    for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, side - 1); ++ny) {
                        for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, side - 1); ++nx) {
                            const std::size_t i = cell(side, nx, ny);
                            if (rock[i] != 0 && seen[i] == 0) {
                                seen[i] = 1;
                                ridge.push_back(static_cast<std::int32_t>(i));
                            }
                        }
                    }
                }
                ridges.push_back(std::move(ridge));
            }
            std::size_t largest = 0;
            for (std::size_t r = 1; r < ridges.size(); ++r) {
                if (ridges[r].size() > ridges[largest].size()) {
                    largest = r;
                }
            }
            core::RandomStream random = context.random(Pass::Barriers, 0x10000);
            std::vector<std::uint8_t> metal(rock.size(), kindByte(TerrainKind::IronMount));
            for (std::size_t r = 0; r < ridges.size(); ++r) {
                if (random.below(100) < 30 && r != largest) {
                    for (const std::int32_t vertex : ridges[r]) {
                        metal[at(vertex)] = kindByte(TerrainKind::GoldMount);
                    }
                }
            }
            return metal;
        }

        void buildBarriers(const Context& context, const Masks& masks, Content& content) {
            const std::int32_t side = context.side();
            std::vector<std::uint8_t> rock(masks.barrier.values.size(), 0);
            for (std::size_t i = 0; i < rock.size(); ++i) {
                rock[i] = masks.barrier.values[i] == kRock ? 1 : 0;
            }
            const std::vector<std::uint8_t> metal = ridgeMetals(context, rock);
            for (std::int32_t y = 0; y < side; ++y) {
                for (std::int32_t x = 0; x < side; ++x) {
                    const std::size_t i = cell(side, x, y);
                    if (masks.barrier.values[i] == kWater) {
                        content.kind[i] = content.ground[i] = kindByte(TerrainKind::Water);
                        content.height[i] = content.under[i] = byte(content.height[i] - kShoreStep);
                    } else if (masks.barrier.values[i] == kRock) {
                        content.kind[i] = metal[i];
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
                  m_side(context.side()), m_shape(context.noise(Pass::Homes, 0, 4)),
                  m_ragged(context.noise(Pass::Scenes, 1, 5)) {}

            // An outcrop of `tiles` stone tiles about `walk` tiles from the player's start. It grows into the
            // free ground round a seed, stretched along a drawn direction, so it takes the shape the room
            // left between ridges, rivers, mountains and coal allows.
            void stonePatch(std::int32_t player, std::int32_t tiles, std::int32_t walk,
                            std::int32_t subject) {
                const auto radius = static_cast<std::int32_t>(core::isqrt(at(tiles) / 3)) + 1;
                const std::int32_t target = walk + radius;
                const std::int32_t tolerance = m_context.numbers.walkTolerance;
                const std::int32_t reach = target + 6 * tolerance;
                core::RandomStream random = m_context.random(Pass::Homes, subject);
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;

                std::vector<std::int32_t> best; // tiles
                // Tiles short of the amount, then how far the outline is from broken up.
                std::pair<std::int32_t, std::int32_t> flaw{tiles + 1, 0};
                bool roomy = false; // some seed had room for the whole amount
                // A cramped start takes narrower gaps rather than less stone, but never none: first to other
                // deposits and rock, then to water.
                std::vector<std::pair<std::int32_t, std::int32_t>> gaps; // to rock, to water
                for (std::int32_t bank = m_context.numbers.stone.bankGap; bank >= kLeastBankGap; --bank) {
                    for (std::int32_t apart = 3; apart > 0; --apart) {
                        gaps.emplace_back(apart, bank);
                    }
                }
                for (const auto& [apart, bank] : gaps) {
                    if (roomy) {
                        break;
                    }
                    m_apart = apart;
                    m_bankGap = bank;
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
                        if (distance(dx, dy) > kNearby - 12 || !free(x, y)) {
                            continue;
                        }
                        const bool abroad = m_plan.regionOf[cell(m_side, x, y)] != player;
                        seeds.emplace_back(off + (abroad ? 20 : 0),
                                           static_cast<std::int32_t>(cell(m_side, x, y)));
                    }
                    std::stable_sort(seeds.begin(), seeds.end(),
                                     [](const auto& a, const auto& b) { return a.first < b.first; });

                    for (const auto& [penalty, seed] : seeds) {
                        Patch grown = growStone(player, seed, tiles, random);
                        if (grown.tiles.empty()) {
                            continue;
                        }
                        roomy = roomy || grown.tiles.size() >= at(tiles);
                        grown.tiles.resize(std::min(grown.tiles.size(), at(tiles)));
                        std::vector<std::int32_t> shaped = shapeStone(player, grown.tiles, tiles, random);
                        const std::pair value{std::max(tiles - static_cast<std::int32_t>(shaped.size()), 0),
                                              straightness(Tiles(shaped.begin(), shaped.end()))};
                        if (value < flaw) {
                            flaw = value;
                            best = std::move(shaped);
                        }
                        // Ground too narrow to break the outline on is left for another seed.
                        if (roomy && flaw == std::pair{0, 0}) {
                            break;
                        }
                    }
                }
                if (!best.empty()) {
                    layStone(best, random);
                }
            }

            // Lays every player's coal in fields near their iron and gold mines, as far off and as split
            // as the map draws for all alike. Every player gets `quota` tiles' worth of coal; where one
            // of them has no room for it, the others get as little as that one.
            void coalFloors(std::int32_t quota) {
                measureGround();
                const CoalTendency tendency = coalTendency(m_context);
                const Content content = m_content;
                const Masks masks = m_masks;
                // The floor is also counted in tiles held, and a small field of full stages covers fewer
                // than the units it was laid from stand for.
                const std::int32_t least = m_context.numbers.coal.floor * 106 / 100;
                std::int32_t tiles = quota;
                for (std::int32_t round = 0; round < kEvenRounds; ++round) {
                    // A smaller field leaves different ground to the players after it, so all are laid again.
                    if (round > 0) {
                        m_content = content;
                        m_masks = masks;
                    }
                    std::int32_t fewest = coalUnits(tiles);
                    for (std::int32_t p = 0; p < m_context.players; ++p) {
                        fewest = std::min(fewest, coalFloor(p, tiles, tendency));
                    }
                    const std::int32_t fits = std::max(tiles * fewest / coalUnits(tiles), least);
                    if (fewest * 100 >= coalUnits(tiles) * 98 || fits >= tiles) {
                        break;
                    }
                    tiles = fits;
                }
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
                    margin = 1; // two metals never touch
                    spot = search(player, walk + 5, 7, subject, fits, Spot{-foot / 2, 4});
                }
                if (!spot) {
                    return;
                }
                const std::int32_t level = m_content.under[cell(m_side, spot->x + foot / 2, spot->y)];
                std::vector<std::int32_t> mountain; // the massif's vertices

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
                        m_content.height[i] = byte(level);
                        m_content.pinned[i] = 1;
                        m_masks.stamped.values[i] = kBlocking;
                        mountain.push_back(static_cast<std::int32_t>(i));
                    }
                }
                joinRidges(std::move(mountain), barren);
                // Free, flat ground in front of the foot, ragged at the sides and drawn in towards the
                // front: a level rectangle would show on the slopes and in whatever grows round it.
                for (std::int32_t y = spot->y; y <= spot->y + kFootRoom + 1; ++y) {
                    const std::int32_t taper = std::max(0, y - spot->y - (kFootRoom - 2));
                    const auto reach = [&](std::int32_t end) {
                        const std::int32_t ragged = (m_shape.sample(end, y).toInt() - 128) * 3 / 128;
                        return std::clamp(2 + ragged - taper, -2, 2);
                    };
                    const std::int32_t west = spot->x - reach(spot->x);
                    const std::int32_t east = spot->x + foot + reach(spot->x + foot);
                    for (std::int32_t x = west; x <= east; ++x) {
                        if (x < 0 || x >= m_side || y >= m_side) {
                            continue;
                        }
                        const std::size_t i = cell(m_side, x, y);
                        // The last row may reach a barrier, which must stay whole.
                        if (m_masks.barrier.values[i] != kNoBarrier) {
                            continue;
                        }
                        if (y > spot->y || x < spot->x || x > spot->x + foot) {
                            // Earth, so that the floor of coal runs unbroken from the foot of the mountain.
                            m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Dirt);
                            m_content.under[i] = m_content.height[i] = byte(level);
                            m_content.pinned[i] = 1;
                            m_masks.bare.values[i] = 1;
                        }
                        if (y > spot->y) {
                            m_masks.stamped.values[i] = kFront;
                        }
                        m_masks.keepOpen.values[i] = 1;
                    }
                }
                m_fronts.push_back({player, iron ? 0 : 1, *spot, foot});
                fill(resource, ore, barren, spot->x - wider, spot->y - rows + 1, spot->x + foot + wider - 1,
                     spot->y - 1, spot->x + foot / 2, spot->y - 4, tiles, subject);
            }

            // A ridge a massif leans on is the same mountain, so the whole of it takes the massif's metal:
            // two metals that meet on soft ground would spread one along the other's outline.
            void joinRidges(std::vector<std::int32_t> mountain, TerrainKind metal) {
                std::vector<std::uint8_t> seen(m_content.kind.size(), 0);
                for (std::size_t next = 0; next < mountain.size(); ++next) {
                    const std::int32_t x = mountain[next] % m_side;
                    const std::int32_t y = mountain[next] / m_side;
                    for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, m_side - 1); ++ny) {
                        for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, m_side - 1); ++nx) {
                            const std::size_t i = cell(m_side, nx, ny);
                            if (m_masks.barrier.values[i] == kRock && seen[i] == 0) {
                                seen[i] = 1;
                                m_content.kind[i] = kindByte(metal);
                                mountain.push_back(static_cast<std::int32_t>(i));
                            }
                        }
                    }
                }
            }

            // Holds the outcrops laid from here on away from what already stands: one that fills the ground
            // up to a mine front takes on its straight edges, and one against coal crowds the floor.
            void keepOffStamps() {
                m_clearance.assign(m_content.kind.size(), kUnreached);
                for (std::size_t i = 0; i < m_clearance.size(); ++i) {
                    if (m_masks.stamped.values[i] != 0) {
                        m_clearance[i] = 0;
                    }
                }
                flood(
                    m_side, m_clearance,
                    [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                        return dx == 0 || dy == 0 ? 10 : 14;
                    },
                    [](std::int32_t, std::int32_t) {});
            }

        private:
            // Tenths of a tile from the nearest massif, mine front or coal; far where there is none.
            [[nodiscard]] std::int32_t clearance(std::int32_t x, std::int32_t y) const {
                const std::int32_t away = m_clearance.empty() ? kUnreached : m_clearance[cell(m_side, x, y)];
                return away == kUnreached ? 1000 : away;
            }

            struct Patch {
                std::vector<std::int32_t> vertices; // in the order they were taken, nearest first
                std::vector<std::int32_t> tiles;    // tiles whose four corners are taken, in that order
            };

            struct Laid {
                std::int32_t units = 0;          // of coal
                std::vector<std::int32_t> tiles; // that hold it
            };

            [[nodiscard]] bool inCore(std::int32_t x, std::int32_t y) const {
                const std::int32_t core = m_context.numbers.coreRadius;
                return std::ranges::any_of(m_plan.homes, [&](Point home) {
                    return distance(x - home.x / kSub, y - home.y / kSub) <= core;
                });
            }

            // Whether an outcrop may take the vertex: paintable, clear of other stamps and outside every
            // start core.
            [[nodiscard]] bool free(std::int32_t x, std::int32_t y) const {
                if (x < 2 || y < 2 || x > m_side - 3 || y > m_side - 3 || !paintable(x, y, false)) {
                    return false;
                }
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        if (m_masks.stamped.at(x + dx, y + dy) != 0) {
                            return false;
                        }
                    }
                }
                // An outcrop on the coal's earth would stand between the coal and its mountain, and stone
                // lies in grass, which needs room between it and that earth or a bank.
                if (maskWithin(m_masks.bare, x, y, kBareGap, 1) ||
                    maskWithin(m_masks.barrier, x, y, m_bankGap - 1, kWater) ||
                    clearance(x, y) < 22 + (m_shape.sample(x, y).toInt() - 128) * 28 / 128) {
                    return false;
                }
                return apart(x, y) && openSouth(x, y) && !inCore(x, y);
            }

            // Whether the mask holds `value` at a vertex up to `reach` rows and columns from (x, y).
            [[nodiscard]] static bool maskWithin(const VertexMask& mask, std::int32_t x, std::int32_t y,
                                                 std::int32_t reach, std::uint8_t value) {
                for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                    for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                        if (mask.contains(x + dx, y + dy) && mask.at(x + dx, y + dy) == value) {
                            return true;
                        }
                    }
                }
                return false;
            }

            // Whether no coal and no rock but stone lies within m_apart vertices, so that an outcrop
            // and another deposit never share a tile's rim.
            [[nodiscard]] bool apart(std::int32_t x, std::int32_t y) const {
                for (std::int32_t vy = std::max(y - m_apart, 0); vy <= std::min(y + m_apart, m_side - 1);
                     ++vy) {
                    for (std::int32_t vx = std::max(x - m_apart, 0); vx <= std::min(x + m_apart, m_side - 1);
                         ++vx) {
                        const std::uint8_t kind = m_content.kind[cell(m_side, vx, vy)];
                        if (m_masks.stamped.at(vx, vy) == kWalked || m_masks.barrier.at(vx, vy) == kRock ||
                            (isMount(kind) && kind != kindByte(TerrainKind::Stone))) {
                            return false;
                        }
                    }
                }
                return true;
            }

            // Stonemasons dig a stone tile from the tile south of it, so a mountain or water just south of
            // the vertex would shut the stone above for good.
            [[nodiscard]] bool openSouth(std::int32_t x, std::int32_t y) const {
                for (std::int32_t vy = y + 1; vy <= std::min(y + 3, m_side - 1); ++vy) {
                    for (std::int32_t vx = x - 1; vx <= x + 1; ++vx) {
                        if (m_masks.barrier.at(vx, vy) != kNoBarrier ||
                            m_masks.stamped.at(vx, vy) == kBlocking) {
                            return false;
                        }
                    }
                }
                return true;
            }

            // Walk in tenths of a tile from the player's fronts of one metal to the vertex.
            [[nodiscard]] std::int32_t mineWalk(std::int32_t player, std::int32_t metal,
                                                std::size_t i) const {
                const std::int32_t walk = m_fromMines[at(player)][at(metal)][i];
                return walk == kUnreached ? kFar : walk;
            }

            // Whether the player's coal may take the vertex. A mine front is open to it, but every other
            // stamp keeps a vertex off, and rock and water two, which leaves room for the ring of earth
            // round coal, and by patches farther, so that coal does not follow a foot at one distance.
            // The ground must be nearer the player's start on foot than anyone's, so that the
            // coal counts as theirs, and no nearer a mine than the map keeps its coal.
            [[nodiscard]] bool coalFree(std::int32_t player, std::int32_t x, std::int32_t y,
                                        const CoalTendency& tendency) const {
                if (x < 2 || y < 2 || x > m_side - 3 || y > m_side - 3 || !paintable(x, y, true)) {
                    return false;
                }
                const std::size_t i = cell(m_side, x, y);
                const std::int32_t own = m_fromStart[at(player)][i];
                const std::int32_t stop =
                    3 + (m_unevenGap ? std::clamp((m_ragged.sample(x, y).toInt() - 128) / 20, 0, 3) : 0);
                if (m_gap[i] < stop || own == kUnreached || own > kNearby * 10 ||
                    std::min(mineWalk(player, 0, i), mineWalk(player, 1, i)) < tendency.nearest * 10) {
                    return false;
                }
                for (std::int32_t dy = -1; dy <= 1; ++dy) {
                    for (std::int32_t dx = -1; dx <= 1; ++dx) {
                        const std::uint8_t stamp = m_masks.stamped.at(x + dx, y + dy);
                        if (stamp != 0 && stamp != kFront) {
                            return false;
                        }
                    }
                }
                for (std::int32_t p = 0; p < m_context.players; ++p) {
                    const std::int32_t other = m_fromStart[at(p)][i];
                    if (p != player && other != kUnreached && own + 20 > other) {
                        return false;
                    }
                }
                return !inCore(x, y);
            }

            // Walking cost in tenths of a tile from `seeds` over the vertices no barrier or mountain closes,
            // up to `cap`; kUnreached beyond it.
            [[nodiscard]] std::vector<std::int32_t> walkFrom(const std::vector<std::size_t>& seeds,
                                                             std::int32_t cap) const {
                std::vector<std::int32_t> cost(m_content.kind.size(), kUnreached);
                for (const std::size_t seed : seeds) {
                    cost[seed] = 0;
                }
                flood(
                    m_side, cost,
                    [&](std::int32_t from, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                        if (cost[at(from)] >= cap || m_masks.barrier.values[at(to)] != kNoBarrier ||
                            m_masks.stamped.values[at(to)] == kBlocking) {
                            return -1;
                        }
                        return dx == 0 || dy == 0 ? 10 : 14;
                    },
                    [](std::int32_t, std::int32_t) {});
                return cost;
            }

            // What the coal reads of the ground, which the mountains have settled: walks from every start
            // and from each player's mine fronts, and the distance to rock and water.
            void measureGround() {
                m_fromStart.clear();
                m_fromMines.clear();
                for (std::int32_t p = 0; p < m_context.players; ++p) {
                    const Point home = m_plan.homes[at(p)];
                    m_fromStart.push_back(
                        walkFrom({cell(m_side, home.x / kSub, home.y / kSub)}, (kNearby + 4) * 10));
                    std::array<std::vector<std::size_t>, 2> fronts;
                    for (const Front& front : m_fronts) {
                        if (front.player != p) {
                            continue;
                        }
                        for (std::int32_t x = front.spot.x; x <= front.spot.x + front.foot; ++x) {
                            fronts[at(front.metal)].push_back(cell(m_side, x, front.spot.y + 1));
                        }
                    }
                    const std::int32_t cap = kNearby * 10;
                    m_fromMines.push_back({walkFrom(fronts[0], cap), walkFrom(fronts[1], cap)});
                }

                m_gap.assign(m_content.kind.size(), kUnreached);
                m_rock.assign(m_content.kind.size(), kUnreached);
                for (std::size_t i = 0; i < m_gap.size(); ++i) {
                    if (m_masks.barrier.values[i] != kNoBarrier || isMount(m_content.kind[i])) {
                        m_gap[i] = m_rock[i] = 0;
                    }
                }
                flood(
                    m_side, m_gap, [](std::int32_t, std::int32_t, std::int32_t, std::int32_t) { return 1; },
                    [](std::int32_t, std::int32_t) {});
                flood(
                    m_side, m_rock,
                    [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                        return dx == 0 || dy == 0 ? 10 : 14;
                    },
                    [](std::int32_t, std::int32_t) {});
                // A map without rock or water has no ground near any.
                std::ranges::replace(m_gap, kUnreached, kFar);
                std::ranges::replace(m_rock, kUnreached, kFar);
            }

            // What `tiles` tiles of coal hold, as a field's stages add up.
            [[nodiscard]] static std::int32_t coalUnits(std::int32_t tiles) {
                std::int32_t units = 0;
                for (std::size_t i = 0; i < at(tiles); ++i) {
                    units += 1 + static_cast<std::int32_t>(
                                     std::ranges::count_if(kCoalShares, [&](std::size_t share) {
                                         return i * 100 >= at(tiles) * share;
                                     }));
                }
                return units;
            }

            // Lays the player's coal, what `tiles` tiles of it hold, in as many fields as the map draws,
            // more where the room is short. Returns what was laid, in units of coal.
            std::int32_t coalFloor(std::int32_t player, std::int32_t tiles, const CoalTendency& tendency) {
                const std::int32_t reach = tendency.reach * 10;
                const std::int32_t least = m_context.numbers.coal.minField;
                const std::int32_t quota = coalUnits(tiles);
                const Content content = m_content;
                const Masks masks = m_masks;
                const auto lay = [&](std::int32_t parts) {
                    std::array<bool, 2> served{};
                    std::int32_t laid = 0;
                    for (std::int32_t field = 0; field < kMaxFields; ++field) {
                        const std::int32_t left = (quota - laid) * tiles / quota;
                        if (left < least) {
                            break;
                        }
                        const std::int32_t want =
                            field < parts - 1 ? std::min(tiles * tendency.share[at(field)] / 100, left)
                                              : left;
                        const std::int32_t subject = player * 64 + 1 + field;
                        core::RandomStream draw = m_context.random(Pass::Scenes, subject);
                        const Patch room = fieldRoom(player, want, served, tendency, draw);
                        if (room.tiles.size() < at(least)) {
                            break;
                        }
                        const Laid coal = layCoal(player, room, want, tendency, draw);
                        laid += coal.units;
                        for (const std::int32_t tile : coal.tiles) {
                            const std::size_t i = cell(m_side, tile % m_context.size, tile / m_context.size);
                            for (std::int32_t metal = 0; metal < 2; ++metal) {
                                served[at(metal)] = served[at(metal)] || mineWalk(player, metal, i) <= reach;
                            }
                        }
                    }
                    return laid;
                };
                const auto enough = [&](std::int32_t laid) { return laid * 100 >= quota * 98; };
                const auto again = [&](std::int32_t parts) {
                    m_content = content;
                    m_masks = masks;
                    return lay(parts);
                };
                std::int32_t laid = lay(tendency.parts);
                // Where a further field found no room, the first takes it all.
                if (tendency.parts > 1 && !enough(laid)) {
                    laid = again(1);
                }
                // A cramped start gives up the uneven gap to rock and water rather than its coal.
                if (!enough(laid)) {
                    m_unevenGap = false;
                    laid = again(tendency.parts);
                    if (tendency.parts > 1 && !enough(laid)) {
                        laid = again(1);
                    }
                    m_unevenGap = true;
                }
                return laid;
            }

            // Whether the vertex lies on the far side of the start from the player's nearer mine, from 0
            // for the same side to a penalty in tenths of a tile: coal there is hauled through the town.
            [[nodiscard]] std::int32_t acrossTown(std::int32_t player, std::int32_t x, std::int32_t y) const {
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;
                const std::size_t i = cell(m_side, x, y);
                const std::int32_t metal = mineWalk(player, 0, i) <= mineWalk(player, 1, i) ? 0 : 1;
                const std::int32_t length = distance(x - hx, y - hy);
                for (const Front& front : m_fronts) {
                    if (front.player != player || front.metal != metal) {
                        continue;
                    }
                    const std::int32_t mx = front.spot.x + front.foot / 2 - hx;
                    const std::int32_t my = front.spot.y - hy;
                    const std::int32_t scale = std::max(length * distance(mx, my), 1);
                    const std::int32_t cosine = ((x - hx) * mx + (y - hy) * my) * 100 / scale;
                    return std::clamp(30 - cosine, 0, 130);
                }
                return 0;
            }

            // The room for one field of coal of `tiles` tiles, grown from the best seed within the map's
            // reach of a mine: about as far off as the map draws, first of a metal that has no coal yet,
            // on the mines' side of the town, along rock. Empty where no seed is left.
            [[nodiscard]] Patch fieldRoom(std::int32_t player, std::int32_t tiles,
                                          const std::array<bool, 2>& served, const CoalTendency& tendency,
                                          core::RandomStream& random) const {
                const std::int32_t reach = tendency.reach * 10;
                const std::int32_t hx = m_plan.homes[at(player)].x / kSub;
                const std::int32_t hy = m_plan.homes[at(player)].y / kSub;
                std::vector<std::pair<std::int32_t, std::int32_t>> seeds; // penalty, vertex
                for (std::int32_t y = std::max(hy - kNearby, 0); y <= std::min(hy + kNearby, m_side - 1);
                     ++y) {
                    for (std::int32_t x = std::max(hx - kNearby, 0); x <= std::min(hx + kNearby, m_side - 1);
                         ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        const std::int32_t iron = mineWalk(player, 0, i);
                        const std::int32_t gold = mineWalk(player, 1, i);
                        const std::int32_t near = std::min(iron, gold);
                        // A mine is built a step or two off its front, so a seed keeps inside the reach.
                        if (near > reach - 20 || !coalFree(player, x, y, tendency)) {
                            continue;
                        }
                        std::int32_t wanted = kFar; // walk to a metal that has no coal yet
                        for (std::int32_t metal = 0; metal < 2; ++metal) {
                            if (!served[at(metal)]) {
                                wanted = std::min(wanted, metal == 0 ? iron : gold);
                            }
                        }
                        const bool abroad = m_plan.regionOf[i] != player;
                        const std::int32_t penalty =
                            (wanted <= reach ? 0 : 10000) + std::abs(near - tendency.target * 10) +
                            std::min(std::max(iron, gold), 2 * reach) / 4 +
                            std::clamp(m_rock[i] - 50, 0, 100) + acrossTown(player, x, y) +
                            (abroad ? 100 : 0) + distance(x - hx, y - hy) + random.below(40);
                        seeds.emplace_back(penalty, static_cast<std::int32_t>(i));
                    }
                }
                std::ranges::sort(seeds);

                // Coal takes its shape inside the room found for it, so it needs some to spare.
                const std::int32_t spare = tiles * 4 / 3;
                const std::int32_t belt = random.between(1, 3);
                const std::int32_t width = random.between(8, 11);
                std::vector<std::int32_t> tried;
                Patch best;
                for (const auto& [penalty, seed] : seeds) {
                    if (std::ssize(tried) >= kSeedsTried || best.tiles.size() >= at(spare)) {
                        break;
                    }
                    const bool close = std::ranges::any_of(tried, [&](std::int32_t other) {
                        return std::abs(other % m_side - seed % m_side) < 6 &&
                               std::abs(other / m_side - seed / m_side) < 6;
                    });
                    if (close) {
                        continue;
                    }
                    tried.push_back(seed);
                    Patch grown = growCoal(player, seed, spare, belt, width, tendency);
                    if (grown.tiles.size() > best.tiles.size()) {
                        best = std::move(grown);
                    }
                }
                return best;
            }
            // A field round the seed, held within `belt` and `width` vertices of the rock but not drawn to
            // it, so that it lies on one side of a mountain rather than following its foot round. It frays
            // with the distance from the seed.
            [[nodiscard]] Patch growCoal(std::int32_t player, std::int32_t seed, std::int32_t tiles,
                                         std::int32_t belt, std::int32_t width,
                                         const CoalTendency& tendency) const {
                const std::int32_t sx = seed % m_side;
                const std::int32_t sy = seed / m_side;
                const core::ValueNoise fray = m_context.noise(Pass::Scenes, 0, 6);
                const auto price = [&](std::int32_t x, std::int32_t y) {
                    const std::size_t i = cell(m_side, x, y);
                    const std::int32_t off = std::max(m_rock[i] - 20 - (belt + width) * 10, 0);
                    const std::int32_t from = distance((x - sx) * 16, (y - sy) * 16);
                    const bool abroad = m_plan.regionOf[i] != player;
                    return from + std::min(off, 80) * 2 +
                           (fray.sample(x, y).toInt() - 128) * (32 + std::min(from / 3, 96)) / 128 +
                           (abroad ? 24 : 0);
                };
                return grow(
                    seed, tiles,
                    [&](std::int32_t x, std::int32_t y) { return coalFree(player, x, y, tendency); }, price);
            }

            [[nodiscard]] Patch growStone(std::int32_t player, std::int32_t seed, std::int32_t tiles,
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
                    // The stray from vertex to vertex keeps an outline ragged where the room beside it ends
                    // in a straight line, which whole tiles of rock would copy as a ruled edge.
                    return distance(along, across) + (m_shape.sample(x, y).toInt() - 128) * 56 / 128 +
                           random.signedRange(kStoneRagged) + (abroad ? 24 : 0) +
                           std::max(0, 90 - clearance(x, y)) / 2;
                };
                return grow(
                    seed, tiles, [&](std::int32_t x, std::int32_t y) { return stoneFree(player, x, y); },
                    price);
            }

            // Whether the player's outcrop may take the vertex.
            [[nodiscard]] bool stoneFree(std::int32_t player, std::int32_t x, std::int32_t y) const {
                const Point home = m_plan.homes[at(player)];
                return free(x, y) && distance(x - home.x / kSub, y - home.y / kSub) < kNearby - 1;
            }

            // Takes the vertices `admits` allows from `seed` outwards, the lowest `price` first, until they
            // hold `tiles` whole tiles or none is left.
            template <typename Admits, typename Price>
            [[nodiscard]] Patch grow(std::int32_t seed, std::int32_t tiles, const Admits& admits,
                                     const Price& price) const {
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
                        if (state[next] == 0 && admits(x + dx, y + dy)) {
                            state[next] = 1;
                            open.emplace(price(x + dx, y + dy), static_cast<std::int32_t>(next));
                        }
                    }
                }
                return patch;
            }

            using Tiles = std::set<std::int32_t>; // ordered, so that draws over them repeat

            // Tiles of an outline in one straight line, all with the ground on the same side.
            struct Run {
                std::int32_t x = 0; // the first tile
                std::int32_t y = 0;
                std::int32_t dx = 0; // towards the ground
                std::int32_t dy = 0;
                std::int32_t length = 0;
            };

            [[nodiscard]] bool holds(const Tiles& tiles, std::int32_t x, std::int32_t y) const {
                return x >= 0 && y >= 0 && x < m_context.size && y < m_context.size &&
                       tiles.contains(y * m_context.size + x);
            }

            [[nodiscard]] std::set<std::int32_t> cornersOf(const Tiles& tiles) const {
                std::set<std::int32_t> vertices;
                for (const std::int32_t tile : tiles) {
                    const std::int32_t x = tile % m_context.size;
                    const std::int32_t y = tile / m_context.size;
                    for (std::int32_t vy = y; vy <= y + 1; ++vy) {
                        for (std::int32_t vx = x; vx <= x + 1; ++vx) {
                            vertices.insert(static_cast<std::int32_t>(cell(m_side, vx, vy)));
                        }
                    }
                }
                return vertices;
            }

            // Every tile that is rock all over once the corners of `tiles` are: each of them needs stone.
            [[nodiscard]] Tiles closed(const Tiles& tiles) const {
                const std::set<std::int32_t> vertices = cornersOf(tiles);
                Tiles all;
                for (const std::int32_t vertex : vertices) {
                    if (vertex % m_side < m_context.size && vertices.contains(vertex + 1) &&
                        vertices.contains(vertex + m_side) && vertices.contains(vertex + m_side + 1)) {
                        all.insert(vertex / m_side * m_context.size + vertex % m_side);
                    }
                }
                return all;
            }

            // The runs of the outline longer than kLongestRun.
            [[nodiscard]] std::vector<Run> longRuns(const Tiles& tiles) const {
                std::vector<Run> runs;
                for (const auto& [dx, dy] :
                     {std::pair{0, -1}, std::pair{0, 1}, std::pair{-1, 0}, std::pair{1, 0}}) {
                    const std::int32_t ax = dy != 0 ? 1 : 0;
                    const std::int32_t ay = 1 - ax;
                    const auto edge = [&](std::int32_t x, std::int32_t y) {
                        return holds(tiles, x, y) && !holds(tiles, x + dx, y + dy);
                    };
                    for (const std::int32_t tile : tiles) {
                        const std::int32_t x = tile % m_context.size;
                        const std::int32_t y = tile / m_context.size;
                        if (!edge(x, y) || edge(x - ax, y - ay)) {
                            continue;
                        }
                        std::int32_t length = 1;
                        while (edge(x + length * ax, y + length * ay)) {
                            ++length;
                        }
                        if (length > kLongestRun) {
                            runs.push_back({x, y, dx, dy, length});
                        }
                    }
                }
                return runs;
            }

            // Tiles by which the lines of the outline are too long, 0 when it is broken up.
            [[nodiscard]] std::int32_t straightness(const Tiles& tiles) const {
                std::int32_t over = 0;
                for (const Run& run : longRuns(tiles)) {
                    over += run.length - kLongestRun;
                }
                return over;
            }

            // The most tiles of `tiles` that join along their sides.
            [[nodiscard]] Tiles largestPiece(const Tiles& tiles) const {
                Tiles largest;
                Tiles seen;
                for (const std::int32_t first : tiles) {
                    if (!seen.insert(first).second) {
                        continue;
                    }
                    Tiles piece{first};
                    std::vector<std::int32_t> open{first};
                    while (!open.empty()) {
                        const std::int32_t x = open.back() % m_context.size;
                        const std::int32_t y = open.back() / m_context.size;
                        open.pop_back();
                        for (const auto& [dx, dy] :
                             {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                            const std::int32_t next = (y + dy) * m_context.size + x + dx;
                            if (holds(tiles, x + dx, y + dy) && seen.insert(next).second) {
                                piece.insert(next);
                                open.push_back(next);
                            }
                        }
                    }
                    if (piece.size() > largest.size()) {
                        largest = std::move(piece);
                    }
                }
                return largest;
            }

            // Breaks the straight lines of an outcrop's outline by pushing single tiles out of them or
            // notching them, and holds its size at `wanted` tiles as far as the room allows. A straight
            // edge of whole tiles of rock reads as a square cut out of the ground.
            [[nodiscard]] std::vector<std::int32_t> shapeStone(std::int32_t player,
                                                               const std::vector<std::int32_t>& patch,
                                                               std::int32_t wanted,
                                                               core::RandomStream& random) const {
                const std::int32_t size = m_context.size;
                Tiles stone = closed(Tiles(patch.begin(), patch.end()));
                const auto start = static_cast<std::int32_t>(stone.size());
                // How far the outline is from broken up, then how far the outcrop is from its size.
                const auto score = [&](const Tiles& tiles) {
                    return std::pair{straightness(tiles),
                                     std::abs(static_cast<std::int32_t>(tiles.size()) - wanted)};
                };
                for (;;) {
                    auto best = score(stone);
                    Tiles next;
                    std::int32_t ties = 0;
                    const auto offer = [&](Tiles tiles) {
                        const auto value = score(tiles);
                        if (value < best) {
                            best = value;
                            ties = 1;
                            next = std::move(tiles);
                        } else if (ties > 0 && value == best && random.below(++ties) == 0) {
                            next = std::move(tiles);
                        }
                    };
                    const std::set<std::int32_t> taken = cornersOf(stone);
                    const auto bump = [&](std::int32_t x, std::int32_t y) {
                        if (x < 0 || y < 0 || x >= size || y >= size || holds(stone, x, y)) {
                            return;
                        }
                        Tiles grown = stone;
                        grown.insert(y * size + x);
                        grown = closed(grown);
                        const bool room = std::ranges::all_of(cornersOf(grown), [&](std::int32_t vertex) {
                            return taken.contains(vertex) ||
                                   stoneFree(player, vertex % m_side, vertex / m_side);
                        });
                        if (room) {
                            offer(std::move(grown));
                        }
                    };
                    const auto notch = [&](std::int32_t x, std::int32_t y) {
                        Tiles rest = stone;
                        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
                            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                                if (holds(stone, tx, ty)) {
                                    rest.erase(ty * size + tx);
                                }
                            }
                        }
                        // A neck one tile wide can only be cut off, and the rest grows back elsewhere.
                        rest = largestPiece(closed(rest));
                        if (static_cast<std::int32_t>(rest.size()) >= wanted * 4 / 5) {
                            offer(std::move(rest));
                        }
                    };

                    for (const Run& run : longRuns(stone)) {
                        const std::int32_t ax = run.dy != 0 ? 1 : 0;
                        for (std::int32_t k = 0; k < run.length; ++k) {
                            const std::int32_t x = run.x + k * ax;
                            const std::int32_t y = run.y + k * (1 - ax);
                            bump(x + run.dx, y + run.dy);
                            if (k > 0) {
                                // The vertex this tile and the one before it share on the outline.
                                notch(x + (run.dx > 0 ? 1 : 0), y + (run.dy > 0 ? 1 : 0));
                            }
                        }
                    }
                    // Where no line can be broken, only the size is left to set right.
                    const auto count = static_cast<std::int32_t>(stone.size());
                    if (ties == 0 && count < wanted) {
                        for (const std::int32_t tile : stone) {
                            bump(tile % size + 1, tile / size);
                            bump(tile % size - 1, tile / size);
                            bump(tile % size, tile / size + 1);
                            bump(tile % size, tile / size - 1);
                        }
                    } else if (ties == 0 && count > wanted) {
                        for (const std::int32_t vertex : taken) {
                            notch(vertex % m_side, vertex / m_side);
                        }
                    }
                    if (ties == 0) {
                        break;
                    }
                    stone = std::move(next);
                }
                // A start is held to nearly its full stone, which comes before the shape of the outline.
                if (static_cast<std::int32_t>(stone.size()) < std::min(wanted, start) * 19 / 20) {
                    return patch;
                }
                return {stone.begin(), stone.end()};
            }

            // Only the corners of tiles that hold stone turn to rock. Digging uncovers ground at the corners
            // of spent tiles alone, so a rock vertex beside them would never clear and would keep the
            // tiles round it closed to stonemasons.
            void layStone(const std::vector<std::int32_t>& tiles, core::RandomStream& random) {
                // Every outcrop holds the same share of each stage, mixed all through: the pictures of the
                // stages differ in brightness, so tiles of one stage lying together show as square steps.
                const std::size_t count = tiles.size();
                std::vector<std::int32_t> stages;
                for (std::int32_t stage = 1; stage <= 4; ++stage) {
                    const std::size_t share = at(m_context.numbers.stone.stageShares[at(stage - 1)]);
                    stages.insert(stages.end(), (count * share + 50) / 100, stage);
                }
                stages.resize(count, 5);
                for (std::size_t i = count; i > 1; --i) {
                    std::swap(stages[i - 1], stages[at(random.below(static_cast<std::int32_t>(i)))]);
                }
                for (std::size_t i = 0; i < count; ++i) {
                    const std::int32_t tile = tiles[i];
                    setDeposit(tile, DepositResource::Stone, stages[i]);
                    const std::int32_t x = tile % m_context.size;
                    const std::int32_t y = tile / m_context.size;
                    for (std::int32_t vy = y; vy <= y + 1; ++vy) {
                        for (std::int32_t vx = x; vx <= x + 1; ++vx) {
                            const std::size_t v = cell(m_side, vx, vy);
                            m_content.kind[v] = kindByte(TerrainKind::Stone);
                            m_content.height[v] = byte(m_content.under[v] + 4);
                            m_masks.stamped.values[v] = kBlocking;
                        }
                    }
                }
            }

            // The quarter turn that lays the lumps of a coal tile of `stage` over its corners in `corners`,
            // bits clockwise from the top left; none where no picture fits them.
            [[nodiscard]] static std::optional<std::uint8_t>
            coalTurn(std::uint32_t corners, std::int32_t stage, core::RandomStream& random) {
                if (corners == 0 || corners == 15 || stage > 3) {
                    return std::nullopt;
                }
                // The first pictures show one corner of coal, two neighbouring ones and all but one. A thin
                // tile takes some of its corners.
                constexpr std::array<std::uint32_t, 3> kShapes{0b0010, 0b0011, 0b0111};
                std::vector<std::uint8_t> turns;
                const std::uint32_t shape = kShapes[at(stage - 1)];
                for (std::uint8_t turn = 0; turn < 4; ++turn) {
                    const std::uint32_t turned = ((shape << turn) | (shape >> (4 - turn))) & 15U;
                    if ((turned & corners) == turned) {
                        turns.push_back(turn);
                    }
                }
                if (turns.empty()) {
                    return std::nullopt;
                }
                return turns[at(random.below(static_cast<std::int32_t>(turns.size())))];
            }

            // Lays a field holding what `tiles` tiles of coal hold, as a person paints it: a lobed body
            // that fades out one stage at a time, its edge tiles showing lumps only towards it, thin spots
            // inside, stray lumps beside it, all on bare earth that reaches well past the coal. Returns the
            // tiles that hold coal and their sum, short of the field's share where the room is.
            Laid layCoal(std::int32_t player, const Patch& patch, std::int32_t tiles,
                         const CoalTendency& tendency, core::RandomStream& random) {
                const std::int32_t size = m_context.size;
                const std::int32_t target = coalUnits(tiles);
                const std::int32_t strays = target * kStrayPercent / 100;

                std::vector<std::uint8_t> room(m_content.kind.size(), 0);
                for (const std::int32_t vertex : patch.vertices) {
                    room[at(vertex)] = 1;
                }
                const std::vector<std::int32_t> depth = depths(m_side, room);
                const core::ValueNoise lobes = m_context.noise(Pass::Homes, 1, 9);
                const core::ValueNoise thin = m_context.noise(Pass::Homes, 2, 5);

                // The body grows through the room from its seed. Lobes shape its outline, and it holds back
                // from the edge of the room, which is straight where something bounds it.
                const auto count = static_cast<std::int32_t>(patch.vertices.size());
                std::vector<std::int32_t> price(m_content.kind.size(), 0);
                for (std::int32_t i = 0; i < count; ++i) {
                    const std::int32_t vertex = patch.vertices[at(i)];
                    const std::int32_t x = vertex % m_side;
                    const std::int32_t y = vertex / m_side;
                    price[at(vertex)] = i * 500 / count + (lobes.sample(x, y).toInt() - 128) * 2 +
                                        (m_shape.sample(x, y).toInt() - 128) +
                                        std::max(0, 3 - depth[at(vertex)]) * 60;
                }

                std::vector<std::uint8_t> corners(at(size) * at(size), 0); // of coal, per tile
                std::vector<std::uint8_t> stage(corners.size(), 0);
                std::vector<std::uint8_t> most(corners.size(), 0); // the stage a tile may reach; 0 undrawn
                std::vector<std::int32_t> body;                    // vertices
                std::vector<std::int32_t> laid;                    // tiles
                std::int32_t units = 0;
                using Entry = std::pair<std::int32_t, std::int32_t>;
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                open.emplace(0, patch.vertices.front());
                room[at(patch.vertices.front())] = 2; // queued
                const auto around = [size](std::size_t t, const auto& visit) {
                    const std::int32_t x = static_cast<std::int32_t>(t) % size;
                    const std::int32_t y = static_cast<std::int32_t>(t) / size;
                    for (std::int32_t ny = std::max(y - 1, 0); ny <= std::min(y + 1, size - 1); ++ny) {
                        for (std::int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, size - 1); ++nx) {
                            if ((nx != x) != (ny != y)) {
                                visit(cell(size, nx, ny));
                            }
                        }
                    }
                };
                // A tile is at most one stage above its thinnest neighbour: a full tile beside a faint one
                // shows the grid as a black square. The second stage may lie on the field's very edge, or
                // the whole of it reads pale. Stages only rise as the body grows, so raising a tile may let
                // its neighbours rise in turn.
                std::vector<std::size_t> pending;
                const auto settle = [&] {
                    while (!pending.empty()) {
                        const std::size_t t = pending.back();
                        pending.pop_back();
                        std::int32_t low = 4;
                        around(t, [&](std::size_t n) { low = std::min<std::int32_t>(low, stage[n]); });
                        const std::int32_t may = std::min(
                            {std::popcount(corners[t]), std::int32_t{most[t]}, std::max(low + 1, 2)});
                        if (may <= stage[t]) {
                            continue;
                        }
                        units += may - stage[t];
                        stage[t] = static_cast<std::uint8_t>(may);
                        around(t, [&](std::size_t n) { pending.push_back(n); });
                    }
                };
                // A player's coal is also held to a number of tiles, which a body of few thin spots misses
                // although it holds its share. It grows on, and is thinned to its share below.
                const auto leastTiles = at(tiles * kSpreadPercent / 100);
                while (!open.empty() && (units < target - strays || laid.size() < leastTiles)) {
                    const std::int32_t vertex = open.top().second;
                    open.pop();
                    body.push_back(vertex);
                    const std::int32_t x = vertex % m_side;
                    const std::int32_t y = vertex / m_side;
                    for (std::int32_t k = 0; k < 4; ++k) {
                        // The vertex as each corner of the tiles round it, clockwise from the top left.
                        const std::int32_t tx = x - (k == 1 || k == 2 ? 1 : 0);
                        const std::int32_t ty = y - (k >= 2 ? 1 : 0);
                        const std::size_t t = cell(size, tx, ty);
                        if (most[t] == 0) {
                            const std::int32_t draw = thin.sample(tx, ty).toInt();
                            most[t] = draw < 40 ? 1 : (draw < 54 ? 2 : (draw < 72 ? 3 : 4));
                            laid.push_back(static_cast<std::int32_t>(t));
                        }
                        corners[t] = static_cast<std::uint8_t>(corners[t] | (1U << k));
                        pending.push_back(t);
                    }
                    settle();
                    for (const auto& [dx, dy] :
                         {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                        const std::size_t next = cell(m_side, x + dx, y + dy);
                        if (room[next] == 1) {
                            room[next] = 2;
                            open.emplace(price[next], static_cast<std::int32_t>(next));
                        }
                    }
                }

                // Stray lumps a few tiles off the body, each on its own.
                std::int32_t strayed = 0;
                for (std::int32_t draw = 0; draw < 40 * strays && strayed < strays && units < target;
                     ++draw) {
                    const std::int32_t from = body[at(random.below(static_cast<std::int32_t>(body.size())))];
                    const std::int32_t x = from % m_side + random.signedRange(6);
                    const std::int32_t y = from / m_side + random.signedRange(6);
                    bool fits = coalFree(player, x, y, tendency) && coalFree(player, x + 1, y, tendency) &&
                                coalFree(player, x, y + 1, tendency) &&
                                coalFree(player, x + 1, y + 1, tendency);
                    for (std::int32_t dy = -1; fits && dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            fits = fits && stage[cell(size, x + dx, y + dy)] == 0;
                        }
                    }
                    if (fits) {
                        const std::size_t t = cell(size, x, y);
                        stage[t] = 1;
                        laid.push_back(static_cast<std::int32_t>(t));
                        ++units;
                        ++strayed;
                    }
                }

                // Every field holds exactly its share: the difference goes into or out of tiles of the body.
                const auto adjust = [&](std::int32_t step, const auto& may) {
                    std::vector<std::int32_t> tilesLeft;
                    std::ranges::copy_if(laid, std::back_inserter(tilesLeft),
                                         [&](std::int32_t t) { return may(at(t)); });
                    while (units != target && !tilesLeft.empty()) {
                        const std::size_t pick =
                            at(random.below(static_cast<std::int32_t>(tilesLeft.size())));
                        const std::size_t t = at(tilesLeft[pick]);
                        bool fades = true;
                        around(t, [&](std::size_t n) {
                            const std::int32_t next = stage[t] + step;
                            fades = fades && (std::abs(next - stage[n]) <= 1 ||
                                              std::max<std::int32_t>(next, stage[n]) <= 2);
                        });
                        if (fades) {
                            stage[t] = static_cast<std::uint8_t>(stage[t] + step);
                            units += step;
                        }
                        tilesLeft[pick] = tilesLeft.back();
                        tilesLeft.pop_back();
                    }
                };
                // Each round may free more tiles for the next. The full stage is the last resort, where a
                // field has no other room for its share.
                const auto repeat = [&](std::int32_t step, const auto& may) {
                    for (std::int32_t before = units - step; units != target && units != before;) {
                        before = units;
                        adjust(step, may);
                    }
                };
                if (units > target) {
                    repeat(-1, [&](std::size_t t) { return stage[t] >= 2; });
                } else {
                    repeat(1, [&](std::size_t t) { return stage[t] != 0 && stage[t] < 4; });
                    repeat(1, [&](std::size_t t) { return corners[t] == 15 && stage[t] == 4; });
                }

                for (const std::int32_t tile : laid) {
                    const std::size_t t = at(tile);
                    setDeposit(tile, DepositResource::Coal, stage[t]);
                    if (const auto turn = coalTurn(corners[t], stage[t], random)) {
                        m_content.turn[t] = static_cast<std::uint8_t>(*turn + 1);
                    }
                }
                bareEarth(laid);
                return {units, std::move(laid)};
            }

            // The earth a field lies on. Every tile round a coal tile is earth at all its corners, so that
            // coal never touches grass or a mountain; past that the earth spreads in bays and tongues of its
            // own.
            void bareEarth(const std::vector<std::int32_t>& coal) {
                const std::int32_t size = m_context.size;
                std::vector<std::int32_t> away(m_content.kind.size(), kUnreached); // tenths of a tile
                for (const std::int32_t tile : coal) {
                    const std::int32_t x = tile % size;
                    const std::int32_t y = tile / size;
                    for (std::int32_t vy = y; vy <= y + 1; ++vy) {
                        for (std::int32_t vx = x; vx <= x + 1; ++vx) {
                            away[cell(m_side, vx, vy)] = 0;
                            m_masks.stamped.at(vx, vy) = kWalked;
                        }
                    }
                }
                flood(
                    m_side, away,
                    [&](std::int32_t from, std::int32_t, std::int32_t dx, std::int32_t dy) {
                        // The earth never reaches this far from coal.
                        return away[at(from)] >= 60 ? -1 : (dx == 0 || dy == 0 ? 10 : 14);
                    },
                    [](std::int32_t, std::int32_t) {});

                const core::ValueNoise spread = m_context.noise(Pass::Homes, 3, 11);
                const std::int32_t core = m_context.numbers.coreRadius;
                const auto earth = [&](std::int32_t x, std::int32_t y) {
                    const std::size_t i = cell(m_side, x, y);
                    const std::uint8_t kind = m_content.kind[i];
                    if (isMount(kind) || kind == kindByte(TerrainKind::Water)) {
                        return;
                    }
                    if (kind == kindByte(TerrainKind::Grass)) {
                        m_content.kind[i] = m_content.ground[i] = kindByte(TerrainKind::Dirt);
                    }
                    m_masks.bare.values[i] = 1;
                };
                for (const std::int32_t tile : coal) {
                    const std::int32_t x = tile % size;
                    const std::int32_t y = tile / size;
                    for (std::int32_t vy = y - 1; vy <= y + 2; ++vy) {
                        for (std::int32_t vx = x - 1; vx <= x + 2; ++vx) {
                            earth(vx, vy);
                        }
                    }
                }
                for (std::int32_t y = 0; y < m_side; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        const std::int32_t reach =
                            10 + std::clamp((spread.sample(x, y).toInt() - 110) * 2 / 5, 0, 35) +
                            (m_shape.sample(x, y).toInt() - 128) * 14 / 128;
                        const bool town = std::ranges::any_of(m_plan.homes, [&](Point home) {
                            return distance(x - home.x / kSub, y - home.y / kSub) <= core;
                        });
                        const std::int32_t off = away[cell(m_side, x, y)];
                        if (!town && off != kUnreached && off <= reach) {
                            earth(x, y);
                        }
                    }
                }

                // Ore rock close by stands on the same floor: a strip of grass between the two would cut the
                // coal off from its mountain.
                for (std::int32_t y = 0; y < m_side; ++y) {
                    for (std::int32_t x = 0; x < m_side; ++x) {
                        if (away[cell(m_side, x, y)] != 0) {
                            continue;
                        }
                        for (std::int32_t dy = -kBeltRock; dy <= kBeltRock; ++dy) {
                            for (std::int32_t dx = -kBeltRock; dx <= kBeltRock; ++dx) {
                                const std::int32_t rx = x + dx;
                                const std::int32_t ry = y + dy;
                                if (dx * dx + dy * dy > kBeltRock * kBeltRock || rx < 0 || ry < 0 ||
                                    rx >= m_side || ry >= m_side) {
                                    continue;
                                }
                                const std::uint8_t kind = m_content.kind[cell(m_side, rx, ry)];
                                if (!isMount(kind) || kind == kindByte(TerrainKind::Stone)) {
                                    continue;
                                }
                                const std::int32_t steps = std::max(std::abs(dx), std::abs(dy));
                                for (std::int32_t k = 1; k < steps; ++k) {
                                    // Rounded to the nearest vertex of the straight line.
                                    earth(x + (2 * dx * k + (dx < 0 ? -steps : steps)) / (2 * steps),
                                          y + (2 * dy * k + (dy < 0 ? -steps : steps)) / (2 * steps));
                                }
                            }
                        }
                    }
                }

                // A coal vertex has coal on all four tiles round it; the pictures of the coal draw the rest.
                for (const std::int32_t tile : coal) {
                    const std::int32_t x = tile % size + 1;
                    const std::int32_t y = tile / size + 1;
                    const auto holds = [&](std::int32_t tx, std::int32_t ty) {
                        const auto deposit = sim::decodeDeposit(m_content.deposit[cell(size, tx, ty)]);
                        return deposit && deposit->resource == DepositResource::Coal;
                    };
                    if (holds(x - 1, y - 1) && holds(x, y - 1) && holds(x - 1, y) && holds(x, y)) {
                        m_content.kind[cell(m_side, x, y)] = kindByte(TerrainKind::Coal);
                        m_content.ground[cell(m_side, x, y)] = kindByte(TerrainKind::Dirt);
                    }
                }
            }
            void setDeposit(std::int32_t tile, DepositResource resource, std::int32_t stage) {
                m_content.deposit[at(tile)] =
                    sim::encodeDeposit({resource, static_cast<std::uint8_t>(stage), false});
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

            // Lays up to `tiles` deposits on the tiles of the rectangle whose corners are all of the ore
            // kind, the nearest to the centre first. Ore left without a deposit turns barren, as its tile
            // would otherwise show ore that no miner finds.
            void fill(DepositResource resource, TerrainKind kind, TerrainKind barren, std::int32_t x0,
                      std::int32_t y0, std::int32_t x1, std::int32_t y1, std::int32_t cx, std::int32_t cy,
                      std::int32_t tiles, std::int32_t subject) {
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
                found.resize(std::min(found.size(), at(tiles)));
                const std::vector<std::uint8_t> stages = oreStages(found, subject);
                for (std::size_t i = 0; i < found.size(); ++i) {
                    m_content.deposit[at(found[i].second)] = sim::encodeDeposit({resource, stages[i], false});
                }

                const std::int32_t size = m_context.size;
                for (std::int32_t y = std::max(y0, 0); y <= std::min(y1 + 1, size); ++y) {
                    for (std::int32_t x = std::max(x0, 0); x <= std::min(x1 + 1, size); ++x) {
                        const std::size_t i = cell(m_side, x, y);
                        if (m_content.kind[i] != wanted) {
                            continue;
                        }
                        bool holds = false;
                        for (std::int32_t ty = std::max(y - 1, 0); ty <= std::min(y, size - 1); ++ty) {
                            for (std::int32_t tx = std::max(x - 1, 0); tx <= std::min(x, size - 1); ++tx) {
                                holds = holds || m_content.deposit[cell(size, tx, ty)] != sim::kDepositNone;
                            }
                        }
                        if (!holds) {
                            m_content.kind[i] = kindByte(barren);
                        }
                    }
                }
            }

            // The stage of each tile of an ore body: full almost everywhere, with a few small connected
            // patches that are richer or poorer, at no particular depth, so that the body has no poor rim
            // round a rich middle.
            [[nodiscard]] std::vector<std::uint8_t>
            oreStages(const std::vector<std::pair<std::int32_t, std::int32_t>>& body,
                      std::int32_t subject) const {
                constexpr std::uint8_t kFull = 4;
                const OreNumbers& ore = m_context.numbers.ore;
                core::RandomStream random = m_context.random(Pass::Homes, subject + 0x30000);
                const std::int32_t size = m_context.size;
                const auto count = static_cast<std::int32_t>(body.size());
                std::vector<std::uint8_t> stages(body.size(), kFull);
                const auto beside = [&](std::size_t a, std::size_t b) {
                    return std::abs(body[a].second % size - body[b].second % size) +
                               std::abs(body[a].second / size - body[b].second / size) ==
                           1;
                };
                // One patch of at most `quota` tiles; returns how many it took.
                const auto patch = [&](std::uint8_t stage, std::int32_t quota) {
                    std::vector<std::size_t> open;
                    for (std::size_t i = 0; i < body.size(); ++i) {
                        if (stages[i] == kFull) {
                            open.push_back(i);
                        }
                    }
                    const std::int32_t wanted =
                        std::min(random.between(ore.patch.low, ore.patch.high), quota);
                    std::vector<std::size_t> taken;
                    while (std::ssize(taken) < wanted && !open.empty()) {
                        const std::size_t next =
                            open[at(random.below(static_cast<std::int32_t>(open.size())))];
                        taken.push_back(next);
                        stages[next] = stage;
                        open.clear();
                        for (std::size_t i = 0; i < body.size(); ++i) {
                            if (stages[i] == kFull &&
                                std::ranges::any_of(taken, [&](std::size_t t) { return beside(t, i); })) {
                                open.push_back(i);
                            }
                        }
                    }
                    return static_cast<std::int32_t>(taken.size());
                };

                for (std::int32_t left = count * ore.richPercent / 100; left > 0;) {
                    const std::int32_t took = patch(kFull + 1, left);
                    left = took > 0 ? left - took : 0;
                }
                const auto& [first, second, third] = ore.poorWeights;
                for (std::int32_t left = count * ore.poorPercent / 100; left > 0;) {
                    const std::int32_t draw = random.below(first + second + third);
                    const std::uint8_t stage = draw < first ? 1 : (draw < first + second ? 2 : 3);
                    const std::int32_t took = patch(stage, left);
                    left = took > 0 ? left - took : 0;
                }
                return stages;
            }

            struct Front {
                std::int32_t player;
                std::int32_t metal; // 0 iron, 1 gold
                Spot spot;
                std::int32_t foot;
            };

            const Context& m_context;
            const Plan& m_plan;
            Masks& m_masks;
            Content& m_content;
            std::int32_t m_side;
            std::int32_t m_apart = 3;   // vertices an outcrop keeps from coal and other rock
            std::int32_t m_bankGap = 0; // vertices an outcrop keeps from water
            bool m_unevenGap = true;    // whether coal stops short of rock and water by uneven distances
            core::ValueNoise m_shape;
            core::ValueNoise m_ragged;             // how far coal stops short of rock
            std::vector<std::int32_t> m_clearance; // per vertex, from keepOffStamps()
            std::vector<Front> m_fronts;           // of the mountains that found a place
            // Per vertex, from measureGround(): walks by player, and by player and metal, in tenths of a
            // tile; the steps and the distance in tenths to the nearest rock or water.
            std::vector<std::vector<std::int32_t>> m_fromStart;
            std::vector<std::array<std::vector<std::int32_t>, 2>> m_fromMines;
            std::vector<std::int32_t> m_gap;
            std::vector<std::int32_t> m_rock;
        };

    }

    CoalTendency coalTendency(const Context& context) {
        const CoalNumbers& numbers = context.numbers.coal;
        // Without the attempt: a map that is built again keeps its character, or the retries would sift
        // for whichever is accepted most easily.
        core::RandomStream random({.seed = context.seed,
                                   .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                                   .salt = static_cast<std::uint16_t>(Pass::Scenes),
                                   .subject = 0x10000,
                                   .nonce = 0});
        CoalTendency tendency{.reach = numbers.reach};
        if (random.below(100) >= numbers.nearPercent) {
            tendency.target = random.between(5, numbers.maxWalk - 6);
            tendency.nearest = tendency.target - 3;
            tendency.reach = std::min(tendency.target + 6, numbers.maxWalk);
        }
        const auto& [one, two, three] = numbers.fieldWeights;
        const std::int32_t draw = random.below(one + two + three);
        tendency.parts = draw < one ? 1 : (draw < one + two ? 2 : 3);
        const std::int32_t first = tendency.parts == 2 ? random.between(55, 70) : random.between(40, 50);
        tendency.share = {first, (100 - first) * random.between(50, 65) / 100};
        return tendency;
    }

    void buildHomes(const Context& context, const Plan& plan, Masks& masks, Content& content) {
        const GeneratorNumbers& numbers = context.numbers;
        buildRelief(context, plan, masks, content);
        // Before the mountains stand on it, so that their feet and the mine fronts take gentle levels.
        limitSlopes(context, content);
        buildBarriers(context, masks, content);
        masks.bare = VertexMask(context.side());
        content.turn.assign(content.deposit.size(), 0);

        const auto& [stone, coal, iron, gold] = numbers.deposits;
        Depositor depositor(context, plan, masks, content);
        // Every player's largest stamp first: it is the hardest to place.
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.massif(p, DepositResource::Iron, numbers.ironFoot, iron.tiles, iron.walk, p * 8);
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.massif(p, DepositResource::Gold, numbers.goldFoot, gold.tiles, gold.walk, p * 8 + 1);
        }
        // Coal before stone: its place is bound to the mountains, stone's is not.
        depositor.coalFloors(coal.tiles);
        depositor.keepOffStamps();
        for (std::int32_t p = 0; p < context.players; ++p) {
            depositor.stonePatch(p, stone.tiles, stone.walk, p * 8 + 2);
        }
        // The level mine fronts and mountain bases cut into the slopes round them.
        limitSlopes(context, content);
    }

    void settleMountains(const Context& context, const Masks& masks, Content& content) {
        std::vector<std::uint8_t> rock(content.kind.size(), 0);
        for (std::size_t i = 0; i < rock.size(); ++i) {
            rock[i] = isMount(content.kind[i]) ? 1 : 0;
        }
        const std::int32_t side = context.side();
        const std::vector<std::int32_t> depth = depths(side, rock);
        const FoldNumbers& folds = context.numbers.folds;
        core::RandomStream random = context.random(Pass::Homes, 0x40000);
        std::vector<std::int32_t> noise(rock.size());
        for (std::int32_t& value : noise) {
            value = random.signedRange(folds.noise);
        }
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                // The first ring stays on the ground: a tile it shares with grass is only painted as the
                // passage into rock, so it would look like grass running up the mountain.
                if (depth[i] == 1) {
                    content.height[i] = content.under[i];
                    continue;
                }
                if (depth[i] < 2 || (masks.barrier.values[i] != kRock && content.pinned[i] == 0)) {
                    continue;
                }
                const std::int32_t west = std::max(x - 1, 0);
                const std::int32_t north = std::max(y - 1, 0);
                // Each vertex shares its noise with its north, west and north west neighbours, unevenly, so
                // that the hollows are short and run along the tile diagonal.
                const std::int32_t jitter =
                    (5 * noise[i] + 2 * noise[cell(side, x, north)] + noise[cell(side, west, y)] +
                     2 * noise[cell(side, west, north)]) /
                    10;
                const std::int32_t under = content.under[i];
                const std::int32_t lift = folds.lift[at(std::min(depth[i], 4) - 2)];
                content.height[i] = byte(std::max(under + lift + jitter, under - folds.hollow));
            }
        }
        raiseStone(context, masks, content);
    }

    bool closeEmptyMineFeet(const Context& context, Content& content) {
        const std::int32_t size = context.size;
        const std::int32_t side = context.side();
        const auto& kinds = context.rules.sim.terrainKinds;
        const auto& tiles = context.rules.import.tileDefinitions;
        core::RandomStream random = context.random(Pass::Homes, 0x20000);
        bool removed = false;
        const auto cut = [&](std::int32_t x, std::int32_t y) {
            const std::size_t i = cell(side, x, y);
            content.kind[i] = content.ground[i] = kindByte(TerrainKind::Grass);
            content.height[i] = content.under[i];
        };
        const auto siteAt = [&](std::int32_t x, std::int32_t y) {
            const auto kind = [&](std::int32_t vx, std::int32_t vy) {
                return static_cast<TerrainKind>(content.kind[cell(side, vx, vy)]);
            };
            return content::mineSiteFromCorners(
                {kind(x, y), kind(x + 1, y), kind(x + 1, y + 1), kind(x, y + 1)}, kinds, tiles);
        };

        for (bool changed = true; changed;) {
            changed = false;
            for (const data::HouseTypeDefinition& type : context.rules.sim.houseTypes.types) {
                if (type.mine != data::MineKind::Iron && type.mine != data::MineKind::Gold) {
                    continue;
                }
                const bool iron = type.mine == data::MineKind::Iron;
                const DepositResource ore = iron ? DepositResource::Iron : DepositResource::Gold;
                const std::uint8_t bit = iron ? sim::kMineSiteIron : sim::kMineSiteGold;
                const data::OreArea area = *context.rules.sim.houseEconomy[type.id].oreArea;
                // Bottom up: a cut can open a site only in the row above it.
                for (std::int32_t y = size - 2; y >= 1; --y) {
                    for (std::int32_t x = 1; x < size - 1; ++x) {
                        bool legal = true;
                        std::int32_t west = size;
                        std::int32_t east = 0;
                        std::int32_t row = 0;
                        data::forEachFootprintTile(
                            type, x, y, [&](data::FootprintTile tile, data::HousePlanTile) {
                                legal = legal && tile.x >= 1 && tile.y >= 1 && tile.x <= size - 2 &&
                                        tile.y <= size - 2 && (siteAt(tile.x, tile.y) & bit) != 0;
                                west = std::min(west, static_cast<std::int32_t>(tile.x));
                                east = std::max(east, static_cast<std::int32_t>(tile.x));
                                row = std::max(row, static_cast<std::int32_t>(tile.y));
                            });
                        if (!legal) {
                            continue;
                        }
                        const data::FootprintTile below = data::tileBelowEntrance(type, x, y);
                        bool found = false;
                        for (std::int32_t oy = std::max(below.y - area.top, 0);
                             oy <= std::min(below.y + area.bottom, size - 1); ++oy) {
                            for (std::int32_t ox = std::max(below.x - area.left, 0);
                                 ox <= std::min(below.x + area.right, size - 1); ++ox) {
                                const auto deposit = sim::decodeDeposit(content.deposit[cell(size, ox, oy)]);
                                found = found || (deposit && deposit->resource == ore);
                            }
                        }
                        if (found) {
                            continue;
                        }
                        // A notch of uneven width at an uneven place, so the edge does not comb.
                        const std::int32_t notch = west + 1 + random.below(std::max(east - west, 1));
                        cut(notch, row);
                        if (random.below(3) == 0) {
                            cut(notch + (random.below(2) == 0 ? -1 : 1), row);
                        }
                        changed = true;
                        removed = true;
                    }
                }
            }
        }
        return removed;
    }

}
