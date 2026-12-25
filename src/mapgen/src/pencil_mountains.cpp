#include "pencil_work.hpp"

#include <algorithm>
#include <cstdlib>

namespace kr::mapgen::pencil::detail {

    namespace {

        constexpr std::int32_t kOffSettlements = 24; // of what reaches beyond the feet
        constexpr std::int32_t kOffSouth = 16;       // of the same, south of the start's own storehouse
        constexpr std::int32_t kOffLines = 6;
        constexpr std::int32_t kOffMasses = 3; // cells
        constexpr std::int32_t kOffBoxes = 6;

        struct Foot {
            std::int32_t player = 0;
            std::int32_t side = 0; // 0 iron, 1 gold, -1 both, iron at the end `ironWest` says
            std::int32_t west = 0; // tiles
            std::int32_t east = 0;
            std::int32_t south = 0;
        };

        // One mountain before it is put on the grid.
        struct Body {
            std::vector<Foot> feet;
            std::vector<std::uint8_t> solid;    // cells above the feet
            std::vector<std::uint8_t> extended; // cells that may be dropped where they do not fit
        };

        Point tiles(std::int32_t x, std::int32_t y) {
            return {x * kSub, y * kSub};
        }

        // Marks in `into` the cells a stroke of rock covers.
        void stroke(const Plan& plan, const Line& line, std::vector<std::uint8_t>& into) {
            for (const Sample& sample : samplesOf(line)) {
                const std::int32_t reach = sample.half / (kCellTiles * kSub) + 1;
                for (std::int32_t dy = -reach; dy <= reach; ++dy) {
                    for (std::int32_t dx = -reach; dx <= reach; ++dx) {
                        const std::int32_t x = sample.at.x / (kCellTiles * kSub) + dx;
                        const std::int32_t y = sample.at.y / (kCellTiles * kSub) + dy;
                        if (x < 0 || y < 0 || x >= plan.cellsWide || y >= plan.cellsHigh) {
                            continue;
                        }
                        const std::int32_t c = y * plan.cellsWide + x;
                        if (distanceSub(cellCentre(plan, c), sample.at) <= sample.half) {
                            into[static_cast<std::size_t>(c)] = 1;
                        }
                    }
                }
            }
        }

        // The straight foot and the rock above it, rising to one or two summits, so that no two backs are
        // alike.
        void standOn(const Plan& plan, core::RandomStream& random, const Foot& foot, std::int32_t thick,
                     Body& body) {
            const std::int32_t high = std::min(thick + 1, 11);
            const std::array<std::int32_t, 2> summits{random.between(foot.west, foot.east),
                                                      random.between(foot.west, foot.east)};
            std::int32_t ragged = 0;
            for (std::int32_t x = foot.west / kCellTiles; x * kCellTiles + 1 < foot.east; ++x) {
                if ((x - foot.west / kCellTiles) % 2 == 0) {
                    ragged = random.between(0, 2);
                }
                const std::int32_t at = x * kCellTiles + 1;
                const std::int32_t away = std::min(std::abs(at - summits[0]), std::abs(at - summits[1]));
                const std::int32_t deep = std::max(high - away / 3 - ragged, 5);
                for (std::int32_t y = 0; y < plan.cellsHigh; ++y) {
                    const std::int32_t middle = y * kCellTiles + 1;
                    if (x >= 0 && x < plan.cellsWide && middle <= foot.south && middle >= foot.south - deep) {
                        body.solid[static_cast<std::size_t>(y * plan.cellsWide + x)] = 1;
                    }
                }
            }
        }

        // A tapering end that runs on from a foot, turning north or south as the map's mountains do.
        void wing(const Plan& plan, core::RandomStream& random, const Foot& foot, bool westward,
                  std::int32_t thick, Body& body) {
            const Intent& intent = plan.intent;
            // From no end at all to twice the map's reach, so that one mountain is a massif, another a long
            // arm to one side.
            const std::int32_t length =
                (intent.mountainReach + random.between(-6, 10)) * random.between(0, 200) / 100;
            if (length < 5) {
                return;
            }
            const std::int32_t bend = intent.mountainBend + random.between(-10, 10);
            const std::int32_t ahead = westward ? 32 : 0;
            const std::int32_t turn = westward ? -bend : bend;
            const Point from = tiles(westward ? foot.west + 3 : foot.east - 3, foot.south - thick / 2);
            const Point first = stepAt(ahead + turn / 2, (length / 2 + 3) * kSub);
            const Point mid{from.x + first.x, from.y + first.y};
            const Point second = stepAt(ahead + turn * 3 / 2, (length / 2) * kSub);
            const Point end{mid.x + second.x, mid.y + second.y};
            stroke(plan,
                   {.kind = LineKind::Range,
                    .points = {from, mid, end},
                    .widths = {thick - 2, std::clamp(thick - 2 + random.between(-3, 2), 5, 11), 4}},
                   body.extended);
        }

        // A spur to the north off the back of the mountain.
        void arm(const Plan& plan, core::RandomStream& random, const Foot& foot, std::int32_t thick,
                 Body& body) {
            const Point from = tiles(random.between(foot.west + 2, foot.east - 2), foot.south - thick / 2);
            const std::int32_t heading = 48 + random.between(-9, 9);
            const Point step = stepAt(heading, (thick / 2 + random.between(8, 16)) * kSub);
            stroke(plan,
                   {.kind = LineKind::Range,
                    .points = {from, {from.x + step.x, from.y + step.y}},
                    .widths = {8, 4}},
                   body.extended);
        }

        // Whether rock beyond the feet may stand on a cell.
        bool fits(const Work& work, const Body& body, std::span<const std::vector<Sample>> lines,
                  std::int32_t cell) {
            const Plan& plan = work.plan;
            const Point at = cellCentre(plan, cell);
            // The ground south of a foot is where the mines are built.
            for (const Foot& foot : body.feet) {
                if (at.x >= foot.west * kSub && at.x <= foot.east * kSub && at.y > foot.south * kSub) {
                    return false;
                }
            }
            for (std::int32_t p = 0; p < plan.settings.players; ++p) {
                const Home& home = work.homes[static_cast<std::size_t>(p)];
                const bool own = std::ranges::any_of(body.feet, [&](const Foot& f) { return f.player == p; });
                // A start's own rock may stand by its storehouse, only not on the ground its troops take.
                // South of it, though, the town has its ground, which the mountain's ends must not close off.
                const std::int32_t away = distanceSub(at, home.centre);
                if (own ? onStartGround(at, home.centre) || (at.y > home.centre.y && away < kOffSouth * kSub)
                        : away < kOffSettlements * kSub) {
                    return false;
                }
                const Box apron = home.raised
                                      ? Box{home.box.x0, home.box.y0, home.box.x1, home.box.y1 + kOffBoxes}
                                      : Box{home.foot / kSub, home.centre.y / kSub - 44,
                                            home.foot / kSub + kIronFoot + kGoldFoot, home.centre.y / kSub};
                if (!own && (home.raised || home.served) && boxDistanceSub(at, apron) < kOffBoxes * kSub) {
                    return false;
                }
            }
            for (const std::vector<Sample>& line : lines) {
                if (edgeDistanceSub(line, at) < kOffLines * kSub) {
                    return false;
                }
            }
            const std::int32_t x = cell % plan.cellsWide;
            const std::int32_t y = cell / plan.cellsWide;
            for (std::int32_t dy = -kOffMasses; dy <= kOffMasses; ++dy) {
                for (std::int32_t dx = -kOffMasses; dx <= kOffMasses; ++dx) {
                    if (x + dx >= 0 && y + dy >= 0 && x + dx < plan.cellsWide && y + dy < plan.cellsHigh &&
                        plan.cells[static_cast<std::size_t>((y + dy) * plan.cellsWide + x + dx)].closed ==
                            Closed::Mass) {
                        return false;
                    }
                }
            }
            return true;
        }

        // Closes the body's cells: the rock above the feet, and what of the rest hangs together with it.
        void close(Work& work, const Body& body, std::span<const std::vector<Sample>> lines) {
            Plan& plan = work.plan;
            std::vector<std::uint8_t> state(plan.cells.size(), 0); // 1 wanted, 2 taken
            std::vector<std::int32_t> open;
            for (std::int32_t c = 0; c < static_cast<std::int32_t>(plan.cells.size()); ++c) {
                const auto i = static_cast<std::size_t>(c);
                if (plan.cells[i].closed != Closed::None) {
                    continue;
                }
                if (body.solid[i] != 0) {
                    state[i] = 2;
                    open.push_back(c);
                } else if (body.extended[i] != 0 && fits(work, body, lines, c)) {
                    state[i] = 1;
                }
            }
            while (!open.empty()) {
                const std::int32_t c = open.back();
                open.pop_back();
                const std::int32_t x = c % plan.cellsWide;
                for (const std::int32_t d : {x > 0 ? c - 1 : -1, x + 1 < plan.cellsWide ? c + 1 : -1,
                                             c - plan.cellsWide, c + plan.cellsWide}) {
                    if (d >= 0 && d < static_cast<std::int32_t>(state.size()) &&
                        state[static_cast<std::size_t>(d)] == 1) {
                        state[static_cast<std::size_t>(d)] = 2;
                        open.push_back(d);
                    }
                }
            }
            Mass mass{.kind = MassKind::Mountain, .settlement = body.feet.front().player};
            const auto index = static_cast<std::int32_t>(plan.masses.size());
            for (std::int32_t c = 0; c < static_cast<std::int32_t>(state.size()); ++c) {
                const auto i = static_cast<std::size_t>(c);
                if (state[i] == 2) {
                    plan.cells[i].closed = Closed::Mass;
                    plan.cells[i].owner = index;
                    mass.cells.push_back(c);
                }
            }
            plan.masses.push_back(std::move(mass));
        }

        // The northernmost row a foot of the home's box may take with its ore still in reach.
        std::int32_t southLeast(const Home& home) {
            const std::int32_t aside = std::abs(home.offset) + kMineBoxWide / 2 - 8;
            std::int32_t north = 0;
            while (oreInReach(aside, north + 1)) {
                ++north;
            }
            return home.centre.y / kSub - north;
        }

        // A foot for both of a player's mines, in the home's box.
        Foot wholeFoot(const Plan& plan, core::RandomStream& random, const Home& home, std::int32_t player) {
            const std::int32_t thick = std::clamp(plan.intent.rangeWidth, 8, 11);
            const std::int32_t west = home.box.x0 + 1;
            const std::int32_t least = std::max(home.box.y0 + thick, southLeast(home));
            return {.player = player,
                    .side = -1,
                    .west = west,
                    .east = west + kIronFoot + kGoldFoot,
                    .south = home.beside == Beside::Mountain
                                 ? home.box.y1
                                 : random.between(std::min(least, home.box.y1), home.box.y1)};
        }

        // Whether two homes' feet stand side by side near enough for one mountain.
        bool canShare(const Work& work, const Foot& a, const Foot& b,
                      std::span<const std::vector<Sample>> lines) {
            const Foot& west = a.west <= b.west ? a : b;
            const Foot& east = a.west <= b.west ? b : a;
            const std::int32_t gap = east.west - west.east;
            if (gap < 0 || gap > 32 || std::abs(east.south - west.south) > 14) {
                return false;
            }
            const Point from = tiles(west.east, west.south - 5);
            const Point to = tiles(east.west, east.south - 5);
            for (std::int32_t i = 0; i <= 8; ++i) {
                const Point at{from.x + (to.x - from.x) * i / 8, from.y + (to.y - from.y) * i / 8};
                if (std::ranges::any_of(lines,
                                        [&](const auto& l) { return edgeDistanceSub(l, at) < 12 * kSub; }) ||
                    std::ranges::any_of(work.homes, [&](const Home& home) {
                        return distanceSub(home.centre, at) < kOffSettlements * kSub;
                    })) {
                    return false;
                }
            }
            return true;
        }

    }

    void raiseMountains(Work& work, std::span<Feet> feet, std::span<const std::uint8_t> ironWest, bool lean) {
        Plan& plan = work.plan;
        const std::int32_t players = plan.settings.players;
        const std::int32_t teams = teamCount(plan.settings);
        std::vector<std::vector<Sample>> lines;
        for (const Line& line : plan.lines) {
            lines.push_back(samplesOf(line));
        }
        std::vector<std::uint8_t> done(static_cast<std::size_t>(players), 0);
        const auto home = [&](std::int32_t p) -> const Home& {
            return work.homes[static_cast<std::size_t>(p)];
        };
        const auto empty = [&] {
            return Body{.feet = {},
                        .solid = std::vector<std::uint8_t>(plan.cells.size(), 0),
                        .extended = std::vector<std::uint8_t>(plan.cells.size(), 0)};
        };
        const auto record = [&](const Foot& foot) {
            Feet& out = feet[static_cast<std::size_t>(foot.player)];
            const auto mass = static_cast<std::int32_t>(plan.masses.size());
            if (foot.side >= 0) {
                const auto s = static_cast<std::size_t>(foot.side);
                out.west[s] = foot.west;
                out.south[s] = foot.south;
                out.mass[s] = mass;
                return;
            }
            const bool iron = ironWest[static_cast<std::size_t>(foot.player)] != 0;
            out.west = {iron ? foot.west : foot.west + kGoldFoot, iron ? foot.west + kIronFoot : foot.west};
            out.south = {foot.south, foot.south};
            out.mass = {mass, mass};
        };

        for (std::int32_t p = 0; p < players; ++p) {
            if (!home(p).raised || done[static_cast<std::size_t>(p)] != 0) {
                continue;
            }
            core::RandomStream random = stream(plan, 3, 300 + p);
            // Each start's mountain is somewhat thinner or thicker than the map's, within what its box holds.
            const std::int32_t thick = std::clamp(plan.intent.rangeWidth + random.between(-1, 2), 8, 11);
            Body body = empty();
            if (plan.intent.mountainSplit) {
                // Two mountains side by side, each reaching away from the other.
                const bool iron = ironWest[static_cast<std::size_t>(p)] != 0;
                std::int32_t west = home(p).box.x0 + 1;
                for (std::int32_t i = 0; i < 2; ++i) {
                    const std::int32_t side = (i == 0) == iron ? 0 : 1;
                    const Foot foot{
                        .player = p,
                        .side = side,
                        .west = west,
                        .east = west + (side == 0 ? kIronFoot : kGoldFoot),
                        .south = random.between(
                            std::min(std::max(home(p).box.y0 + thick, southLeast(home(p))), home(p).box.y1),
                            home(p).box.y1)};
                    Body one = empty();
                    one.feet = {foot};
                    standOn(plan, random, foot, thick, one);
                    if (!lean) {
                        wing(plan, random, foot, i == 0, thick, one);
                    }
                    record(foot);
                    close(work, one, lines);
                    west = foot.east + kSplitGap;
                }
                continue;
            }

            body.feet = {wholeFoot(plan, random, home(p), p)};
            for (std::int32_t q = p + 1; q < players && !lean; ++q) {
                if (!home(q).raised || done[static_cast<std::size_t>(q)] != 0) {
                    continue;
                }
                const bool allies = p * teams / players == q * teams / players;
                core::RandomStream other = stream(plan, 3, 300 + q);
                const Foot foot = wholeFoot(plan, other, home(q), q);
                if (random.below(1000) < (allies ? 600 : 300) && canShare(work, body.feet[0], foot, lines)) {
                    body.feet.push_back(foot);
                    done[static_cast<std::size_t>(q)] = 1;
                    break;
                }
            }
            for (const Foot& foot : body.feet) {
                standOn(plan, random, foot, thick, body);
                record(foot);
            }
            if (body.feet.size() == 2) {
                const bool firstWest = body.feet[0].west < body.feet[1].west;
                const Foot& west = body.feet[firstWest ? 0 : 1];
                const Foot& east = body.feet[firstWest ? 1 : 0];
                stroke(plan,
                       {.kind = LineKind::Range,
                        .points = {tiles(west.east - 3, west.south - thick / 2),
                                   tiles(east.west + 3, east.south - thick / 2)},
                        .widths = {thick - 1, thick - 1}},
                       body.extended);
                if (!lean) {
                    wing(plan, random, west, true, thick, body);
                    wing(plan, random, east, false, thick, body);
                }
            } else if (!lean) {
                wing(plan, random, body.feet[0], true, thick, body);
                wing(plan, random, body.feet[0], false, thick, body);
            }
            if (!lean && random.below(1000) < plan.intent.mountainArm) {
                arm(plan, random, body.feet[0], thick, body);
            }
            close(work, body, lines);
        }
    }

}
