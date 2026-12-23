#include "work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>

namespace kr::mapgen::detail {

    namespace {

        using sim::TerrainKind;

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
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

    void buildGround(const Context& context, const Plan& plan, const Masks& masks, Content& content) {
        const std::int32_t side = context.side();
        const core::ValueNoise broad = context.noise(Pass::Ground, 0, 22);
        const core::ValueNoise fine = context.noise(Pass::Ground, 1, 5);
        const core::ValueNoise beach = context.noise(Pass::Ground, 2, 18);
        VertexMask worn(side);
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                stampSegment(worn, opening.centre, opening.centre, 4 * kSub, 1);
            }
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
                const bool home = plan.regions[plan.regionOf[i]].kind == RegionKind::Home;
                if (!home && beach.sample(x, y).toInt() > 140 && near(masks.barrier, x, y, 2, kWater)) {
                    kind = TerrainKind::CoastSand;
                } else if (near(masks.barrier, x, y, 1, kRock) && speck > 120) {
                    kind = TerrainKind::GrassDirt;
                }
                content.kind[i] = content.ground[i] = kindByte(kind);
            }
        }
    }

    void buildGroves(const Context& context, const Plan& plan, const Masks& masks, Content& content) {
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

        const auto walk = [&](std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) && cache.passable(x, y, sim::Passability::Walk);
        };
        const auto plant = [&](std::int32_t x, std::int32_t y, core::RandomStream& random) {
            if (x < 1 || y < 1 || x >= size - 1 || y >= size - 1 || !walk(x, y) ||
                content.deposit[cell(size, x, y)] != sim::kDepositNone || masks.stamped.at(x, y) != 0 ||
                masks.keepOpen.at(x, y) != 0) {
                return false;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    if (content.object[cell(size, x + dx, y + dy)] != sim::Terrain::kNoObject) {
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
            const sim::TreeType type = trees.treeTypeOf(
                {kindByte(terrain.kindAt(x, y)), kindByte(terrain.kindAt(x + 1, y)),
                 kindByte(terrain.kindAt(x + 1, y + 1)), kindByte(terrain.kindAt(x, y + 1))});
            if (type == sim::kNoTreeType) {
                return false;
            }
            std::uint8_t object = trees.pickSapling(type, random);
            for (int age = trees.plantAge() + 1; age <= trees.fullAge(); ++age) {
                object = trees.grownObject(object, static_cast<std::uint8_t>(age));
            }
            content.object[cell(size, x, y)] = object;
            return true;
        };

        core::RandomStream random = context.random(Pass::Groves, 0);
        for (std::int32_t y = 1; y < size - 1; ++y) {
            for (std::int32_t x = 1; x < size - 1; ++x) {
                // Larger woods gather against ridges.
                std::int32_t density = woods.sample(x, y).toInt() + (mix.sample(x, y).toInt() - 128) / 4;
                if (near(masks.barrier, x, y, 3, kRock)) {
                    density += 22;
                }
                const bool wood = density > numbers.woodThreshold;
                if (wood ? random.chance(numbers.woodPercent, 100)
                         : random.chance(numbers.strayPerMille, 1000)) {
                    (void)plant(x, y, random);
                }
            }
        }

        // First timber: a grove near every start.
        for (std::int32_t p = 0; p < context.players; ++p) {
            core::RandomStream grove = context.random(Pass::Groves, p + 1);
            const std::int32_t hx = plan.homes[at(p)].x / kSub;
            const std::int32_t hy = plan.homes[at(p)].y / kSub;
            std::int32_t planted = 0;
            for (std::int32_t centre = 0; centre < 60 && planted < numbers.timberTrees; ++centre) {
                const std::int32_t dx = grove.signedRange(16);
                const std::int32_t dy = grove.signedRange(16);
                const std::int32_t d2 = dx * dx + dy * dy;
                if (d2 < 11 * 11 || d2 > 16 * 16) {
                    continue;
                }
                for (std::int32_t draw = 0; draw < 80 && planted < numbers.timberTrees; ++draw) {
                    if (plant(hx + dx + grove.signedRange(5), hy + dy + grove.signedRange(5), grove)) {
                        ++planted;
                    }
                }
            }
        }
    }

}
