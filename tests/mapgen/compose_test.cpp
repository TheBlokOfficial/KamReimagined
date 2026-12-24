#include <kr/mapgen/compose.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>

using namespace kr;
namespace compose = kr::mapgen::compose;

TEST_CASE("mapgen.compose: equal settings give an equal layout and covers", "[mapgen]") {
    const compose::Settings settings{.seed = 7, .width = 160, .height = 144, .players = 4, .teams = 2};
    const compose::Layout first = compose::composeLayout(settings, {});
    const compose::Covers covers = compose::paintCovers(first);
    REQUIRE(first.homes.size() == 4);

    compose::Settings other = settings;
    other.seed = 8;
    other.players = 6;
    static_cast<void>(compose::paintCovers(compose::composeLayout(other, {})));

    const compose::Layout again = compose::composeLayout(settings, {});
    CHECK(again == first);
    CHECK(compose::paintCovers(again) == covers);
}

TEST_CASE("mapgen.compose: every town has its deposits and a way to every other", "[mapgen]") {
    constexpr std::array<compose::Settings, 5> kCases{
        {{.seed = 1, .width = 128, .height = 128, .players = 2},
         {.seed = 2, .width = 192, .height = 112, .players = 2},
         {.seed = 3, .width = 112, .height = 192, .players = 2},
         {.seed = 4, .width = 192, .height = 192, .players = 4, .teams = 2},
         {.seed = 5, .width = 160, .height = 160, .players = 5}}};
    for (const compose::Settings& settings : kCases) {
        const compose::Layout layout = compose::composeLayout(settings, {});
        const compose::Covers covers = compose::paintCovers(layout);
        INFO("seed " << settings.seed << ", " << settings.width << "x" << settings.height);
        REQUIRE(layout.homes.size() == static_cast<std::size_t>(settings.players));

        // Walked along rows and columns only, so that nothing counts that slips between two corners.
        const auto index = [&](std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y * covers.side + x);
        };
        std::vector<char> seen(covers.values.size(), 0);
        std::vector<mapgen::Point> open{{layout.homes[0].x / mapgen::kSub, layout.homes[0].y / mapgen::kSub}};
        seen[index(open[0].x, open[0].y)] = 1;
        while (!open.empty()) {
            const mapgen::Point from = open.back();
            open.pop_back();
            for (const auto& [dx, dy] :
                 {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                const mapgen::Point to{from.x + dx, from.y + dy};
                if (to.x >= 0 && to.y >= 0 && to.x <= settings.width && to.y <= settings.height &&
                    seen[index(to.x, to.y)] == 0 && !compose::isClosed(covers.at(to.x, to.y))) {
                    seen[index(to.x, to.y)] = 1;
                    open.push_back(to);
                }
            }
        }
        for (std::int32_t p = 0; p < settings.players; ++p) {
            INFO("player " << p + 1);
            const std::int32_t hx = layout.homes[static_cast<std::size_t>(p)].x / mapgen::kSub;
            const std::int32_t hy = layout.homes[static_cast<std::size_t>(p)].y / mapgen::kSub;
            CHECK(seen[index(hx, hy)] == 1);
            const auto near = [&](compose::Cover kind) {
                std::int32_t count = 0;
                for (std::int32_t y = std::max(hy - 45, 0); y <= std::min(hy + 45, settings.height); ++y) {
                    for (std::int32_t x = std::max(hx - 45, 0); x <= std::min(hx + 45, settings.width); ++x) {
                        count += covers.at(x, y) == kind ? 1 : 0;
                    }
                }
                return count;
            };
            CHECK(near(compose::Cover::IronOre) >= 77);
            CHECK(near(compose::Cover::GoldOre) >= 77);
            CHECK(near(compose::Cover::Coal) >= 300);
            CHECK(near(compose::Cover::Stone) >= 86);
        }
    }
}
