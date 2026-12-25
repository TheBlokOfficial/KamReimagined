#include "town_layout.hpp"
#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <cstdlib>

namespace kr::mapgen::detail {

    namespace {

        using sim::TerrainKind;

        constexpr std::int32_t kWoodReach = 3;  // tiles between trees of one wood, at most
        constexpr std::int32_t kWidestFoot = 5; // vertices of earth at the foot of ore rock, at most
        // A wood thins from its core to its edge: the chance of a tree on a tile rises from
        // kEdgePercent, over this much density above the wood threshold, to the numbers' woodPercent.
        constexpr std::int32_t kCoreDepth = 40;
        constexpr std::int32_t kEdgePercent = 8;
        constexpr std::int32_t kTouchPercent = 12; // trees in a core that may stand right by another
        constexpr std::int32_t kPlannedWood = 80;  // added to the 0..255 density where the plan wants trees
        constexpr std::int32_t kStrayShare = 110;  // percent of the numbers' lone trees
        constexpr std::int32_t kClearing = 150;    // noise above this leaves a gap in a wood
        constexpr std::int32_t kLeadPercent = 40;  // trees of a wood that take its leading species

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // Tenths of a vertex from the nearest iron or gold rock, barren or ore.
        std::vector<std::int32_t> fromOreRock(std::int32_t side, const Content& content) {
            std::vector<std::int32_t> away(content.kind.size(), kUnreached);
            for (std::size_t i = 0; i < away.size(); ++i) {
                if (isMount(content.kind[i]) && content.kind[i] != kindByte(TerrainKind::Stone)) {
                    away[i] = 0;
                }
            }
            flood(
                side, away,
                [](std::int32_t, std::int32_t, std::int32_t dx, std::int32_t dy) {
                    return dx == 0 || dy == 0 ? 10 : 14;
                },
                [](std::int32_t, std::int32_t) {});
            return away;
        }

        bool near(const VertexMask& mask, std::int32_t x, std::int32_t y, std::int32_t reach,
                  std::uint8_t value) {
            for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                    if (mask.contains(x + dx, y + dy) && mask.at(x + dx, y + dy) == value) {
                        return true;
                    }
                }
            }
            return false;
        }

    }

    void buildGround(const Context& context, const Layout& layout, const Masks& masks, Content& content) {
        const std::int32_t side = context.side();
        const core::ValueNoise broad = context.noise(Pass::Ground, 0, 22);
        const core::ValueNoise fine = context.noise(Pass::Ground, 1, 5);
        const core::ValueNoise beach = context.noise(Pass::Ground, 2, 18);
        const core::ValueNoise foot = context.noise(Pass::Ground, 3, 11);
        const std::vector<std::int32_t> ore = fromOreRock(side, content);
        VertexMask worn(side);
        for (const Crossing& strip : layout.strips) {
            const std::int32_t line = (strip.firstLine + strip.lastLine) * kSub / 2;
            const std::int32_t along = (strip.from + strip.to) * kSub / 2;
            const Point centre = strip.northSouth ? Point{line, along} : Point{along, line};
            stampSegment(worn, centre, centre, 4 * kSub, 1);
        }
        const std::uint8_t grass = kindByte(TerrainKind::Grass);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                if (content.kind[i] != grass) {
                    continue;
                }
                const std::int32_t patch = broad.sample(x, y).toInt() + (fine.sample(x, y).toInt() - 128) / 3;
                const std::int32_t speck = fine.sample(x, y).toInt();
                TerrainKind kind = TerrainKind::Grass;
                if (patch > 196) {
                    kind = TerrainKind::Dirt;
                } else if (patch > 164 || (worn.at(x, y) != 0 && speck > 110)) {
                    kind = TerrainKind::GrassDirt;
                }
                const bool home = layout.regionOf[i] != kNoTown;
                if (!home && beach.sample(x, y).toInt() > 140 && near(masks.barrier, x, y, 2, kWater)) {
                    kind = TerrainKind::CoastSand;
                } else if (near(masks.barrier, x, y, 1, kRock) && speck > 120) {
                    kind = TerrainKind::GrassDirt;
                }
                // The width of the earth at an ore mountain's foot wanders along it and gives out in
                // places: a ring of one width reads as drawn round the rock.
                std::int32_t width =
                    std::clamp((foot.sample(x, y).toInt() - 92) * kWidestFoot / 68, 0, kWidestFoot);
                // Round a town the meadow stays green: the apron only widens out past its fields.
                for (const Point& start : layout.homes) {
                    width = std::min(width, std::max(length(x - start.x / kSub, y - start.y / kSub) - 12, 0));
                }
                const std::int32_t reach = width * 10 + (speck - 128) / 10;
                if (width > 0 && ore[i] != kUnreached && ore[i] <= reach) {
                    kind = TerrainKind::Dirt;
                } else if (width > 0 && ore[i] != kUnreached && ore[i] <= reach + 20 &&
                           kind == TerrainKind::GrassDirt) {
                    // Worn grass between this earth and the grass would put three kinds on a tile, and
                    // fitting those to the tile set eats the earth back.
                    kind = TerrainKind::Grass;
                }
                content.kind[i] = content.ground[i] = kindByte(kind);
            }
        }
    }

    void buildGroves(const Context& context, const Layout& layout, const Masks& masks, Content& content) {
        const std::int32_t size = context.size;
        const GeneratorNumbers& numbers = context.numbers;
        const sim::Terrain terrain = toTerrain(context, content);
        const sim::PassabilityRules rules(context.rules.sim.terrainKinds, context.rules.sim.mapElements,
                                          context.rules.sim.deposits);
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        const sim::TreeRules& trees = context.rules.sim.treeRules;
        const core::ValueNoise woods = context.noise(Pass::Groves, 0, 15);
        const core::ValueNoise mix = context.noise(Pass::Groves, 1, 5);
        const core::ValueNoise clearings = context.noise(Pass::Groves, 2, 6);

        const auto walk = [&](std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) && cache.passable(x, y, sim::Passability::Walk);
        };
        std::vector<sim::TreeType> planted(at(size) * at(size), sim::kNoTreeType);
        const auto typeAt = [&](std::int32_t x, std::int32_t y) {
            return trees.treeTypeOf({kindByte(terrain.kindAt(x, y)), kindByte(terrain.kindAt(x + 1, y)),
                                     kindByte(terrain.kindAt(x + 1, y + 1)),
                                     kindByte(terrain.kindAt(x, y + 1))});
        };
        // Calls `visit` for every tile close enough to (x, y) that trees on both read as one wood.
        const auto aroundTree = [&](std::int32_t x, std::int32_t y, const auto& visit) {
            for (std::int32_t ny = std::max(y - kWoodReach, 0); ny <= std::min(y + kWoodReach, size - 1);
                 ++ny) {
                for (std::int32_t nx = std::max(x - kWoodReach, 0); nx <= std::min(x + kWoodReach, size - 1);
                     ++nx) {
                    visit(nx, ny);
                }
            }
        };
        const auto grown = [&](std::uint8_t object) {
            for (int age = trees.plantAge() + 1; age <= trees.fullAge(); ++age) {
                object = trees.grownObject(object, static_cast<std::uint8_t>(age));
            }
            return object;
        };
        // `touching` lets the tree stand right by another one; nothing else may be next to it.
        const auto plant = [&](std::int32_t x, std::int32_t y, core::RandomStream& random,
                               sim::TreeType wanted, bool touching) {
            if (x < 1 || y < 1 || x >= size - 1 || y >= size - 1 || !walk(x, y) ||
                content.deposit[cell(size, x, y)] != sim::kDepositNone || masks.stamped.at(x, y) != 0 ||
                masks.keepOpen.at(x, y) != 0) {
                return false;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const std::size_t i = cell(size, x + dx, y + dy);
                    if (content.object[i] != sim::Terrain::kNoObject &&
                        (!touching || (dx == 0 && dy == 0) || planted[i] == sim::kNoTreeType)) {
                        return false;
                    }
                }
            }
            // A tree stops the diagonal steps past its tile's top left vertex, so it must not stand where
            // such a step is the only way between two tiles.
            const bool a = walk(x - 1, y - 1);
            const bool b = walk(x, y - 1);
            const bool c = walk(x - 1, y);
            if ((a && !b && !c) || (b && c && !a)) {
                return false;
            }
            if (!sim::tileIsSoil(sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain), rules)) {
                return false;
            }
            // The sprite stands on the tile's top left vertex, where four tiles meet: water, a shore or
            // rock in any of them would show the trunk in it.
            for (std::int32_t vy = y - 1; vy <= y + 1; ++vy) {
                for (std::int32_t vx = x - 1; vx <= x + 1; ++vx) {
                    const std::uint8_t kind = kindByte(terrain.kindAt(vx, vy));
                    if (kind == kindByte(TerrainKind::Water) || kind == kindByte(TerrainKind::CoastSand) ||
                        isMount(kind)) {
                        return false;
                    }
                }
            }
            const sim::TreeType type = typeAt(x, y);
            if (type == sim::kNoTreeType || (wanted != sim::kNoTreeType && type != wanted)) {
                return false;
            }
            content.object[cell(size, x, y)] = grown(trees.pickSapling(type, random));
            planted[cell(size, x, y)] = type;
            return true;
        };

        core::RandomStream random = context.random(Pass::Groves, 0);
        for (std::int32_t y = 1; y < size - 1; ++y) {
            for (std::int32_t x = 1; x < size - 1; ++x) {
                // Larger woods gather against ridges.
                // The fine noise is strong enough to fray the edge the broad one draws.
                std::int32_t density = woods.sample(x, y).toInt() + (mix.sample(x, y).toInt() - 128) / 2 +
                                       (layout.wood.at(x, y) != 0 ? kPlannedWood : 0);
                if (near(masks.barrier, x, y, 3, kRock)) {
                    density += 22;
                }
                const std::int32_t depth = std::min(density - numbers.woodThreshold, kCoreDepth);
                const bool wood = depth > 0 && clearings.sample(x, y).toInt() <= kClearing;
                if (wood ? random.chance(
                               kEdgePercent + (numbers.woodPercent - kEdgePercent) * depth / kCoreDepth, 100)
                         : random.chance(numbers.strayPerMille * kStrayShare, 100'000)) {
                    const bool touching = wood && depth > kCoreDepth / 2 && random.chance(kTouchPercent, 100);
                    (void)plant(x, y, random, sim::kNoTreeType, touching);
                }
            }
        }

        // Each wood keeps the family of the ground that most of it stands on, and stops where that ground
        // ends: broadleaf and pine meeting at a line inside one wood look wrong.
        std::vector<std::uint8_t> seen(planted.size(), 0);
        std::vector<std::int32_t> wood;
        for (std::size_t first = 0; first < planted.size(); ++first) {
            if (planted[first] == sim::kNoTreeType || seen[first] != 0) {
                continue;
            }
            wood.assign(1, static_cast<std::int32_t>(first));
            seen[first] = 1;
            std::array<std::int32_t, 256> votes{};
            for (std::size_t next = 0; next < wood.size(); ++next) {
                ++votes[planted[at(wood[next])]];
                aroundTree(wood[next] % size, wood[next] / size, [&](std::int32_t x, std::int32_t y) {
                    const std::size_t i = cell(size, x, y);
                    if (planted[i] != sim::kNoTreeType && seen[i] == 0) {
                        seen[i] = 1;
                        wood.push_back(static_cast<std::int32_t>(i));
                    }
                });
            }
            const auto family = static_cast<sim::TreeType>(std::ranges::max_element(votes) - votes.begin());
            // One species leads each wood, so that it reads as one wood and not as a mixed scatter.
            const std::uint8_t lead = grown(trees.pickSapling(family, random));
            for (const std::int32_t tile : wood) {
                if (planted[at(tile)] != family) {
                    planted[at(tile)] = sim::kNoTreeType;
                    content.object[at(tile)] = sim::Terrain::kNoObject;
                } else if (random.chance(kLeadPercent, 100)) {
                    content.object[at(tile)] = lead;
                }
            }
        }

        // First timber: a grove near every start.
        for (std::int32_t p = 0; p < context.players; ++p) {
            core::RandomStream grove = context.random(Pass::Groves, p + 1);
            const std::int32_t hx = layout.homes[at(p)].x / kSub;
            const std::int32_t hy = layout.homes[at(p)].y / kSub;
            std::int32_t timber = 0;
            for (std::int32_t centre = 0; centre < 60 && timber < numbers.timberTrees; ++centre) {
                const std::int32_t dx = grove.signedRange(16);
                const std::int32_t dy = grove.signedRange(16);
                const std::int32_t d2 = dx * dx + dy * dy;
                if (d2 < 11 * 11 || d2 > 16 * 16) {
                    continue;
                }
                // The grove takes the family of the ground round its centre.
                std::array<std::int32_t, 256> ground{};
                for (std::int32_t y = std::max(hy + dy - 5, 0); y <= std::min(hy + dy + 5, size - 1); ++y) {
                    for (std::int32_t x = std::max(hx + dx - 5, 0); x <= std::min(hx + dx + 5, size - 1);
                         ++x) {
                        ++ground[typeAt(x, y)];
                    }
                }
                ground[sim::kNoTreeType] = 0;
                const auto family =
                    static_cast<sim::TreeType>(std::ranges::max_element(ground) - ground.begin());
                if (family == sim::kNoTreeType) {
                    continue;
                }
                const std::uint8_t lead = grown(trees.pickSapling(family, grove));
                for (std::int32_t draw = 0; draw < 120 && timber < numbers.timberTrees; ++draw) {
                    // The sum of two draws crowds the trees towards the middle of the grove.
                    const std::int32_t ox = grove.signedRange(3) + grove.signedRange(2);
                    const std::int32_t oy = grove.signedRange(3) + grove.signedRange(2);
                    const std::int32_t x = hx + dx + ox;
                    const std::int32_t y = hy + dy + oy;
                    const bool touching =
                        std::max(std::abs(ox), std::abs(oy)) <= 2 && grove.chance(kTouchPercent, 100);
                    bool fits = true;
                    aroundTree(x, y, [&](std::int32_t nx, std::int32_t ny) {
                        const sim::TreeType near = planted[cell(size, nx, ny)];
                        fits = fits && (near == sim::kNoTreeType || near == family);
                    });
                    if (fits && plant(x, y, grove, family, touching)) {
                        if (grove.chance(kLeadPercent, 100)) {
                            content.object[cell(size, x, y)] = lead;
                        }
                        ++timber;
                    }
                }
            }
        }
    }

}
