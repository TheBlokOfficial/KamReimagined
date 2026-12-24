#include "work.hpp"

#include <kr/sim/passability.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>

namespace kr::mapgen::detail {

    namespace {

        using sim::TerrainKind;

        // Pebbles and mushrooms, none of which stops a step.
        constexpr std::array<std::uint8_t, 8> kOnDecks{1, 2, 3, 4, 17, 18, 19, 21};
        // Bushes, dead trees and boulders.
        constexpr std::array<std::uint8_t, 9> kAtCorners{190, 191, 193, 195, 196, 214, 210, 8, 9};

        bool waterKind(TerrainKind kind) {
            return kind == TerrainKind::Water;
        }

        // Ground that carries fresh plants; on snow, sand and bare earth they would look dropped there.
        bool greenKind(TerrainKind kind) {
            return kind == TerrainKind::Grass || kind == TerrainKind::GrassDirt ||
                   kind == TerrainKind::Moss || kind == TerrainKind::PaleGrass;
        }

    }

    std::int32_t placeScenery(const Context& context, const Plan& plan, const Masks& masks,
                              Content& content) {
        const std::int32_t size = context.size;
        const SceneryNumbers& numbers = context.numbers.scenery;
        const sim::Terrain terrain = toTerrain(context, content);
        const sim::PassabilityRules rules(context.rules.sim.terrainKinds, context.rules.sim.mapElements,
                                          context.rules.sim.deposits);
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        const sim::TreeRules& trees = context.rules.sim.treeRules;

        std::vector<std::uint8_t> boulder(content.object.size(), 0);
        const auto walk = [&](std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) && boulder[cell(size, x, y)] == 0 &&
                   cache.passable(x, y, sim::Passability::Walk);
        };
        const auto treeAt = [&](std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) &&
                   content.object[cell(size, x, y)] != sim::Terrain::kNoObject &&
                   trees.startAge(content.object[cell(size, x, y)]) != 0;
        };
        // Whether any vertex up to `reach` from (x, y) is of a kind `wanted` accepts.
        const auto kindWithin = [&](std::int32_t x, std::int32_t y, std::int32_t reach, const auto& wanted) {
            for (std::int32_t vy = std::max(y - reach, 0); vy <= std::min(y + reach, size); ++vy) {
                for (std::int32_t vx = std::max(x - reach, 0); vx <= std::min(x + reach, size); ++vx) {
                    if (wanted(terrain.kindAt(vx, vy))) {
                        return true;
                    }
                }
            }
            return false;
        };
        // Whether one of the tiles round the vertex (x, y) is water at all four corners.
        const auto openWater = [&](std::int32_t x, std::int32_t y) {
            const auto wet = [&](std::int32_t vx, std::int32_t vy) {
                return vx >= 0 && vy >= 0 && vx <= size && vy <= size && waterKind(terrain.kindAt(vx, vy));
            };
            for (std::int32_t ty = y - 1; ty <= y; ++ty) {
                for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                    if (wet(tx, ty) && wet(tx + 1, ty) && wet(tx, ty + 1) && wet(tx + 1, ty + 1)) {
                        return true;
                    }
                }
            }
            return false;
        };
        const auto mount = [](TerrainKind kind) { return isMount(static_cast<std::uint8_t>(kind)); };
        const auto townAway = [&](std::int32_t x, std::int32_t y) {
            std::int32_t away = size * 2;
            for (const Point& home : plan.homes) {
                away = std::min(away, length(x - home.x / kSub, y - home.y / kSub));
            }
            return away;
        };
        // A bridge, a causeway or cobbles: nothing is strewn over a crossing.
        const auto paved = [&](std::int32_t x, std::int32_t y) {
            const std::size_t i = cell(size, x, y);
            return (!content.looks.empty() && content.looks[i].baseTile != data::kNoSavedLook) ||
                   kindWithin(x, y, 1, [](TerrainKind kind) { return kind == TerrainKind::CobbleStone; });
        };
        // Whether something that stops steps may stand on (x, y) without closing a way, a mine front or a
        // deposit, and without being the only way between two tiles cut.
        const auto mayBlock = [&](std::int32_t x, std::int32_t y) {
            if (masks.stamped.at(x, y) != 0 || masks.keepOpen.at(x, y) != 0 || !walk(x, y)) {
                return false;
            }
            const bool a = walk(x - 1, y - 1);
            const bool b = walk(x, y - 1);
            const bool c = walk(x - 1, y);
            return !((a && !b && !c) || (b && c && !a));
        };

        // Per tile round the crossings: 2 where nothing is strewn, as it would be drawn over a bridge's
        // walls and piers; 1 where nothing that stops a step stands, on a ford and before a bridge's ends.
        std::vector<std::uint8_t> crossed(content.object.size(), 0);
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& way = opening.crossing;
                if (!opening.river || way.to <= way.from) {
                    continue;
                }
                // Raises the tiles of the lines and ends, both inclusive, to `level`.
                const auto mark = [&](std::int32_t firstLine, std::int32_t lastLine, std::int32_t from,
                                      std::int32_t to, std::uint8_t level) {
                    for (std::int32_t line = std::max(firstLine, 0); line <= std::min(lastLine, size - 1);
                         ++line) {
                        for (std::int32_t along = std::max(from, 0); along <= std::min(to, size - 1);
                             ++along) {
                            std::uint8_t& tile =
                                crossed[way.northSouth ? cell(size, line, along) : cell(size, along, line)];
                            tile = std::max(tile, level);
                        }
                    }
                };
                mark(way.firstLine - 1, way.lastLine, way.from - 4, way.to + 3, 1);
                if (way.bridge) {
                    mark(way.firstLine - 3, way.lastLine + 2, way.from - 2, way.to + 1, 2);
                }
            }
        }
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                const std::size_t i = cell(size, x, y);
                if (crossed[i] != 0 && treeAt(x, y)) {
                    content.object[i] = sim::Terrain::kNoObject;
                }
            }
        }

        // Single trees beyond the edge of a wood, fewer the farther out, so that no wood ends at a line.
        const std::vector<std::uint8_t> woods = content.object;
        core::RandomStream fringe = context.random(Pass::Scenery, 0);
        for (std::int32_t y = 1; y < size - 1; ++y) {
            for (std::int32_t x = 1; x < size - 1; ++x) {
                std::int32_t nearest = numbers.fringeReach + 1;
                std::uint8_t species = sim::Terrain::kNoObject;
                for (std::int32_t dy = -numbers.fringeReach; dy <= numbers.fringeReach; ++dy) {
                    for (std::int32_t dx = -numbers.fringeReach; dx <= numbers.fringeReach; ++dx) {
                        const std::int32_t away = length(dx, dy);
                        if (away < nearest && treeAt(x + dx, y + dy) &&
                            woods[cell(size, x + dx, y + dy)] != sim::Terrain::kNoObject) {
                            nearest = away;
                            species = woods[cell(size, x + dx, y + dy)];
                        }
                    }
                }
                // Trees take building ground, so none is added round a town or an ore mountain.
                if (nearest < 2 || nearest > numbers.fringeReach ||
                    !fringe.chance(numbers.fringePercent * (numbers.fringeReach + 1 - nearest),
                                   100 * numbers.fringeReach) ||
                    townAway(x, y) < numbers.townRadius + 4 || !mayBlock(x, y) || paved(x, y) ||
                    crossed[cell(size, x, y)] != 0 ||
                    content.deposit[cell(size, x, y)] != sim::kDepositNone ||
                    kindWithin(x, y, 5, [](TerrainKind kind) {
                        return kind == TerrainKind::Iron || kind == TerrainKind::Gold ||
                               kind == TerrainKind::IronMount || kind == TerrainKind::GoldMount;
                    })) {
                    continue;
                }
                const auto typeAt = [&](std::int32_t tx, std::int32_t ty) {
                    const auto kind = [&](std::int32_t vx, std::int32_t vy) {
                        return static_cast<std::uint8_t>(terrain.kindAt(vx, vy));
                    };
                    return trees.treeTypeOf(
                        {kind(tx, ty), kind(tx + 1, ty), kind(tx + 1, ty + 1), kind(tx, ty + 1)});
                };
                const sim::TreeType type = typeAt(x, y);
                bool fits =
                    type != sim::kNoTreeType &&
                    sim::tileIsSoil(sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain), rules) &&
                    !kindWithin(x, y, 1, [&](TerrainKind kind) {
                        return waterKind(kind) || kind == TerrainKind::CoastSand || mount(kind);
                    });
                // Trees up to 3 tiles apart read as one wood, which keeps to one family of ground.
                for (std::int32_t ny = std::max(y - 3, 0); ny <= std::min(y + 3, size - 1); ++ny) {
                    for (std::int32_t nx = std::max(x - 3, 0); nx <= std::min(x + 3, size - 1); ++nx) {
                        if (treeAt(nx, ny)) {
                            const bool touching = std::abs(nx - x) <= 1 && std::abs(ny - y) <= 1;
                            fits = fits && !touching && typeAt(nx, ny) == type;
                        }
                    }
                }
                if (fits) {
                    content.object[cell(size, x, y)] = species;
                }
            }
        }

        const core::ValueNoise patches = context.noise(Pass::Scenery, 0, 9);
        core::RandomStream random = context.random(Pass::Scenery, 1);
        std::int64_t land = 0;
        std::int64_t placed = 0;
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                const std::size_t i = cell(size, x, y);
                const bool shore = waterKind(terrain.kindAt(x, y));
                land += cache.passable(x, y, sim::Passability::Fish) ? 0 : 1;
                if (x < 1 || y < 1 || x >= size - 1 || y >= size - 1 ||
                    content.object[i] != sim::Terrain::kNoObject || content.deposit[i] != sim::kDepositNone ||
                    crossed[i] == 2 || paved(x, y) || kindWithin(x, y, 1, mount)) {
                    continue;
                }
                const auto treeWithin = [&](std::int32_t reach) {
                    for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                        for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                            if (treeAt(x + dx, y + dy)) {
                                return true;
                            }
                        }
                    }
                    return false;
                };
                const SceneryPlace* place = &numbers.meadow;
                if (shore) {
                    // Reeds stand in the water only where the bank is beside them, and only where a whole
                    // tile of water touches them: in a thinner sliver they look to stand on the grass.
                    if (!openWater(x, y) ||
                        !kindWithin(x, y, 1, [](TerrainKind kind) { return !waterKind(kind); })) {
                        continue;
                    }
                    place = &numbers.shore;
                } else if (kindWithin(x, y, 1, waterKind)) {
                    continue; // the sprite would stand in the water
                } else if (kindWithin(x, y, 4, mount)) {
                    place = &numbers.rock;
                } else if (treeWithin(1)) {
                    place = &numbers.wood;
                } else if (kindWithin(x, y, 3, waterKind)) {
                    place = &numbers.bank;
                } else if (treeWithin(4)) {
                    place = &numbers.woodEdge;
                } else if (terrain.kindAt(x, y) == TerrainKind::Dirt) {
                    place = &numbers.earth;
                }
                const std::int32_t town = townAway(x, y);
                // From a third to nearly twice the place's chance, so that things gather and leave gaps.
                std::int32_t chance = place->perMille * std::max(patches.sample(x, y).toInt() - 60, 24) / 72;
                if (town < numbers.townRadius) {
                    chance /= 3;
                }
                if (!random.chance(std::min(chance, 900), 1000)) {
                    continue;
                }
                const std::uint8_t object = place->objects[static_cast<std::size_t>(
                    random.below(static_cast<std::int32_t>(place->objects.size())))];
                const bool fresh = std::ranges::find(numbers.fresh, object) != numbers.fresh.end();
                if (fresh && !shore && !greenKind(terrain.kindAt(x, y))) {
                    continue;
                }
                const bool wall = rules.allBlocked(object) || !rules.canBeRemoved(object);
                if (crossed[i] != 0 && (wall || rules.diagonalBlocked(object))) {
                    continue;
                }
                if (wall) {
                    // It takes building ground and its tile: only out of town, with free ground all round.
                    bool open = town >= numbers.townRadius + 4 && mayBlock(x, y);
                    for (std::int32_t dy = -1; open && dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            open = open && walk(x + dx, y + dy) &&
                                   content.object[cell(size, x + dx, y + dy)] == sim::Terrain::kNoObject;
                        }
                    }
                    if (!open) {
                        continue;
                    }
                    boulder[i] = 1;
                } else if (rules.diagonalBlocked(object) && (town < numbers.townRadius || !mayBlock(x, y))) {
                    continue;
                }
                content.object[i] = object;
                ++placed;
            }
        }
        // Bridges in use: a few pebbles and mushrooms on the deck, and something beside the way at some of
        // the four corners, never all of them.
        const auto stops = [&](std::uint8_t object) {
            return rules.allBlocked(object) || rules.diagonalBlocked(object) || !rules.canBeRemoved(object);
        };
        const auto vacant = [&](std::int32_t x, std::int32_t y) {
            return terrain.containsTile(x, y) &&
                   content.object[cell(size, x, y)] == sim::Terrain::kNoObject &&
                   content.deposit[cell(size, x, y)] == sim::kDepositNone;
        };
        std::int32_t subject = 2;
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const Crossing& way = opening.crossing;
                if (!way.bridge || way.water == 0) {
                    continue;
                }
                core::RandomStream chance = context.random(Pass::Scenery, subject++);
                const auto put = [&](std::int32_t x, std::int32_t y, std::uint8_t object) {
                    content.object[cell(size, x, y)] = object;
                    ++placed;
                };
                const auto tile = [&](std::int32_t line, std::int32_t along) {
                    return way.northSouth ? std::pair{line, along} : std::pair{along, line};
                };
                const std::int32_t lanes = way.lastLine - way.firstLine - 2; // without the parapets
                const std::int32_t length = way.to - way.from;
                for (std::int32_t n = std::max(lanes * length / 8, 1); n > 0 && lanes > 0; --n) {
                    const auto [x, y] =
                        tile(way.firstLine + 1 + chance.below(lanes), way.from + chance.below(length));
                    const std::uint8_t object =
                        kOnDecks[static_cast<std::size_t>(chance.below(std::ssize(kOnDecks)))];
                    if (vacant(x, y) && !stops(object)) {
                        put(x, y, object);
                    }
                }

                std::array<std::int32_t, 4> corners{0, 1, 2, 3}; // bit 0: the far end, bit 1: the far side
                for (std::int32_t i = 3; i > 0; --i) {
                    std::swap(corners[static_cast<std::size_t>(i)],
                              corners[static_cast<std::size_t>(chance.below(i + 1))]);
                }
                std::int32_t wanted = chance.between(2, 3);
                for (const std::int32_t corner : corners) {
                    if (wanted == 0) {
                        break;
                    }
                    const std::uint8_t object =
                        kAtCorners[static_cast<std::size_t>(chance.below(std::ssize(kAtCorners)))];
                    // The nearest free dry tile off the way, outside the face and past the end.
                    bool set = false;
                    for (std::int32_t reach = 0; !set && reach < 6; ++reach) {
                        const std::int32_t out = reach / 3;
                        const std::int32_t past = reach % 3;
                        const auto [x, y] =
                            tile((corner & 2) != 0 ? way.lastLine + out : way.firstLine - 1 - out,
                                 (corner & 1) != 0 ? way.to + past : way.from - 1 - past);
                        if (!vacant(x, y) || !walk(x, y)) {
                            continue;
                        }
                        // What stops a step needs free ground all round, so that it closes no way.
                        bool open = true;
                        for (std::int32_t dy = -1; open && stops(object) && dy <= 1; ++dy) {
                            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                open = open && walk(x + dx, y + dy);
                            }
                        }
                        if (open) {
                            put(x, y, object);
                            set = true;
                        }
                    }
                    wanted -= set ? 1 : 0;
                }
            }
        }
        return static_cast<std::int32_t>(placed * 1000 / std::max<std::int64_t>(land, 1));
    }

}
