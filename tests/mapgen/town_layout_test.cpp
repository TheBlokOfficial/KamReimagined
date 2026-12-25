#include "../../src/mapgen/src/town_layout.hpp"
#include "game_packs.hpp"

#include <kr/mapgen/generate.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace kr;
using namespace kr::mapgen;

namespace {

    struct Data {
        content::SimData sim;
        content::ImportData import;
        GeneratorNumbers numbers;
    };

    const Data& gameData() {
        static const Data loaded = [] {
            const std::filesystem::path packs = content::testing::gamePackDir();
            auto sim = content::loadSimData(KR_GAME_DATA_DIR, packs);
            INFO(sim.error);
            REQUIRE(sim.ok());
            auto imported = content::loadImportData(KR_GAME_DATA_DIR, packs, *sim.data);
            INFO(imported.error);
            REQUIRE(imported.ok());
            auto numbers = loadGeneratorNumbers(KR_GAME_DATA_DIR);
            INFO(numbers.error);
            REQUIRE(numbers.ok());
            return Data{std::move(*sim.data), std::move(*imported.data), numbers.numbers};
        }();
        return loaded;
    }

    struct Built {
        detail::Layout layout;
        detail::Masks masks;
        std::int32_t side = 0;
    };

    Built build(const GeneratorRules& rules, const pencil::Plan& plan) {
        const detail::Context context{.rules = rules,
                                      .numbers = rules.numbers,
                                      .seed = plan.settings.seed,
                                      .size = plan.settings.width,
                                      .players = plan.settings.players,
                                      .teams = plan.settings.players};
        Built built{.layout = detail::layoutOf(context, plan), .masks = {}, .side = context.side()};
        detail::rasterise(context, plan, built.layout, built.masks);
        return built;
    }

    // Whether every home is reached from the first over vertices no barrier holds.
    bool homesJoined(const Built& built) {
        const std::int32_t side = built.side;
        std::vector<std::int32_t> cost(built.masks.barrier.values.size(), detail::kUnreached);
        const auto vertex = [&](Point p) { return detail::cell(side, p.x / kSub, p.y / kSub); };
        cost[vertex(built.layout.homes.front())] = 0;
        detail::flood(
            side, cost,
            [&](std::int32_t, std::int32_t to, std::int32_t dx, std::int32_t dy) {
                const bool open = built.masks.barrier.values[detail::at(to)] == detail::kNoBarrier;
                return open && (dx == 0 || dy == 0) ? 1 : -1;
            },
            [](std::int32_t, std::int32_t) {});
        return std::ranges::all_of(built.layout.homes,
                                   [&](Point home) { return cost[vertex(home)] != detail::kUnreached; });
    }

}

TEST_CASE("The barriers of a plan part nobody and lose no crossing", "[mapgen][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GeneratorRules rules{gameData().sim, gameData().import, gameData().numbers};
    for (const std::int32_t players : {2, 8}) {
        const std::int32_t edge = recommendedEdge(players, rules.numbers);
        for (std::uint64_t seed = 1; seed <= 20; ++seed) {
            CAPTURE(players, seed);
            const pencil::Plan plan =
                pencil::composePlan({.seed = seed, .width = edge, .height = edge, .players = players});
            // A plan that stopped short of its towns is not one to build.
            if (plan.towns.size() != static_cast<std::size_t>(players)) {
                continue;
            }
            const Built built = build(rules, plan);
            CHECK(homesJoined(built));
            CHECK(built.layout.lost == 0);
        }
    }
}

TEST_CASE("Equal plans give equal masks and crossings", "[mapgen]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const GeneratorRules rules{gameData().sim, gameData().import, gameData().numbers};
    const std::int32_t edge = recommendedEdge(4, rules.numbers);
    const pencil::Settings settings{.seed = 7, .width = edge, .height = edge, .players = 4};
    const Built first = build(rules, pencil::composePlan(settings));
    const Built second = build(rules, pencil::composePlan(settings));
    CHECK(first.masks.barrier.values == second.masks.barrier.values);
    CHECK(first.masks.keepOpen.values == second.masks.keepOpen.values);
    CHECK(first.masks.stamped.values == second.masks.stamped.values);
    REQUIRE(first.layout.strips.size() == second.layout.strips.size());
    for (std::size_t i = 0; i < first.layout.strips.size(); ++i) {
        const Crossing& a = first.layout.strips[i];
        const Crossing& b = second.layout.strips[i];
        CHECK(std::array{a.firstLine, a.lastLine, a.from, a.to} ==
              std::array{b.firstLine, b.lastLine, b.from, b.to});
        CHECK(a.bridge == b.bridge);
        CHECK(a.northSouth == b.northSouth);
    }
}
