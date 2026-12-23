#include "work.hpp"

#include <kr/content/mine_sites.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/data/house_footprint.hpp>
#include <kr/sim/build_query.hpp>
#include <kr/sim/ground_derive.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/terrain_state.hpp>
#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <string_view>

namespace kr::mapgen::detail {

    namespace {

        constexpr std::int32_t kMineSlope = 25;  // Remake height units, as a mine's placement asks
        constexpr std::int32_t kTownRadius = 18; // for the storehouse, school and inn

        struct Check {
            const Context& context;
            const sim::Terrain& terrain;
            const sim::PassabilityRules& rules;
            const sim::PassabilityCache& cache;
            std::vector<std::uint8_t> taken; // per tile: in or beside a house already placed

            [[nodiscard]] std::size_t tile(std::int32_t x, std::int32_t y) const {
                return cell(context.size, x, y);
            }
            [[nodiscard]] sim::TileSurroundings ground(std::int32_t x, std::int32_t y) const {
                return sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
            }

            // Places a house anchored at (x, y) if its plan is legal there: ground for a house, or ore feet
            // for a mine.
            bool place(const data::HouseTypeDefinition& type, std::int32_t x, std::int32_t y) {
                const bool mine = type.mine != data::MineKind::None;
                const std::uint8_t ore =
                    type.mine == data::MineKind::Iron ? sim::kMineSiteIron : sim::kMineSiteGold;
                bool legal = true;
                data::forEachFootprintTile(type, x, y, [&](data::FootprintTile at, data::HousePlanTile) {
                    if (!legal || at.x < 1 || at.y < 1 || at.x > context.size - 2 ||
                        at.y > context.size - 2 || taken[tile(at.x, at.y)] != 0) {
                        legal = false;
                        return;
                    }
                    const sim::TileSurroundings found = ground(at.x, at.y);
                    if (!mine) {
                        legal = sim::groundAllowsHouse(found, rules);
                        return;
                    }
                    legal = (content::mineSiteOfTile(terrain, at.x, at.y, context.rules.sim.terrainKinds,
                                                     context.rules.import.tileDefinitions) &
                             ore) != 0 &&
                            (found.object == sim::Terrain::kNoObject || rules.canBeRemoved(found.object)) &&
                            sim::slopeBelow(found.cornerHeights, found.heightScale, kMineSlope);
                });
                if (!legal) {
                    return false;
                }
                data::forEachFootprintTile(type, x, y, [&](data::FootprintTile at, data::HousePlanTile) {
                    for (std::int32_t dy = -1; dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            taken[tile(at.x + dx, at.y + dy)] = 1;
                        }
                    }
                });
                return true;
            }
        };

        const data::HouseTypeDefinition* houseType(const Context& context, std::string_view key) {
            const auto& types = context.rules.sim.houseTypes.types;
            const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
            return found == types.end() ? nullptr : &*found;
        }

        // Walking distance in tenths of a tile from `from` to every tile.
        std::vector<std::int32_t> walkFrom(const Check& check, std::int32_t fx, std::int32_t fy) {
            const std::int32_t size = check.context.size;
            std::vector<std::int32_t> cost(at(size) * at(size), kUnreached);
            cost[check.tile(fx, fy)] = 0;
            flood(
                size, cost,
                [&](std::int32_t from, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                    if (!check.cache.passable(to % size, to / size, sim::Passability::Walk) ||
                        !check.cache.canStepDiagonal({from % size, from / size}, {to % size, to / size})) {
                        return -1;
                    }
                    return dx == 0 || dy == 0 ? 10 : 14;
                },
                [](std::int32_t, std::int32_t) {});
            return cost;
        }

        // Per tile: 1 where stonemasons can spend the stone, digging on for as long as any stone opens up.
        // Each tile is dug from the tile south of it, which must be walkable then and either lie in a
        // start's walk area or have been shut until the digging opened it. Plays the digging itself, as
        // every hit reshapes the ground and may close or open the tiles round it.
        std::vector<std::uint8_t> quarriable(const Context& context, const Plan& plan,
                                             const sim::Terrain& terrain, const sim::PassabilityRules& rules,
                                             const sim::PassabilityCache& cache) {
            const std::int32_t size = context.size;
            const auto holdsStone = [](const sim::Terrain& of, std::int32_t x, std::int32_t y) {
                const auto deposit = sim::decodeDeposit(of.depositAt(x, y));
                return deposit && deposit->resource == data::DepositResource::Stone && !deposit->exhausted;
            };
            std::vector<sim::AreaId> areas;
            for (const Point& home : plan.homes) {
                areas.push_back(cache.walkConnectAt(home.x / kSub, home.y / kSub, sim::Passability::Walk));
            }
            std::vector<sim::TilePos> stones;
            for (std::int32_t y = 0; y < size; ++y) {
                for (std::int32_t x = 0; x < size; ++x) {
                    if (holdsStone(terrain, x, y)) {
                        stones.push_back({x, y});
                    }
                }
            }

            sim::Terrain start = terrain;
            sim::deriveGround(start, rules);
            sim::TerrainState state(start, rules);
            std::vector<std::uint8_t> spent(at(size) * at(size), 0);
            const auto standable = [&](std::int32_t x, std::int32_t y) {
                if (y >= size) {
                    return false;
                }
                const sim::AreaId before = cache.walkConnectAt(x, y, sim::Passability::Walk);
                if (before != sim::kNoArea && std::ranges::find(areas, before) == areas.end()) {
                    return false;
                }
                const sim::TileSurroundings ground =
                    sim::tileSurroundings(state.terrain(), x, y, sim::HeightScale::Terrain);
                return (sim::computePassability(ground, rules) &
                        sim::passabilityBit(sim::Passability::Walk)) != 0;
            };
            for (bool dug = true; dug;) {
                dug = false;
                for (const sim::TilePos stone : stones) {
                    const std::size_t i = cell(size, stone.x, stone.y);
                    if (spent[i] == 0 && standable(stone.x, stone.y + 1)) {
                        dug = sim::digStone(state, stone) || dug;
                        spent[i] = holdsStone(state.terrain(), stone.x, stone.y) ? 0 : 1;
                        state.clearJournals();
                    }
                }
            }
            return spent;
        }

        constexpr std::int32_t kFieldGap = 3;     // coal tiles no farther apart belong to one field
        constexpr std::int32_t kFieldListed = 10; // tiles; smaller clusters are stray lumps

        // The tiles of each metal's mines, by their entrances.
        using Entrances = std::array<std::vector<std::size_t>, 2>;

        // Every player's coal, each tile theirs whose start it is nearest to on foot, in its fields.
        std::vector<CoalHolding> coalHoldings(const Check& check, const Plan& plan,
                                              const std::vector<Entrances>& entrances) {
            const Context& context = check.context;
            const std::int32_t size = context.size;
            std::vector<std::vector<std::int32_t>> walks;
            for (std::int32_t p = 0; p < context.players; ++p) {
                const Point home = plan.homes[at(p)];
                walks.push_back(walkFrom(check, home.x / kSub, home.y / kSub));
            }
            std::vector<std::int32_t> owner(at(size) * at(size), -1);
            for (std::size_t i = 0; i < owner.size(); ++i) {
                const std::int32_t x = static_cast<std::int32_t>(i) % size;
                const std::int32_t y = static_cast<std::int32_t>(i) / size;
                const auto deposit = sim::decodeDeposit(check.terrain.depositAt(x, y));
                if (!deposit || deposit->resource != data::DepositResource::Coal) {
                    continue;
                }
                std::int32_t best = 0;
                for (std::int32_t p = 0; p < context.players; ++p) {
                    const std::int32_t walk = walks[at(p)][i];
                    if (walk != kUnreached && (owner[i] < 0 || walk < best)) {
                        owner[i] = p;
                        best = walk;
                    }
                }
            }

            std::vector<CoalHolding> holdings(at(context.players));
            for (std::int32_t p = 0; p < context.players; ++p) {
                std::array<std::vector<std::int32_t>, 2> fromMines;
                for (std::size_t metal = 0; metal < fromMines.size(); ++metal) {
                    fromMines[metal].assign(owner.size(), kUnreached);
                    for (const std::size_t entrance : entrances[at(p)][metal]) {
                        fromMines[metal][entrance] = 0;
                    }
                    flood(
                        size, fromMines[metal],
                        [&](std::int32_t from, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                            if (!check.cache.passable(to % size, to / size, sim::Passability::Walk) ||
                                !check.cache.canStepDiagonal({from % size, from / size},
                                                             {to % size, to / size})) {
                                return -1;
                            }
                            return dx == 0 || dy == 0 ? 10 : 14;
                        },
                        [](std::int32_t, std::int32_t) {});
                }
                std::vector<std::uint8_t> seen(owner.size(), 0);
                for (std::size_t first = 0; first < owner.size(); ++first) {
                    if (owner[first] != p || seen[first] != 0) {
                        continue;
                    }
                    std::vector<std::size_t> field{first};
                    seen[first] = 1;
                    for (std::size_t next = 0; next < field.size(); ++next) {
                        const std::int32_t x = static_cast<std::int32_t>(field[next]) % size;
                        const std::int32_t y = static_cast<std::int32_t>(field[next]) / size;
                        for (std::int32_t ny = std::max(y - kFieldGap, 0);
                             ny <= std::min(y + kFieldGap, size - 1); ++ny) {
                            for (std::int32_t nx = std::max(x - kFieldGap, 0);
                                 nx <= std::min(x + kFieldGap, size - 1); ++nx) {
                                const std::size_t i = check.tile(nx, ny);
                                if (owner[i] == p && seen[i] == 0) {
                                    seen[i] = 1;
                                    field.push_back(i);
                                }
                            }
                        }
                    }
                    CoalHolding& holding = holdings[at(p)];
                    holding.tiles += static_cast<std::int32_t>(field.size());
                    for (const std::size_t i : field) {
                        holding.units +=
                            sim::decodeDeposit(check.terrain.depositAt(static_cast<std::int32_t>(i) % size,
                                                                       static_cast<std::int32_t>(i) / size))
                                ->stage;
                    }
                    if (std::ssize(field) < kFieldListed) {
                        continue;
                    }
                    CoalField found{.tiles = static_cast<std::int32_t>(field.size())};
                    for (const std::size_t i : field) {
                        for (std::size_t metal = 0; metal < fromMines.size(); ++metal) {
                            std::int32_t& walk = metal == 0 ? found.ironWalk : found.goldWalk;
                            const std::int32_t cost = fromMines[metal][i];
                            if (cost != kUnreached && (walk < 0 || cost / 10 < walk)) {
                                walk = cost / 10;
                            }
                        }
                    }
                    holding.fields.push_back(found);
                }
            }
            return holdings;
        }

        void checkPlayer(Check& check, const Plan& plan, std::int32_t player,
                         const std::vector<std::uint8_t>& stone, Entrances& entrances,
                         std::vector<std::string>& failures) {
            const Context& context = check.context;
            const GeneratorNumbers& numbers = context.numbers;
            const std::int32_t size = context.size;
            const std::int32_t hx = plan.homes[at(player)].x / kSub;
            const std::int32_t hy = plan.homes[at(player)].y / kSub;
            const auto fail = [&](const std::string& what) {
                failures.push_back("player " + std::to_string(player + 1) + ": " + what);
            };
            check.taken.assign(at(size) * at(size), 0);
            check.taken[check.tile(hx, hy)] = 1;

            for (const std::string_view key : {"store", "school", "inn"}) {
                const data::HouseTypeDefinition* type = houseType(context, key);
                bool placed = false;
                for (std::int32_t r = 0; r <= kTownRadius && !placed && type != nullptr; ++r) {
                    for (std::int32_t y = hy - r; y <= hy + r && !placed; ++y) {
                        for (std::int32_t x = hx - r; x <= hx + r && !placed; ++x) {
                            const bool ring = std::max(std::abs(x - hx), std::abs(y - hy)) == r;
                            placed = ring && check.place(*type, x, y);
                        }
                    }
                }
                if (!placed) {
                    fail("no place for a " + std::string(key));
                }
            }

            const std::vector<std::int32_t> walk = walkFrom(check, hx, hy);
            std::int32_t buildable = 0;
            std::int32_t soil = 0;
            std::int32_t timber = 0;
            std::array<std::int32_t, 4> deposits{};
            std::array<bool, 4> reached{};
            const sim::TreeRules& trees = context.rules.sim.treeRules;
            for (std::int32_t y = std::max(hy - kNearby, 0); y < std::min(hy + kNearby, size); ++y) {
                for (std::int32_t x = std::max(hx - kNearby, 0); x < std::min(hx + kNearby, size); ++x) {
                    if ((x - hx) * (x - hx) + (y - hy) * (y - hy) > kNearby * kNearby) {
                        continue;
                    }
                    const std::size_t i = check.tile(x, y);
                    if (walk[i] != kUnreached && plan.regionOf[cell(context.side(), x, y)] == player) {
                        const sim::TileSurroundings ground = check.ground(x, y);
                        buildable += sim::groundAllowsHouse(ground, check.rules) ? 1 : 0;
                        soil += sim::tileIsSoil(ground, check.rules) ? 1 : 0;
                    }
                    if (trees.startAge(check.terrain.objectAt(x, y)) != 0) {
                        ++timber;
                    }
                    if (const auto deposit = sim::decodeDeposit(check.terrain.depositAt(x, y))) {
                        const auto resource = static_cast<std::size_t>(deposit->resource);
                        // Stone nobody can dig out is worth nothing to the player.
                        deposits[resource] +=
                            deposit->resource != data::DepositResource::Stone || stone[i] != 0 ? 1 : 0;
                        for (std::int32_t dy = -1; dy <= 1 && !reached[resource]; ++dy) {
                            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                                if (check.terrain.containsTile(x + dx, y + dy) &&
                                    walk[check.tile(x + dx, y + dy)] != kUnreached) {
                                    reached[resource] = true;
                                }
                            }
                        }
                    }
                }
            }
            if (buildable < numbers.homeBuildable) {
                fail("buildable " + std::to_string(buildable));
            }
            if (soil < numbers.homeSoil) {
                fail("soil " + std::to_string(soil));
            }
            if (timber < numbers.timberTrees / 2) {
                fail("timber " + std::to_string(timber));
            }
            constexpr std::array<std::string_view, 4> kResources{"stone", "coal", "iron", "gold"};
            for (std::size_t r = 0; r < kResources.size(); ++r) {
                // Coal is counted per owner, over all players at once.
                if (r == static_cast<std::size_t>(data::DepositResource::Coal)) {
                    continue;
                }
                // Stone is held close to its full amount, so that no start has visibly less to build with.
                const std::int32_t least = r == static_cast<std::size_t>(data::DepositResource::Stone)
                                               ? numbers.deposits[r].tiles * 9 / 10
                                               : numbers.deposits[r].tiles * 3 / 4;
                if (!reached[r] || deposits[r] < least) {
                    fail(std::string(kResources[r]) + " " + std::to_string(deposits[r]));
                }
            }

            // Mines that stand together with a gap, each with ore where its miner works.
            for (const std::string_view key : {"iron_mine", "gold_mine"}) {
                const data::HouseTypeDefinition* type = houseType(context, key);
                if (type == nullptr) {
                    fail("no house type " + std::string(key));
                    continue;
                }
                const data::DepositResource ore = type->mine == data::MineKind::Iron
                                                      ? data::DepositResource::Iron
                                                      : data::DepositResource::Gold;
                std::int32_t sites = 0;
                for (std::int32_t y = std::max(hy - kNearby, 1); y < std::min(hy + kNearby, size - 1); ++y) {
                    for (std::int32_t x = std::max(hx - kNearby, 2); x < std::min(hx + kNearby, size - 2);
                         ++x) {
                        const data::FootprintTile door = data::entranceTile(*type, x, y);
                        if (y + 1 >= size || walk[check.tile(door.x, y + 1)] == kUnreached) {
                            continue;
                        }
                        std::int32_t found = 0;
                        for (std::int32_t oy = std::max(y - 11, 0); oy <= std::min(y + 2, size - 1); ++oy) {
                            for (std::int32_t ox = std::max(door.x - 7, 0);
                                 ox <= std::min(door.x + 5, size - 1); ++ox) {
                                const auto deposit = sim::decodeDeposit(check.terrain.depositAt(ox, oy));
                                found += deposit && deposit->resource == ore ? 1 : 0;
                            }
                        }
                        if (found >= 12 && check.place(*type, x, y)) {
                            ++sites;
                            entrances[ore == data::DepositResource::Iron ? 0 : 1].push_back(
                                check.tile(door.x, y + 1));
                        }
                    }
                }
                if (sites < numbers.mineSites) {
                    fail(std::string(key) + " sites " + std::to_string(sites));
                }
            }
        }

    }

    std::uint8_t tileBaseOf(const content::ImportData& import, const data::TileLook& look) {
        if (look.baseTile >= import.tileDefinitions.size()) {
            return sim::kTileBaseNone;
        }
        const data::TileDefinition& tile = import.tileDefinitions[look.baseTile];
        const auto flags = static_cast<sim::KindFlags>(
            (tile.walkable ? sim::kKindWalkable : 0U) | (tile.water ? sim::kKindWater : 0U) |
            (tile.sand ? sim::kKindSand : 0U) | (tile.soil ? sim::kKindSoil : 0U) |
            (tile.roadable ? sim::kKindRoadable : 0U));
        return sim::encodeTileBase({false, flags});
    }

    sim::Terrain toTerrain(const Context& context, const Content& content) {
        const std::int32_t size = context.size;
        const std::int32_t side = context.side();
        sim::Terrain terrain(size, size);
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                terrain.setVertexKind(x, y, static_cast<sim::TerrainKind>(content.kind[i]));
                terrain.setVertexGround(x, y, static_cast<sim::TerrainKind>(content.ground[i]));
                terrain.setVertexHeight(x, y, sim::scaleMapHeight(content.height[i]));
                terrain.setVertexTarget(x, y, sim::scaleMapHeight(content.under[i]));
            }
        }
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                terrain.setTileObject(x, y, content.object[cell(size, x, y)]);
                terrain.setDeposit(x, y, content.deposit[cell(size, x, y)]);
                // After the vertices: writing a kind drops the tiles' own bases round it.
                if (!content.looks.empty()) {
                    terrain.setTileBase(x, y,
                                        tileBaseOf(context.rules.import, content.looks[cell(size, x, y)]));
                }
            }
        }
        return terrain;
    }

    std::vector<std::string> accept(const Context& context, const Plan& plan, const Content& content,
                                    Report& report) {
        const std::int32_t size = context.size;
        const std::int32_t side = context.side();
        sim::Terrain terrain = toTerrain(context, content);
        const sim::PassabilityRules rules(context.rules.sim.terrainKinds, context.rules.sim.mapElements,
                                          context.rules.sim.deposits);
        sim::PassabilityCache cache;
        cache.rebuild(terrain, rules);
        std::vector<std::string> failures;

        const auto area = [&](const sim::PassabilityCache& of, std::int32_t player) {
            const Point home = plan.homes[at(player)];
            return of.walkConnectAt(home.x / kSub, home.y / kSub, sim::Passability::Walk);
        };
        for (std::int32_t p = 1; p < context.players; ++p) {
            if (area(cache, p) != area(cache, 0)) {
                failures.push_back("player " + std::to_string(p + 1) + " cannot walk to player 1");
            }
        }

        std::int64_t walkable = 0;
        std::int64_t buildable = 0;
        std::int64_t water = 0;
        std::int64_t trees = 0;
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                const sim::TileSurroundings ground =
                    sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
                walkable += cache.passable(x, y, sim::Passability::Walk) ? 1 : 0;
                buildable += sim::groundAllowsHouse(ground, rules) ? 1 : 0;
                water += cache.passable(x, y, sim::Passability::Fish) ? 1 : 0;
                trees += content.object[cell(size, x, y)] != sim::Terrain::kNoObject ? 1 : 0;
            }
        }
        const std::int64_t tiles = std::int64_t{size} * size;
        report.walkable = static_cast<std::int32_t>(walkable * 1000 / tiles);
        report.buildable = static_cast<std::int32_t>(buildable * 1000 / tiles);
        report.water = static_cast<std::int32_t>(water * 1000 / tiles);
        report.trees = static_cast<std::int32_t>(trees * 1000 / tiles);

        Check check{.context = context, .terrain = terrain, .rules = rules, .cache = cache, .taken = {}};
        std::vector<Entrances> entrances(at(context.players));
        const std::vector<std::uint8_t> stone = quarriable(context, plan, terrain, rules, cache);
        for (std::int32_t p = 0; p < context.players; ++p) {
            checkPlayer(check, plan, p, stone, entrances[at(p)], failures);
        }
        report.coalReach = coalTendency(context).reach;
        report.coal = coalHoldings(check, plan, entrances);
        const std::int32_t least = std::ranges::min(report.coal, {}, &CoalHolding::units).units;
        const CoalNumbers& coal = context.numbers.coal;
        for (std::size_t p = 0; p < report.coal.size(); ++p) {
            const CoalHolding& held = report.coal[p];
            if (held.tiles < coal.floor || held.units * 100 > least * (100 + coal.spread)) {
                failures.push_back("player " + std::to_string(p + 1) + ": coal " +
                                   std::to_string(held.tiles));
            }
        }

        // The barrier runs on through a river opening, so without a strip there is no way across it.
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                if (opening.river && opening.crossing.water == 0) {
                    failures.emplace_back("river crossing without a place");
                }
            }
        }

        // With every opening closed no enemy may be reached: the barriers hold what the plan closes.
        VertexMask plug(side);
        for (const Border& border : plan.borders) {
            for (const Opening& opening : border.openings) {
                const std::int64_t reach = opening.gap + 2 * kSub;
                std::vector<Point> across{opening.centre};
                const auto near = [&](const Point& p) {
                    const std::int64_t dx = p.x - opening.centre.x;
                    const std::int64_t dy = p.y - opening.centre.y;
                    return dx * dx + dy * dy <= reach * reach;
                };
                std::size_t from = opening.index;
                std::size_t to = opening.index;
                while (from > 0 && near(border.path[from])) {
                    --from;
                }
                while (to + 1 < border.path.size() && near(border.path[to])) {
                    ++to;
                }
                stampPath(plug, std::span(border.path).subspan(from, to - from + 1), 2 * kSub, 1);
            }
        }
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                if (plug.at(x, y) != 0) {
                    terrain.setVertexKind(x, y, sim::TerrainKind::Water);
                    terrain.setVertexHeight(x, y, 0);
                }
            }
        }
        // A deposit keeps its tile walkable whatever its corners are, so coal in an opening goes with it.
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                if (plug.at(x, y) != 0 || plug.at(x + 1, y) != 0 || plug.at(x, y + 1) != 0 ||
                    plug.at(x + 1, y + 1) != 0) {
                    terrain.setDeposit(x, y, sim::kDepositNone);
                }
            }
        }
        sim::PassabilityCache plugged;
        plugged.rebuild(terrain, rules);
        for (std::int32_t a = 0; a < context.players; ++a) {
            for (std::int32_t b = a + 1; b < context.players; ++b) {
                if (context.teamOf(a) != context.teamOf(b) && area(plugged, a) == area(plugged, b)) {
                    failures.push_back("leak between players " + std::to_string(a + 1) + " and " +
                                       std::to_string(b + 1));
                }
            }
        }
        return failures;
    }

}
