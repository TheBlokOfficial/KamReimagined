// The sidebar backgrounds of the real GUI.rxx. Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake
// installation; otherwise the test is skipped.
#include <kr/data/rxx_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace {

    // Pixels of `sprite` with an alpha below 255 outside the rectangle (x0, y0, w, h).
    std::int64_t translucentOutside(const kr::data::RxxSprite& sprite, int x0, int y0, int w, int h) {
        std::int64_t count = 0;
        for (int y = 0; y < sprite.height; ++y) {
            for (int x = 0; x < sprite.width; ++x) {
                if (x >= x0 && x < x0 + w && y >= y0 && y < y0 + h) {
                    continue;
                }
                const std::size_t pixel =
                    static_cast<std::size_t>(y) * sprite.width + static_cast<std::size_t>(x);
                count += sprite.rgba[pixel * 4 + 3] < 255 ? 1 : 0;
            }
        }
        return count;
    }

}

// ADR-0010 pkt 5: the world is drawn only to the right of the 224 px sidebar (glViewport), which needs the
// sidebar sprites to cover their rectangles fully; a transparent pixel would show the cleared colour, not the
// world. Pinned as it is in the r16397 data: no sprite has one, not even inside the minimap rectangle.
TEST_CASE("the sidebar backgrounds 407, 554 and 404 of GUI.rxx are fully opaque",
          "[render][ui][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto gui =
        kr::data::readRxx(fs::path(dir) / "data" / "sprites" / "GUI.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(gui.ok());

    struct Background {
        int number;
        int width;
        int height;
    };
    // Sizes from gui-gameplay-layout.md 1.1.
    for (const Background background :
         {Background{407, 224, 200}, Background{554, 224, 168}, Background{404, 224, 400}}) {
        INFO("sprite " << background.number);
        REQUIRE(gui.file.sprites.size() >= static_cast<std::size_t>(background.number));
        const kr::data::RxxSprite& sprite = gui.file.sprites[static_cast<std::size_t>(background.number - 1)];
        REQUIRE(sprite.present);
        CHECK(sprite.width == background.width);
        CHECK(sprite.height == background.height);
        // The minimap rectangle (10, 10) 176 x 176 lies in sprite 407 only.
        const bool minimap = background.number == 407;
        CHECK(translucentOutside(sprite, minimap ? 10 : 0, minimap ? 10 : 0, minimap ? 176 : 0,
                                 minimap ? 176 : 0) == 0);
        CHECK(translucentOutside(sprite, 0, 0, 0, 0) == 0);
    }
}
