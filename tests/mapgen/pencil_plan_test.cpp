#include <kr/core/state_hasher.hpp>
#include <kr/mapgen/pencil_plan.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

using namespace kr::mapgen::pencil;
using kr::mapgen::kSub;
using kr::mapgen::Point;

namespace {

    std::uint64_t digest(const Plan& plan) {
        kr::core::StateHasher hash;
        const auto number = [&](auto value) { hash.add(static_cast<std::int64_t>(value)); };
        const auto point = [&](Point p) {
            number(p.x);
            number(p.y);
        };
        const auto numbers = [&](const auto& values) {
            number(values.size());
            for (const auto value : values) {
                number(value);
            }
        };
        number(plan.intent.lead);
        number(plan.intent.manner);
        number(plan.intent.firstKind);
        number(plan.intent.gapWidth);
        number(plan.intent.calm);
        number(plan.intent.rangeWidth);
        number(plan.intent.lineCount);
        number(plan.intent.mountainReach);
        number(plan.intent.mountainBend);
        number(plan.intent.mountainArm);
        number(plan.intent.mountainSplit);
        number(plan.spacing);
        number(plan.nodes.size());
        for (const Node& node : plan.nodes) {
            number(node.kind);
            point(node.centre);
            number(node.player);
            number(node.team);
        }
        number(plan.lines.size());
        for (const Line& line : plan.lines) {
            number(line.kind);
            number(line.points.size());
            for (const Point p : line.points) {
                point(p);
            }
            numbers(line.widths);
            number(line.ends[0]);
            number(line.ends[1]);
            number(line.joins);
        }
        number(plan.masses.size());
        for (const Mass& mass : plan.masses) {
            number(mass.kind);
            numbers(mass.cells);
            number(mass.settlement);
        }
        number(plan.deposits.size());
        for (const Deposit& deposit : plan.deposits) {
            number(deposit.kind);
            number(deposit.player);
            point(deposit.at);
            point(deposit.end);
            number(deposit.line);
            number(deposit.mass);
            numbers(deposit.cells);
        }
        number(plan.borders.size());
        for (const Border& border : plan.borders) {
            number(border.a);
            number(border.b);
            number(border.line);
            numbers(border.cells);
        }
        number(plan.cells.size());
        for (const Cell& cell : plan.cells) {
            number(cell.closed);
            number(cell.owner);
            number(cell.region);
        }
        number(plan.quarters.size());
        for (const Quarter& quarter : plan.quarters) {
            number(quarter.kind);
            number(quarter.settlement);
            point(quarter.centre);
            numbers(quarter.cells);
        }
        number(plan.towns.size());
        for (const Town& town : plan.towns) {
            number(town.tiles);
            number(town.fieldTiles);
            numbers(town.cells);
        }
        number(plan.failures.size());
        number(plan.notes.size());

        number(plan.intent.marsh);
        for (const Line& line : plan.lines) {
            number(line.task);
            number(line.parted);
            number(line.shields);
        }
        number(plan.crossings.size());
        for (const Crossing& crossing : plan.crossings) {
            number(crossing.line);
            number(crossing.kind);
            number(crossing.role);
            point(crossing.at);
            point(crossing.axis);
            number(crossing.width);
            numbers(crossing.cells);
        }
        number(plan.ways.size());
        for (const Way& way : plan.ways) {
            number(way.from);
            number(way.to);
            number(way.kind);
            number(way.role);
            number(way.longRoad);
            number(way.points.size());
            for (const Point p : way.points) {
                point(p);
            }
            numbers(way.crossings);
        }
        number(plan.routes.size());
        for (const Route& route : plan.routes) {
            number(route.role);
            number(route.from);
            number(route.to);
            numbers(route.ways);
        }
        numbers(plan.measures.home);
        numbers(plan.measures.outer);
        number(plan.attempt);
        numbers(plan.draws);
        return hash.value();
    }

    double apart(Point a, Point b) {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // Whether `to` is walked to from `from` over the open cells, none of them in `shut`.
    bool walks(const Plan& plan, Point from, Point to, const std::vector<std::int32_t>& shut) {
        const std::int32_t wide = plan.cellsWide;
        const auto cell = [&](Point p) {
            return p.y / (kCellTiles * kSub) * wide + p.x / (kCellTiles * kSub);
        };
        std::vector<std::uint8_t> closed(plan.cells.size(), 0);
        for (std::size_t c = 0; c < plan.cells.size(); ++c) {
            closed[c] = plan.cells[c].closed != Closed::None;
        }
        for (const std::int32_t c : shut) {
            closed[static_cast<std::size_t>(c)] = 1;
        }
        const auto open = [&](std::int32_t x, std::int32_t y) {
            return x >= 0 && y >= 0 && x < wide && y < plan.cellsHigh &&
                   closed[static_cast<std::size_t>(y * wide + x)] == 0;
        };
        std::vector<std::int32_t> left{cell(from)};
        closed[static_cast<std::size_t>(left.front())] = 1;
        while (!left.empty()) {
            const std::int32_t c = left.back();
            left.pop_back();
            if (c == cell(to)) {
                return true;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const std::int32_t x = c % wide + dx;
                    const std::int32_t y = c / wide + dy;
                    if (open(x, y) && (dx == 0 || dy == 0 || open(x, c / wide) || open(c % wide, y))) {
                        closed[static_cast<std::size_t>(y * wide + x)] = 1;
                        left.push_back(y * wide + x);
                    }
                }
            }
        }
        return false;
    }

}

TEST_CASE("pencil plan is the same for the same settings", "[mapgen]") {
    struct Recorded {
        Settings settings;
        std::uint64_t digest;
    };
    const std::array<Recorded, 3> recorded{
        {{{.seed = 1, .width = 128, .height = 128, .players = 2}, 0x1c72ba3ae35c777dULL},
         {{.seed = 2, .width = 192, .height = 144, .players = 4, .teams = 2}, 0xcbd36413577f8bc8ULL},
         {{.seed = 5, .width = 256, .height = 160, .players = 8}, 0xb7fe4f74fd2c8426ULL}}};
    for (const Recorded& r : recorded) {
        const Plan plan = composePlan(r.settings);
        CHECK(plan == composePlan(r.settings));
        CHECK(digest(plan) == r.digest);
    }
}

TEST_CASE("pencil plan keeps one owner per closed cell and ground for every deposit", "[mapgen]") {
    std::int32_t passed = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        const Plan plan = composePlan({.seed = seed, .width = 192, .height = 144, .players = 4, .teams = 2});
        if (!plan.failures.empty()) {
            continue;
        }
        ++passed;
        for (std::size_t m = 0; m < plan.masses.size(); ++m) {
            for (const std::int32_t c : plan.masses[m].cells) {
                const Cell& cell = plan.cells[static_cast<std::size_t>(c)];
                CHECK(cell.closed == Closed::Mass);
                CHECK(cell.owner == static_cast<std::int32_t>(m));
            }
        }
        std::vector<int> reserved(plan.cells.size(), 0);
        std::array<int, 4> fields{};
        for (const Deposit& deposit : plan.deposits) {
            ++fields[static_cast<std::size_t>(deposit.kind)];
            if (deposit.kind == DepositKind::Iron || deposit.kind == DepositKind::Gold) {
                CHECK((deposit.line >= 0) != (deposit.mass >= 0));
                continue;
            }
            CHECK_FALSE(deposit.cells.empty());
            for (const std::int32_t c : deposit.cells) {
                CHECK(plan.cells[static_cast<std::size_t>(c)].closed == Closed::None);
                CHECK(++reserved[static_cast<std::size_t>(c)] == 1);
            }
        }
        CHECK(fields == std::array<int, 4>{4, 4, 4, 4});
    }
    CHECK(passed > 0);
}

TEST_CASE("pencil plan gives every start whole deposits, clear ground and room", "[mapgen]") {
    std::int32_t passed = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        const Numbers numbers;
        const Plan plan = composePlan({.seed = seed, .width = 192, .height = 144, .players = 4, .teams = 2});
        if (!plan.failures.empty()) {
            continue;
        }
        ++passed;
        std::array<std::array<int, 4>, 4> found{};
        for (const Deposit& deposit : plan.deposits) {
            ++found[static_cast<std::size_t>(deposit.player)][static_cast<std::size_t>(deposit.kind)];
            if (deposit.cells.empty()) {
                continue;
            }
            const std::int32_t tiles =
                deposit.kind == DepositKind::Coal ? numbers.coalTiles : numbers.stoneTiles;
            CHECK(deposit.cells.size() * kCellTiles * kCellTiles >= static_cast<std::size_t>(tiles));
            const Point home = plan.nodes[static_cast<std::size_t>(deposit.player)].centre;
            for (const std::int32_t c : deposit.cells) {
                const std::int32_t x = c % plan.cellsWide * kCellTiles * kSub;
                const std::int32_t y = c / plan.cellsWide * kCellTiles * kSub;
                // Edge to edge from the storehouse and its troops, 4 tiles by 5.
                const std::int64_t dx =
                    std::max({0, home.x - 2 * kSub - (x + kCellTiles * kSub), x - (home.x + 2 * kSub)});
                const std::int64_t dy =
                    std::max({0, home.y - 2 * kSub - (y + kCellTiles * kSub), y - (home.y + 3 * kSub)});
                CHECK(dx * dx + dy * dy >= std::int64_t{9} * kSub * kSub);
            }
        }
        for (const auto& kinds : found) {
            CHECK(kinds == std::array<int, 4>{1, 1, 1, 1});
        }
        REQUIRE(plan.towns.size() == 4);
        for (const Town& town : plan.towns) {
            CHECK(town.tiles >= 1300);
        }
    }
    CHECK(passed > 0);
}

TEST_CASE("pencil plan stays inside long narrow maps", "[mapgen]") {
    for (const auto& [width, height] : {std::pair{256, 96}, std::pair{96, 256}}) {
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            const Plan plan = composePlan({.seed = seed, .width = width, .height = height, .players = 2});
            const auto inside = [&](Point p) {
                return p.x >= 0 && p.y >= 0 && p.x <= width * kSub && p.y <= height * kSub;
            };
            CHECK(plan.cells.size() == static_cast<std::size_t>(width / 2 * (height / 2)));
            for (const Line& line : plan.lines) {
                for (const Point p : line.points) {
                    CHECK(inside(p));
                }
            }
            for (const Node& node : plan.nodes) {
                CHECK(inside(node.centre));
            }
            for (const Deposit& deposit : plan.deposits) {
                CHECK(inside(deposit.at));
                CHECK(inside(deposit.end));
            }
        }
    }
}

TEST_CASE("pencil plan ways join every settlement and keep off the lines", "[mapgen]") {
    const std::array<Settings, 4> settings{{{.width = 128, .height = 128, .players = 2},
                                            {.width = 192, .height = 144, .players = 4, .teams = 2},
                                            {.width = 192, .height = 192, .players = 8, .teams = 2},
                                            {.width = 256, .height = 160, .players = 8}}};
    for (Settings one : settings) {
        for (one.seed = 1; one.seed <= 4; ++one.seed) {
            const Plan plan = composePlan(one);
            if (plan.ways.empty()) {
                continue;
            }
            CAPTURE(one.seed, one.players, one.width);

            std::vector<std::size_t> joined(plan.nodes.size());
            for (std::size_t n = 0; n < joined.size(); ++n) {
                joined[n] = n;
            }
            const auto root = [&](std::size_t n) {
                while (joined[n] != n) {
                    n = joined[n];
                }
                return n;
            };
            for (const Way& way : plan.ways) {
                REQUIRE_FALSE(way.points.empty());
                if (way.from >= 0) {
                    joined[root(static_cast<std::size_t>(way.from))] = root(static_cast<std::size_t>(way.to));
                }
            }
            for (std::size_t p = 1; p < static_cast<std::size_t>(one.players); ++p) {
                CHECK(root(p) == root(0));
            }

            // The cells of the crossings are open, so no point of a way may lie on a closed line.
            std::int32_t onLine = 0;
            for (const Way& way : plan.ways) {
                for (std::size_t i = 1; i < way.points.size(); ++i) {
                    const Point a = way.points[i - 1];
                    const Point b = way.points[i];
                    const std::int32_t steps = (std::abs(b.x - a.x) + std::abs(b.y - a.y)) / 4 + 1;
                    for (std::int32_t s = 0; s <= steps; ++s) {
                        const std::int32_t x = (a.x + (b.x - a.x) * s / steps) / (kCellTiles * kSub);
                        const std::int32_t y = (a.y + (b.y - a.y) * s / steps) / (kCellTiles * kSub);
                        const std::int32_t c = std::min(y, plan.cellsHigh - 1) * plan.cellsWide +
                                               std::min(x, plan.cellsWide - 1);
                        onLine += plan.cells[static_cast<std::size_t>(c)].closed == Closed::Line;
                    }
                }
            }
            CHECK(onLine == 0);
        }
    }
}

TEST_CASE("pencil plan stands each team together and all teams alike", "[mapgen]") {
    const std::array<Settings, 3> settings{{{.width = 192, .height = 144, .players = 4, .teams = 2},
                                            {.width = 192, .height = 192, .players = 8, .teams = 2},
                                            {.width = 256, .height = 256, .players = 12, .teams = 2}}};
    for (Settings one : settings) {
        for (one.seed = 1; one.seed <= 4; ++one.seed) {
            const Plan plan = composePlan(one);
            CAPTURE(one.seed, one.players);
            const auto players = static_cast<std::size_t>(one.players);
            REQUIRE(plan.nodes.size() >= players);
            const auto at = [&](std::size_t p) { return plan.nodes[p].centre; };
            const auto neighbours = [&](std::size_t a, std::size_t b) {
                for (std::size_t c = 0; c < players; ++c) {
                    if (c != a && c != b &&
                        std::pow(apart(at(a), at(c)), 2) + std::pow(apart(at(b), at(c)), 2) <
                            std::pow(apart(at(a), at(b)), 2) - 1) {
                        return false;
                    }
                }
                return true;
            };
            std::vector<double> spreads;
            for (std::int32_t team = 0; team < 2; ++team) {
                std::vector<std::size_t> members;
                for (std::size_t p = 0; p < players; ++p) {
                    if (plan.nodes[p].team == team) {
                        members.push_back(p);
                    }
                }
                std::vector<std::size_t> reached{members.front()};
                for (std::size_t i = 0; i < reached.size(); ++i) {
                    for (const std::size_t next : members) {
                        if (std::ranges::find(reached, next) == reached.end() &&
                            neighbours(reached[i], next)) {
                            reached.push_back(next);
                        }
                    }
                }
                CHECK(reached.size() == members.size());
                double sum = 0;
                for (std::size_t a = 0; a < members.size(); ++a) {
                    for (std::size_t b = a + 1; b < members.size(); ++b) {
                        sum += apart(at(members[a]), at(members[b]));
                    }
                }
                spreads.push_back(sum * 2 / static_cast<double>(members.size() * (members.size() - 1)));
            }
            const auto [least, most] = std::ranges::minmax(spreads);
            CHECK(most <= least * 1.26);
        }
    }
}

TEST_CASE("pencil plan keeps crossings out of towns and a way past every narrow", "[mapgen]") {
    const std::array<Settings, 3> settings{{{.width = 96, .height = 96, .players = 2},
                                            {.width = 192, .height = 144, .players = 4, .teams = 2},
                                            {.width = 256, .height = 160, .players = 8}}};
    std::int32_t passed = 0;
    for (Settings one : settings) {
        for (one.seed = 1; one.seed <= 6; ++one.seed) {
            const Plan plan = composePlan(one);
            if (!plan.failures.empty()) {
                continue;
            }
            ++passed;
            CAPTURE(one.seed, one.players);
            const auto players = static_cast<std::size_t>(one.players);
            for (const Crossing& crossing : plan.crossings) {
                for (std::size_t h = 0; h < players; ++h) {
                    const double off = apart(plan.nodes[h].centre, crossing.at);
                    double walk = 1e12;
                    for (std::size_t e = 0; e < players; ++e) {
                        if (plan.nodes[e].team != plan.nodes[h].team) {
                            walk = std::min(walk, off + apart(plan.nodes[e].centre, crossing.at));
                        }
                    }
                    // A line's final course moves a crossing on it by a few tiles.
                    CHECK(off >= std::min(38.0 * kSub, walk / 3) - 4 * kSub);
                }
            }
            for (std::size_t p = 1; p < players; ++p) {
                CHECK(walks(plan, plan.nodes[0].centre, plan.nodes[p].centre, {}));
            }
            for (const Crossing& crossing : plan.crossings) {
                if (crossing.kind == CrossingKind::Marsh || crossing.kind == CrossingKind::Break) {
                    continue;
                }
                for (const Route& route : plan.routes) {
                    if (route.role == Role::Front) {
                        CHECK(walks(plan, plan.nodes[static_cast<std::size_t>(route.from)].centre,
                                    plan.nodes[static_cast<std::size_t>(route.to)].centre, crossing.cells));
                    }
                }
            }
            for (const Way& way : plan.ways) {
                for (const Point p : way.points) {
                    const std::int32_t c =
                        std::min(p.y / (kCellTiles * kSub), plan.cellsHigh - 1) * plan.cellsWide +
                        std::min(p.x / (kCellTiles * kSub), plan.cellsWide - 1);
                    CHECK(plan.cells[static_cast<std::size_t>(c)].closed != Closed::Mass);
                }
            }
        }
    }
    CHECK(passed > 0);
}

TEST_CASE("pencil plan says why it cannot be made", "[mapgen]") {
    const Plan plan = composePlan({.seed = 1, .width = 96, .height = 96, .players = 12});
    CHECK_FALSE(plan.failures.empty());
}
