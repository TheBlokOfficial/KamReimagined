#include <kr/core/state_hasher.hpp>
#include <kr/mapgen/pencil_plan.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>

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
        number(plan.failures.size());
        number(plan.notes.size());
        return hash.value();
    }

}

TEST_CASE("pencil plan is the same for the same settings", "[mapgen]") {
    struct Recorded {
        Settings settings;
        std::uint64_t digest;
    };
    const std::array<Recorded, 3> recorded{
        {{{.seed = 1, .width = 128, .height = 128, .players = 2}, 0xef2b79df3a9c1339ULL},
         {{.seed = 2, .width = 192, .height = 144, .players = 4, .teams = 2}, 0x8560328fb920b9b0ULL},
         {{.seed = 5, .width = 256, .height = 160, .players = 8}, 0x218bf8b8de7bf236ULL}}};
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

TEST_CASE("pencil plan says why it cannot be made", "[mapgen]") {
    const Plan plan = composePlan({.seed = 1, .width = 96, .height = 96, .players = 12});
    CHECK_FALSE(plan.failures.empty());
}
