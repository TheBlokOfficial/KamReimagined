#include "pencil_work.hpp"

#include <kr/core/isqrt.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <set>
#include <tuple>
#include <utility>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kCellSub = kCellTiles * kSub;
        constexpr std::int32_t kCellArea = kCellTiles * kCellTiles;
        constexpr std::int32_t kFreeRound = 3;   // tiles round the storehouse and its troops
        constexpr std::int32_t kBeside = 5;      // of a thing right beside them, at most
        constexpr std::int32_t kApron = 5;       // tiles below a mine foot that stay free for the mines
        constexpr std::int32_t kCoalToFoot = 12; // from a foot to the coal's nearest edge, at most
        constexpr std::int32_t kOffPlaces = 4;
        constexpr std::int32_t kCoalDraws = 240; // for one patch
        constexpr std::int32_t kCoalPatches = 4; // at most
        constexpr std::int32_t kSideDraws = 24;
        constexpr std::int32_t kLeastRoom = 1300; // tiles a town can spread over
        constexpr std::int32_t kAmpleRoom = 2000; // room beyond this gives a town no edge over another
        constexpr std::int32_t kRoomWalk = 38;
        constexpr std::int32_t kLayouts = 6;

        // Sides of the storehouse as headings: east, south, west, north.
        constexpr std::array<std::int32_t, 4> kSides{0, 16, 32, 48};

        enum class Use : std::uint8_t { None, Apron, Deposit, Wood, Fields };

        std::uint32_t noise(std::uint32_t salt, std::int32_t x, std::int32_t y) {
            std::uint32_t h = salt ^ (static_cast<std::uint32_t>(x) * 0x9E3779B1U) ^
                              (static_cast<std::uint32_t>(y) * 0x85EBCA6BU);
            h ^= h >> 15;
            h *= 0x2C1B3C6DU;
            return h ^ (h >> 12);
        }

        // How far the cell at `at` is from the storehouse and its troops, edge to edge, squared sub-units.
        std::int64_t fromStartSquared(Point at, Point storehouse) {
            const std::int32_t x = storehouse.x;
            const std::int32_t y = storehouse.y;
            const std::int32_t half = kCellSub / 2;
            const std::int64_t dx = std::max({0, x - 2 * kSub - (at.x + half), at.x - half - (x + 2 * kSub)});
            const std::int64_t dy = std::max({0, y - 2 * kSub - (at.y + half), at.y - half - (y + 3 * kSub)});
            return dx * dx + dy * dy;
        }

        bool within(Point at, Point storehouse, std::int32_t tiles) {
            const std::int64_t reach = std::int64_t{tiles} * kSub;
            return fromStartSquared(at, storehouse) < reach * reach;
        }

    }

    bool onStartGround(Point cell, Point storehouse) {
        return within(cell, storehouse, kFreeRound);
    }

    namespace {

        // The mine feet of a player, west and east ends.
        using Foot = std::pair<Point, Point>;

        std::int32_t footDistance(const Foot& foot, Point at) {
            const auto& [west, east] = foot;
            const std::int32_t x = std::clamp(at.x, west.x, std::max(west.x, east.x));
            const std::int32_t run = std::max(east.x - west.x, 1);
            const auto y =
                static_cast<std::int32_t>(west.y + std::int64_t{east.y - west.y} * (x - west.x) / run);
            return distanceSub(at, {x, y});
        }

        struct Ground {
            const Plan& plan;
            std::span<const std::uint8_t> keepFree;
            std::vector<std::int32_t> area{};
            std::vector<Use> use{}; // by cell

            [[nodiscard]] bool inside(std::int32_t x, std::int32_t y) const {
                return x >= 0 && y >= 0 && x < plan.cellsWide && y < plan.cellsHigh;
            }

            [[nodiscard]] Point home(std::int32_t player) const {
                return plan.nodes[static_cast<std::size_t>(player)].centre;
            }

            // Whether a part of the player's start may take the cell.
            [[nodiscard]] bool takes(std::int32_t player, std::int32_t cell) const {
                const auto i = static_cast<std::size_t>(cell);
                if (plan.cells[i].closed != Closed::None || use[i] != Use::None ||
                    (!keepFree.empty() && keepFree[i] != 0)) {
                    return false;
                }
                const Point at = cellCentre(plan, cell);
                if (area[i] != area[static_cast<std::size_t>(cellAt(plan, home(player)))] ||
                    onStartGround(at, home(player))) {
                    return false;
                }
                const std::int32_t own = distanceSub(at, home(player));
                for (const Node& node : plan.nodes) {
                    if (node.kind == NodeKind::Place
                            ? distanceSub(at, node.centre) < kOffPlaces * kSub
                            : node.player != player && distanceSub(at, node.centre) <= own) {
                        return false;
                    }
                }
                return true;
            }
        };

        // The `wanted` cells of the lowest score that hang together with the one at `anchor`. With `whole`,
        // the shape is drawn as if the ground were empty and given up unless every cell of it may be taken;
        // else it grows round what is in the way. Empty when it does not fit.
        template <class Score>
        std::vector<std::int32_t> grow(const Ground& ground, std::int32_t player, Point anchor,
                                       std::size_t wanted, bool whole, const Score& score) {
            const Plan& plan = ground.plan;
            const std::int32_t x0 = anchor.x / kCellSub;
            const std::int32_t y0 = anchor.y / kCellSub;
            const auto legal = [&](std::int32_t x, std::int32_t y) {
                return ground.inside(x, y) && ground.takes(player, y * plan.cellsWide + x);
            };
            std::vector<std::int32_t> cells;
            if (!legal(x0, y0)) {
                return cells;
            }
            std::set<std::tuple<std::int32_t, std::int32_t, std::int32_t>> front{{0, y0, x0}};
            std::set<std::pair<std::int32_t, std::int32_t>> seen{{y0, x0}};
            while (!front.empty() && cells.size() < wanted) {
                const auto [rank, y, x] = *front.begin();
                front.erase(front.begin());
                if (!legal(x, y)) {
                    return {};
                }
                cells.push_back(y * plan.cellsWide + x);
                for (const auto& [nx, ny] :
                     {std::pair{x - 1, y}, std::pair{x + 1, y}, std::pair{x, y - 1}, std::pair{x, y + 1}}) {
                    if ((!whole && !legal(nx, ny)) || !seen.insert({ny, nx}).second) {
                        continue;
                    }
                    const Point at{nx * kCellSub + kCellSub / 2, ny * kCellSub + kCellSub / 2};
                    front.insert({score(at, nx, ny), ny, nx});
                }
            }
            if (cells.size() < wanted) {
                cells.clear();
            }
            return cells;
        }

        enum class Shape : std::uint8_t { Bean, Lens, Strip };

        // A bean (a bent oval) or a lens (pointed ends) of about `tiles` about `anchor`.
        std::vector<std::int32_t> oval(const Ground& ground, core::RandomStream& random, std::int32_t player,
                                       Point anchor, std::int32_t tiles, Shape shape) {
            const std::int32_t aspect = random.between(12, 34); // length to width, tenths
            // The half width of an oval of that area and aspect: pi w w aspect = tiles.
            const auto wide = static_cast<std::int32_t>(
                core::isqrt(static_cast<std::uint64_t>(tiles * 100 / (31 * aspect / 10 * 10))));
            const std::int64_t half = std::max(wide, 2) * kSub;
            const std::int64_t length = half * aspect / 10;
            const Point axis = stepAt(random.below(64), 4096);
            const std::int64_t bend = shape == Shape::Bean ? half * random.between(-140, 140) / 100 : 0;
            // A lens is what two equal discs share; their centres stand this far to its sides.
            const std::int64_t apart = (length * length - half * half) / (2 * half);
            const auto salt = static_cast<std::uint32_t>(random.below(1 << 30));
            return grow(ground, player, anchor, static_cast<std::size_t>((tiles + kCellArea - 1) / kCellArea),
                        true, [&](Point at, std::int32_t x, std::int32_t y) {
                            const std::int64_t dx = at.x - anchor.x;
                            const std::int64_t dy = at.y - anchor.y;
                            const std::int64_t u = (dx * axis.x + dy * axis.y) / 4096;
                            std::int64_t v = (dy * axis.x - dx * axis.y) / 4096;
                            std::int64_t score = 0;
                            if (shape == Shape::Lens) {
                                const std::int64_t far = std::abs(v) + apart;
                                const std::int64_t radius = half + apart;
                                score = (u * u + far * far) * 1000 / (radius * radius);
                            } else {
                                const std::int64_t along = u * u * 1000 / (length * length);
                                v -= bend * (along - 400) / 1000;
                                score = along + v * v * 1000 / (half * half);
                            }
                            return static_cast<std::int32_t>(score) +
                                   static_cast<std::int32_t>(noise(salt, x >> 1, y >> 1) % 120);
                        });
        }

        // A band that follows the south face of rock, or of the mines' free ground, thick in the middle.
        // `from` is its first cell.
        std::vector<std::int32_t> strip(const Ground& ground, core::RandomStream& random, std::int32_t player,
                                        std::int32_t from, std::int32_t tiles) {
            const Plan& plan = ground.plan;
            const std::int32_t wanted = (tiles + kCellArea - 1) / kCellArea;
            // Shorter for a smaller band, so that it keeps its depth.
            const std::int32_t columns = std::clamp(random.between(13, 21) * (wanted + 40) / 133, 5, 21);
            const std::int32_t step = random.below(2) == 0 ? 1 : -1;
            const auto face = [&](std::int32_t x, std::int32_t y) {
                if (!ground.inside(x, y) || !ground.inside(x, y - 1) ||
                    !ground.takes(player, y * plan.cellsWide + x)) {
                    return false;
                }
                const auto above = static_cast<std::size_t>((y - 1) * plan.cellsWide + x);
                return plan.cells[above].closed != Closed::None || ground.use[above] == Use::Apron;
            };
            std::int32_t x = from % plan.cellsWide;
            std::int32_t y = from / plan.cellsWide;
            if (!face(x, y)) {
                return {};
            }
            std::int32_t weights = 0;
            const auto weight = [&](std::int32_t i) { return 4 * (i + 1) * (columns - i) + columns * 2; };
            for (std::int32_t i = 0; i < columns; ++i) {
                weights += weight(i);
            }
            std::vector<std::int32_t> cells;
            std::int32_t done = 0;
            std::int32_t sum = 0;
            for (std::int32_t i = 0; i < columns; ++i, x += step) {
                bool found = false;
                for (const std::int32_t d : {0, -1, 1, -2, 2}) {
                    if (face(x, y + d)) {
                        y += d;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    return {};
                }
                sum += weight(i);
                const std::int32_t upTo = wanted * sum / weights;
                for (std::int32_t k = 0; k < upTo - done; ++k) {
                    if (!ground.inside(x, y + k) || !ground.takes(player, (y + k) * plan.cellsWide + x)) {
                        return {};
                    }
                    cells.push_back((y + k) * plan.cellsWide + x);
                }
                done = upTo;
            }
            return cells;
        }

        // A lobed patch: the union of three discs, its edge roughened by `ragged` thousandths of a radius.
        std::vector<std::int32_t> lobed(const Ground& ground, core::RandomStream& random, std::int32_t player,
                                        Point anchor, std::int32_t tiles, bool whole, std::uint32_t ragged) {
            struct Lobe {
                Point at;
                std::int32_t radius;
            };
            const auto unit = static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(tiles / 5)));
            std::array<Lobe, 3> lobes{};
            for (std::size_t i = 0; i < lobes.size(); ++i) {
                Point off{};
                if (i > 0) {
                    const std::int32_t heading = random.below(64);
                    off = stepAt(heading, random.between(unit, 2 * unit) * kSub);
                }
                lobes[i] = {{anchor.x + off.x, anchor.y + off.y},
                            std::max(random.between(unit * 2 / 3, unit * 3 / 2), 2) * kSub};
            }
            const auto salt = static_cast<std::uint32_t>(random.below(1 << 30));
            return grow(ground, player, anchor, static_cast<std::size_t>((tiles + kCellArea - 1) / kCellArea),
                        whole, [&](Point at, std::int32_t x, std::int32_t y) {
                            std::int32_t least = 1'000'000;
                            for (const Lobe& lobe : lobes) {
                                least = std::min(least, distanceSub(at, lobe.at) * 1000 / lobe.radius);
                            }
                            return least + static_cast<std::int32_t>(noise(salt, x, y) % ragged);
                        });
        }

        void claim(Ground& ground, std::span<const std::int32_t> cells, Use use) {
            for (const std::int32_t c : cells) {
                ground.use[static_cast<std::size_t>(c)] = use;
            }
        }

        Point middleOf(const Plan& plan, std::span<const std::int32_t> cells) {
            std::int64_t x = 0;
            std::int64_t y = 0;
            for (const std::int32_t c : cells) {
                const Point at = cellCentre(plan, c);
                x += at.x;
                y += at.y;
            }
            const auto count = static_cast<std::int64_t>(std::max<std::size_t>(cells.size(), 1));
            return {static_cast<std::int32_t>(x / count), static_cast<std::int32_t>(y / count)};
        }

        // The cells and the open ground next to them that nothing else has taken.
        std::vector<std::int32_t> withRim(const Ground& ground, std::vector<std::int32_t> cells) {
            std::vector<std::uint8_t> in(ground.plan.cells.size(), 0);
            for (const std::int32_t c : cells) {
                in[static_cast<std::size_t>(c)] = 1;
            }
            const std::size_t core = cells.size();
            for (std::size_t i = 0; i < core; ++i) {
                forNeighbours(ground.plan, cells[i], [&](std::int32_t next, bool) {
                    const auto n = static_cast<std::size_t>(next);
                    if (in[n] == 0 && ground.use[n] == Use::None) {
                        in[n] = 1;
                        cells.push_back(next);
                    }
                });
            }
            return cells;
        }

        bool anyWithin(const Plan& plan, std::span<const std::int32_t> cells, Point storehouse,
                       std::int32_t tiles) {
            return std::ranges::any_of(
                cells, [&](std::int32_t c) { return within(cellCentre(plan, c), storehouse, tiles); });
        }

        // The ground below the mine feet, which nothing may take.
        std::vector<std::int32_t> layApron(Ground& ground, const Foot& foot) {
            const Plan& plan = ground.plan;
            const auto& [west, east] = foot;
            std::vector<std::int32_t> cells;
            for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                const Point at = cellCentre(plan, c);
                if (at.x < west.x || at.x > east.x ||
                    plan.cells[static_cast<std::size_t>(c)].closed != Closed::None) {
                    continue;
                }
                const std::int32_t south =
                    west.y + static_cast<std::int32_t>(std::int64_t{east.y - west.y} * (at.x - west.x) /
                                                       std::max(east.x - west.x, 1));
                if (at.y > south - kSub && at.y <= south + kApron * kSub) {
                    cells.push_back(c);
                }
            }
            claim(ground, cells, Use::Apron);
            return cells;
        }

        // Whether any of the cells is next to a deposit, which would merge the two into one patch.
        bool touchesDeposit(const Ground& ground, std::span<const std::int32_t> cells) {
            return std::ranges::any_of(cells, [&](std::int32_t c) {
                bool touches = false;
                forNeighbours(ground.plan, c, [&](std::int32_t next, bool) {
                    touches = touches || ground.use[static_cast<std::size_t>(next)] == Use::Deposit;
                });
                return touches;
            });
        }

        // A start's coal in one to four patches, each of its own shape and within reach of a foot, claimed
        // as they are laid; the first right beside the storehouse if `beside` and it can. Empty, with nothing
        // claimed, when it fits nowhere whole.
        std::vector<std::int32_t> layCoal(Ground& ground, std::int32_t player, std::int32_t layout,
                                          std::span<const Foot> feet, std::int32_t tiles, bool beside) {
            const Plan& plan = ground.plan;
            core::RandomStream random = stream(plan, 9, layout * 256 + player * 16);
            // Coal behind the mines' rock would be far round from them, so it counts from their south only.
            const auto near = [&](Point at, std::int32_t tilesAway) {
                return std::ranges::any_of(feet, [&](const Foot& f) {
                    return at.y > std::min(f.first.y, f.second.y) && footDistance(f, at) <= tilesAway * kSub;
                });
            };
            const auto reaches = [&](std::int32_t c, std::int32_t tilesAway) {
                return near(cellCentre(plan, c), tilesAway);
            };
            std::vector<std::int32_t> anchors;
            for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                if (reaches(c, kCoalToFoot + 14) && ground.takes(player, c)) {
                    anchors.push_back(c);
                }
            }
            if (anchors.empty()) {
                return {};
            }
            const std::int32_t character = random.below(1000);
            const std::int32_t wished = character < 350 ? 1 : character < 800 ? 2 : 3;
            const std::vector<Use> before = ground.use;
            // Close to a foot, and only where the start is too tight for that twice as far from one. The
            // wished number of patches first, then more and smaller ones, which find room between the ways.
            for (const std::int32_t toFoot : {kCoalToFoot, 2 * kCoalToFoot}) {
                for (std::int32_t turn = 0; turn < kCoalPatches; ++turn) {
                    const std::int32_t patches =
                        turn <= kCoalPatches - wished ? wished + turn : kCoalPatches - turn;
                    std::array<std::int32_t, kCoalPatches> shares{};
                    std::int32_t whole = 0;
                    for (std::int32_t i = 0; i < patches; ++i) {
                        shares[static_cast<std::size_t>(i)] = random.between(3, 7);
                        whole += shares[static_cast<std::size_t>(i)];
                    }
                    std::vector<std::int32_t> coal;
                    std::int32_t left = tiles;
                    std::int32_t laid = 0;
                    for (; laid < patches; ++laid) {
                        const std::int32_t size =
                            laid + 1 == patches ? left
                                                : tiles * shares[static_cast<std::size_t>(laid)] / whole;
                        const std::int32_t first = random.below(3);
                        std::vector<std::int32_t> cells;
                        for (std::int32_t draw = 0; draw < kCoalDraws && cells.empty(); ++draw) {
                            const auto shape = static_cast<Shape>((first + draw * 3 / kCoalDraws) % 3);
                            const std::int32_t anchor = anchors[static_cast<std::size_t>(
                                random.below(static_cast<std::int32_t>(anchors.size())))];
                            cells = shape == Shape::Strip
                                        ? strip(ground, random, player, anchor, size)
                                        : oval(ground, random, player, cellCentre(plan, anchor), size, shape);
                            const bool close = beside && laid == 0 && draw < kCoalDraws / 2;
                            if (!cells.empty() &&
                                (std::ranges::none_of(cells,
                                                      [&](std::int32_t c) { return reaches(c, toFoot); }) ||
                                 !near(middleOf(plan, cells), toFoot + 12) || touchesDeposit(ground, cells) ||
                                 (close && !anyWithin(plan, cells, ground.home(player), kBeside)))) {
                                cells.clear();
                            }
                        }
                        if (cells.empty()) {
                            break;
                        }
                        claim(ground, cells, Use::Deposit);
                        coal.insert(coal.end(), cells.begin(), cells.end());
                        left -= size;
                    }
                    if (laid == patches) {
                        return coal;
                    }
                    ground.use = before;
                }
            }
            return {};
        }

        // Where a quarter of one side begins: `near`..`far` tiles out; `side` -1 is any.
        Point anchorAt(core::RandomStream& random, Point home, std::int32_t side, std::int32_t near,
                       std::int32_t far) {
            const std::int32_t heading =
                side < 0 ? random.below(64) : kSides[static_cast<std::size_t>(side)] + random.between(-7, 7);
            const Point step = stepAt(heading, random.between(near, far) * kSub);
            return {std::max(home.x + step.x, 0), std::max(home.y + step.y, 0)};
        }

        struct Parts {
            std::vector<std::int32_t> stone;
            std::vector<std::int32_t> wood;
            std::vector<std::int32_t> fields;
        };

        // Stone, wood and fields on the given sides of the storehouse; the parts that fit nowhere are empty.
        Parts laySides(Ground& ground, core::RandomStream& random, std::int32_t player,
                       const std::array<std::int32_t, 3>& sides, std::int32_t stoneTiles, bool stoneBeside) {
            Parts parts;
            const Point home = ground.home(player);
            const Plan& plan = ground.plan;
            for (std::int32_t draw = 0; draw < 2 * kSideDraws && parts.stone.empty(); ++draw) {
                const bool close = stoneBeside && draw < kSideDraws;
                const Point at = anchorAt(random, home, sides[0], 8, close ? 12 : 18);
                std::vector<std::int32_t> cells = lobed(ground, random, player, at, stoneTiles, true, 450);
                if (!cells.empty() && (!close || anyWithin(plan, cells, home, kBeside))) {
                    parts.stone = std::move(cells);
                }
            }
            claim(ground, parts.stone, Use::Deposit);
            const std::int32_t wood = random.between(150, 300);
            for (std::int32_t draw = 0; draw < kSideDraws && parts.wood.empty(); ++draw) {
                const Point at = anchorAt(random, home, sides[1], 13, 25);
                parts.wood = lobed(ground, random, player, at, wood, false, 350);
            }
            claim(ground, parts.wood, Use::Wood);
            const std::int32_t fields = random.between(400, 480);
            for (std::int32_t draw = 0; draw < kSideDraws && parts.fields.empty(); ++draw) {
                const Point at = anchorAt(random, home, sides[2], 14, 26);
                parts.fields = lobed(ground, random, player, at, fields, false, 120);
            }
            claim(ground, parts.fields, Use::Fields);
            return parts;
        }

        // Every way to give stone, wood and fields a side each, the ones that leave the north to the mines
        // first, and those another start has last.
        std::vector<std::array<std::int32_t, 3>>
        arrangements(core::RandomStream& random, std::span<const std::array<std::int32_t, 3>> used) {
            std::vector<std::tuple<std::int32_t, std::int32_t, std::array<std::int32_t, 3>>> ranked;
            for (std::int32_t stone = 0; stone < 4; ++stone) {
                for (std::int32_t wood = 0; wood < 4; ++wood) {
                    for (std::int32_t fields = 0; fields < 4; ++fields) {
                        if (stone == wood || stone == fields || wood == fields) {
                            continue;
                        }
                        const std::array<std::int32_t, 3> sides{stone, wood, fields};
                        const std::int32_t rank =
                            2 * static_cast<std::int32_t>(std::ranges::count(used, sides)) +
                            (stone == 3 || wood == 3 || fields == 3 ? 1 : 0);
                        ranked.emplace_back(rank, random.below(1 << 20), sides);
                    }
                }
            }
            std::ranges::sort(ranked);
            std::vector<std::array<std::int32_t, 3>> out;
            for (const auto& entry : ranked) {
                out.push_back(std::get<2>(entry));
            }
            return out;
        }

        // The ground each settlement's town can spread over: from the storehouse round rock, water and
        // deposits, by steps of two cells by two, so that no passage is under 4 tiles.
        std::vector<Town> measureTowns(const Ground& ground) {
            const Plan& plan = ground.plan;
            const std::int32_t wide = plan.cellsWide;
            const auto open = [&](std::int32_t x, std::int32_t y) {
                if (!ground.inside(x, y)) {
                    return false;
                }
                const auto i = static_cast<std::size_t>(y * wide + x);
                return plan.cells[i].closed == Closed::None && ground.use[i] != Use::Deposit;
            };
            const auto block = [&](std::int32_t x, std::int32_t y) {
                return open(x, y) && open(x + 1, y) && open(x, y + 1) && open(x + 1, y + 1);
            };
            std::vector<Town> towns;
            for (std::int32_t p = 0; p < plan.settings.players; ++p) {
                const Point home = ground.home(p);
                std::vector<std::int32_t> walk(plan.cells.size(), 1'000'000); // tenths of a tile, by block
                std::vector<std::uint8_t> reached(plan.cells.size(), 0);
                std::set<std::pair<std::int32_t, std::int32_t>> front;
                const auto offer = [&](std::int32_t x, std::int32_t y, std::int32_t spent) {
                    const auto i = static_cast<std::size_t>(y * wide + x);
                    if (spent <= kRoomWalk * 10 && spent < walk[i]) {
                        walk[i] = spent;
                        front.insert({spent, y * wide + x});
                    }
                };
                const std::int32_t hx = home.x / kCellSub;
                const std::int32_t hy = home.y / kCellSub;
                for (std::int32_t dy = -1; dy <= 0; ++dy) {
                    for (std::int32_t dx = -1; dx <= 0; ++dx) {
                        if (block(hx + dx, hy + dy)) {
                            offer(hx + dx, hy + dy, 0);
                        }
                    }
                }
                while (!front.empty()) {
                    const auto [spent, cell] = *front.begin();
                    front.erase(front.begin());
                    if (spent > walk[static_cast<std::size_t>(cell)]) {
                        continue;
                    }
                    const std::int32_t x = cell % wide;
                    const std::int32_t y = cell / wide;
                    for (const std::int32_t c : {cell, cell + 1, cell + wide, cell + wide + 1}) {
                        reached[static_cast<std::size_t>(c)] = 1;
                    }
                    for (std::int32_t dy = -1; dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            const bool diagonal = dx != 0 && dy != 0;
                            if ((dx == 0 && dy == 0) || !block(x + dx, y + dy) ||
                                (diagonal && (!block(x + dx, y) || !block(x, y + dy)))) {
                                continue;
                            }
                            offer(x + dx, y + dy, spent + (diagonal ? 28 : 20));
                        }
                    }
                }
                Town town;
                for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                    const auto i = static_cast<std::size_t>(c);
                    if (reached[i] == 0 || ground.use[i] == Use::Wood) {
                        continue;
                    }
                    const Point at = cellCentre(plan, c);
                    const std::int32_t own = distanceSub(at, home);
                    if (std::ranges::any_of(plan.nodes, [&](const Node& node) {
                            return node.kind == NodeKind::Settlement && node.player != p &&
                                   distanceSub(at, node.centre) <= own;
                        })) {
                        continue;
                    }
                    town.cells.push_back(c);
                    town.tiles += kCellArea;
                    town.fieldTiles += ground.use[i] == Use::Fields ? kCellArea : 0;
                }
                towns.push_back(std::move(town));
            }
            return towns;
        }

        bool roomEnough(std::span<const Town> towns) {
            std::int64_t sum = 0;
            std::int32_t least = 1'000'000;
            for (const Town& town : towns) {
                const std::int32_t counted = std::min(town.tiles, kAmpleRoom);
                sum += counted;
                least = std::min(least, counted);
            }
            return least >= kLeastRoom &&
                   std::int64_t{least} * 5 * static_cast<std::int64_t>(towns.size()) >= sum * 4;
        }

        std::int32_t leastRoom(std::span<const Town> towns) {
            std::int32_t least = 1'000'000;
            for (const Town& town : towns) {
                least = std::min(least, town.tiles);
            }
            return least;
        }

        // One layout of every start's parts, added to the plan's deposits and quarters; why it could not be
        // laid, or nothing.
        const char* layStarts(Work& work, const Numbers& numbers, Ground& ground, std::int32_t layout) {
            Plan& plan = work.plan;
            const std::int32_t players = plan.settings.players;
            std::vector<std::vector<Foot>> feet(static_cast<std::size_t>(players));
            for (const Deposit& deposit : plan.deposits) {
                feet[static_cast<std::size_t>(deposit.player)].emplace_back(deposit.at, deposit.end);
            }
            std::vector<std::vector<std::int32_t>> industry(static_cast<std::size_t>(players));
            for (std::int32_t p = 0; p < players; ++p) {
                for (const Foot& foot : feet[static_cast<std::size_t>(p)]) {
                    const std::vector<std::int32_t> apron = layApron(ground, foot);
                    std::vector<std::int32_t>& own = industry[static_cast<std::size_t>(p)];
                    own.insert(own.end(), apron.begin(), apron.end());
                }
            }

            // All coal first: it is the largest deposit and has the least choice of ground.
            const auto beside = [&](std::int32_t p) {
                const Home& home = work.homes[static_cast<std::size_t>(p)];
                // A range never comes as close as a mountain of the start's own.
                return home.beside == Beside::Mountain && !home.raised ? Beside::Stone : home.beside;
            };
            const auto addDeposit = [&](DepositKind kind, std::int32_t p, std::vector<std::int32_t> cells) {
                const Point middle = middleOf(plan, cells);
                plan.deposits.push_back(
                    {.kind = kind, .player = p, .at = middle, .end = middle, .cells = std::move(cells)});
            };
            const auto addQuarter = [&](QuarterKind kind, std::int32_t p, std::vector<std::int32_t> cells) {
                const Point middle = middleOf(plan, cells);
                plan.quarters.push_back(
                    {.kind = kind, .settlement = p, .centre = middle, .cells = std::move(cells)});
            };
            for (std::int32_t p = 0; p < players; ++p) {
                std::vector<std::int32_t> coal = layCoal(ground, p, layout, feet[static_cast<std::size_t>(p)],
                                                         numbers.coalTiles, beside(p) == Beside::Coal);
                if (coal.empty()) {
                    return "stage 9: no ground for coal";
                }
                std::vector<std::int32_t> own = industry[static_cast<std::size_t>(p)];
                own.insert(own.end(), coal.begin(), coal.end());
                addDeposit(DepositKind::Coal, p, std::move(coal));
                addQuarter(QuarterKind::Industrial, p, std::move(own));
            }

            std::vector<std::array<std::int32_t, 3>> used;
            for (std::int32_t p = 0; p < players; ++p) {
                core::RandomStream random = stream(plan, 9, layout * 256 + p * 16 + 1);
                const bool stoneBeside = beside(p) == Beside::Stone;
                const std::vector<Use> before = ground.use;
                Parts parts;
                std::array<std::int32_t, 3> taken{-1, -1, -1};
                for (const std::array<std::int32_t, 3>& sides : arrangements(random, used)) {
                    ground.use = before;
                    parts = laySides(ground, random, p, sides, numbers.stoneTiles, stoneBeside);
                    if (!parts.stone.empty() && !parts.wood.empty() && !parts.fields.empty()) {
                        taken = sides;
                        break;
                    }
                }
                if (taken[0] < 0) {
                    // No arrangement fits whole, so each part takes whatever side it can.
                    ground.use = before;
                    parts = laySides(ground, random, p, taken, numbers.stoneTiles, stoneBeside);
                }
                used.push_back(taken);
                if (parts.stone.empty() || parts.wood.empty()) {
                    return parts.stone.empty() ? "stage 9: no ground for stone"
                                               : "stage 9: no ground for the wood";
                }
                addQuarter(QuarterKind::Stone, p, withRim(ground, parts.stone));
                addDeposit(DepositKind::Stone, p, std::move(parts.stone));
                addQuarter(QuarterKind::Wood, p, std::move(parts.wood));
                if (!parts.fields.empty()) {
                    addQuarter(QuarterKind::Fields, p, std::move(parts.fields));
                }
            }
            return nullptr;
        }

    }

    bool layQuarters(Work& work, const Numbers& numbers, std::span<const std::uint8_t> keepFree) {
        Plan& plan = work.plan;
        // A start's parts stay on its own side of the lines, so no crossing joins two areas here.
        std::vector<Cell> open = plan.cells;
        for (const Crossing& crossing : plan.crossings) {
            for (const std::int32_t c : crossing.cells) {
                plan.cells[static_cast<std::size_t>(c)].closed = Closed::Line;
            }
        }
        const std::vector<std::int32_t> area = openAreas(plan);
        plan.cells = std::move(open);
        const std::vector<Deposit> mines = plan.deposits;
        // Where deposits lie decides how far a town spreads, so several layouts are tried: the first that
        // leaves every town its room, else the one whose tightest town has the most.
        std::vector<Deposit> deposits;
        std::vector<Quarter> quarters;
        std::vector<Town> towns;
        const char* failure = nullptr;
        for (std::int32_t layout = 0; layout < kLayouts; ++layout) {
            Ground ground{.plan = plan,
                          .keepFree = keepFree,
                          .area = area,
                          .use = std::vector<Use>(plan.cells.size(), Use::None)};
            plan.deposits = mines;
            plan.quarters.clear();
            if (const char* why = layStarts(work, numbers, ground, layout)) {
                failure = why;
                continue;
            }
            std::vector<Town> measured = measureTowns(ground);
            const bool enough = roomEnough(measured);
            if (towns.empty() || enough || leastRoom(measured) > leastRoom(towns)) {
                deposits = plan.deposits;
                quarters = plan.quarters;
                towns = std::move(measured);
            }
            if (enough) {
                break;
            }
        }
        if (towns.empty()) {
            plan.deposits = mines;
            plan.quarters.clear();
            plan.failures.emplace_back(failure);
            return false;
        }
        plan.deposits = std::move(deposits);
        plan.quarters = std::move(quarters);
        plan.towns = std::move(towns);
        const auto players = static_cast<std::ptrdiff_t>(plan.settings.players);
        if (std::ranges::count(plan.quarters, QuarterKind::Fields, &Quarter::kind) < players) {
            plan.notes.emplace_back("fields left out: no open ground");
        }
        if (!roomEnough(plan.towns)) {
            plan.failures.emplace_back("stage 9: not enough room for a town");
            return false;
        }
        return true;
    }

}
