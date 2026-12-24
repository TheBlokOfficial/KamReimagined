#include <kr/mapgen/compose.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace kr;
namespace compose = kr::mapgen::compose;

TEST_CASE("mapgen.compose: equal settings give an equal layout", "[mapgen]") {
    const compose::Settings settings{.seed = 7, .width = 160, .height = 144, .players = 4, .teams = 2};
    const compose::Layout first = compose::composeLayout(settings, {});
    REQUIRE(first.homes.size() == 4);

    compose::Settings other = settings;
    other.seed = 8;
    other.players = 6;
    static_cast<void>(compose::composeLayout(other, {}));

    CHECK(compose::composeLayout(settings, {}) == first);
}

TEST_CASE("mapgen.compose: a narrow map keeps everything inside", "[mapgen]") {
    for (const auto& [width, height] : {std::pair{192, 112}, std::pair{112, 192}}) {
        for (std::uint64_t seed = 1; seed <= 6; ++seed) {
            const compose::Layout layout =
                compose::composeLayout({.seed = seed, .width = width, .height = height}, {});
            const auto inside = [&](mapgen::Point p) {
                return p.x >= 0 && p.y >= 0 && p.x <= width * mapgen::kSub && p.y <= height * mapgen::kSub;
            };
            INFO("seed " << seed << ", " << width << "x" << height);
            REQUIRE(layout.homes.size() == 2);
            for (const mapgen::Point& home : layout.homes) {
                CHECK(inside(home));
            }
            for (const compose::Mass& mass : layout.masses) {
                REQUIRE(mass.spine.size() == mass.radius.size());
                for (const mapgen::Point& point : mass.spine) {
                    CHECK(inside(point));
                }
            }
            for (const compose::MineFoot& foot : layout.feet) {
                CHECK(inside(foot.west));
                CHECK(inside(foot.east));
            }
        }
    }
}
