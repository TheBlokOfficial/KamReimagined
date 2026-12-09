// GPU test of the UI pass: a rectangle and a sprite land on the expected pixels. Same GL rules as
// terrain_gpu_test.cpp.

#include "gpu_test_support.hpp"

#include <kr/data/rxx_file.hpp>
#include <kr/render/ui_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <utility>
#include <vector>

using gpu_test::createWindowOrSkip;
using gpu_test::OffscreenTarget;
using kr::render::UiDrawList;
using kr::render::UiRenderer;
using kr::render::Viewport;

namespace {

    kr::data::RxxSprite solidSprite(std::uint16_t width, std::uint16_t height, std::uint8_t green) {
        kr::data::RxxSprite sprite;
        sprite.present = true;
        sprite.width = width;
        sprite.height = height;
        for (std::size_t i = 0; i < std::size_t{width} * height; ++i) {
            sprite.rgba.insert(sprite.rgba.end(), {0, green, 0, 255});
        }
        return sprite;
    }

    // Texel column c is green 50 * (c + 1), the same in every row.
    kr::data::RxxSprite stripedSprite(std::uint16_t width, std::uint16_t height) {
        kr::data::RxxSprite sprite;
        sprite.present = true;
        sprite.width = width;
        sprite.height = height;
        for (std::size_t i = 0; i < std::size_t{width} * height; ++i) {
            sprite.rgba.insert(sprite.rgba.end(),
                               {0, static_cast<std::uint8_t>(50 * (i % width + 1)), 0, 255});
        }
        return sprite;
    }

    struct Pixel {
        int r;
        int g;
        int b;
    };

    Pixel pixelAt(const std::vector<std::uint8_t>& pixels, Viewport size, int x, int y) {
        const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width) +
                               static_cast<std::size_t>(x)) *
                              4;
        return {pixels[i], pixels[i + 1], pixels[i + 2]};
    }

    bool isMagenta(const Pixel& pixel) {
        return pixel.r == 255 && pixel.g == 0 && pixel.b == 255;
    }

}

TEST_CASE("the UI pass draws a rectangle and a sprite 1:1", "[render][gpu]") {
    auto window = createWindowOrSkip();
    constexpr Viewport kBuffer{64, 48};
    OffscreenTarget target(kBuffer);
    REQUIRE(target.complete());

    // GUI sprite number 2 is a 3 x 2 green block.
    const std::vector<kr::data::RxxSprite> gui{solidSprite(1, 1, 0), solidSprite(3, 2, 200)};
    auto created = UiRenderer::create(gui, {});
    INFO(created.error);
    REQUIRE(created.ok());
    UiRenderer& renderer = *created.renderer;

    UiDrawList list;
    list.fillRect(kr::render::UiRect{2, 3, 4, 2, {1.0F, 0.0F, 0.0F, 1.0F}, kr::render::UiBlend::Alpha});
    kr::render::UiSprite sprite;
    sprite.sprite = renderer.atlas().gui(2);
    sprite.x = 10;
    sprite.y = 5;
    list.sprite(sprite);

    const auto pixels = target.renderWith([&] { renderer.draw(list, kBuffer); });
    const auto red = [&](int x, int y) {
        const Pixel p = pixelAt(pixels, kBuffer, x, y);
        return p.r == 255 && p.g == 0 && p.b == 0;
    };
    const auto green = [&](int x, int y) {
        const Pixel p = pixelAt(pixels, kBuffer, x, y);
        return p.r == 0 && p.g == 200 && p.b == 0;
    };
    // Rectangle: (2, 3) 4 x 2 covers [2, 6) x [3, 5).
    CHECK(red(2, 3));
    CHECK(red(5, 4));
    CHECK(isMagenta(pixelAt(pixels, kBuffer, 6, 3)));
    CHECK(isMagenta(pixelAt(pixels, kBuffer, 1, 3)));
    CHECK(isMagenta(pixelAt(pixels, kBuffer, 2, 5)));
    // Sprite: 3 x 2 texels at (10, 5), one pixel each.
    CHECK(green(10, 5));
    CHECK(green(12, 6));
    CHECK(isMagenta(pixelAt(pixels, kBuffer, 13, 5)));
    CHECK(isMagenta(pixelAt(pixels, kBuffer, 10, 7)));
}

TEST_CASE("the UI pass keeps the interface upright and top-left anchored at every UI scale",
          "[render][gpu]") {
    auto window = createWindowOrSkip();
    constexpr Viewport kBuffer{64, 48};
    OffscreenTarget target(kBuffer);
    REQUIRE(target.complete());

    const std::vector<kr::data::RxxSprite> gui{solidSprite(1, 1, 0)};
    auto created = UiRenderer::create(gui, {});
    INFO(created.error);
    REQUIRE(created.ok());
    UiRenderer& renderer = *created.renderer;

    // A red rectangle near the top left, logical [2, 6) x [3, 5), so a vertical flip or a bottom anchor
    // moves it far from where pointer input (framebuffer pixel / (percent / 100)) expects it.
    UiDrawList list;
    list.fillRect(kr::render::UiRect{2, 3, 4, 2, {1.0F, 0.0F, 0.0F, 1.0F}, kr::render::UiBlend::Alpha});

    for (const int percent : {100, 125, 150, 175, 200}) {
        INFO("percent " << percent);
        const auto pixels = target.renderWith([&] { renderer.draw(list, kBuffer, percent); });
        // A pixel's centre in logical pixels; within one framebuffer pixel of the rectangle's edge the
        // sharp-bilinear blend may mix colours, so those pixels are not checked.
        const double perPixel = 100.0 / percent;
        for (int y = 0; y < kBuffer.height; ++y) {
            for (int x = 0; x < kBuffer.width; ++x) {
                const double lx = (x + 0.5) * perPixel;
                const double ly = (y + 0.5) * perPixel;
                const bool inside =
                    lx >= 2 + perPixel && lx <= 6 - perPixel && ly >= 3 + perPixel && ly <= 5 - perPixel;
                const bool outside =
                    lx < 2 - perPixel || lx > 6 + perPixel || ly < 3 - perPixel || ly > 5 + perPixel;
                const Pixel p = pixelAt(pixels, kBuffer, x, y);
                if (inside) {
                    INFO("x " << x << " y " << y);
                    CHECK((p.r == 255 && p.g == 0 && p.b == 0));
                } else if (outside && !isMagenta(p)) {
                    INFO("x " << x << " y " << y);
                    CHECK(isMagenta(p));
                }
            }
        }
    }
}

TEST_CASE("the UI pass stretches a sprite and keeps its sampling inside the sprite", "[render][gpu]") {
    auto window = createWindowOrSkip();
    constexpr Viewport kBuffer{64, 48};
    OffscreenTarget target(kBuffer);
    REQUIRE(target.complete());

    // GUI sprite number 3 is 4 x 2 texels in columns of green 50, 100, 150, 200; the neighbours on its atlas
    // page are other colours.
    const std::vector<kr::data::RxxSprite> gui{solidSprite(1, 1, 0), solidSprite(3, 2, 255),
                                               stripedSprite(4, 2)};
    auto created = UiRenderer::create(gui, {});
    INFO(created.error);
    REQUIRE(created.ok());
    UiRenderer& renderer = *created.renderer;

    kr::render::UiSprite whole;
    whole.sprite = renderer.atlas().gui(3);
    whole.x = 2;
    whole.y = 2;
    whole.drawWidth = 8; // twice the native size: each texel two pixels wide
    whole.drawHeight = 4;
    kr::render::UiSprite part = whole; // the middle texels 1 and 2 over 4 x 2 pixels
    part.y = 10;
    part.drawWidth = 4;
    part.drawHeight = 2;
    part.source = kr::render::UiTexelRect{1.0F, 0.0F, 3.0F, 2.0F};
    kr::render::UiSprite past = part; // texels 2..5: the ones past the sprite's edge repeat its last column
    past.y = 20;
    past.source = kr::render::UiTexelRect{2.0F, 0.0F, 6.0F, 2.0F};
    UiDrawList list;
    list.sprite(whole);
    list.sprite(part);
    list.sprite(past);

    const auto pixels = target.renderWith([&] { renderer.draw(list, kBuffer); });
    const auto greenAt = [&](int x, int y) { return pixelAt(pixels, kBuffer, x, y).g; };
    // Pixel offsets 0..7 of the stretched sprite fall on texels 0, 0, 1, 1, 2, 2, 3, 3.
    for (int dx = 0; dx < 8; ++dx) {
        CHECK(greenAt(2 + dx, 2) == 50 * (dx / 2 + 1));
    }
    CHECK(greenAt(2 + 8, 2) == 0); // the cleared background, magenta, has no green
    for (int dx = 0; dx < 4; ++dx) {
        CHECK(greenAt(2 + dx, 10) == 100 + 50 * (dx / 2));
    }
    const int expected[4] = {150, 200, 200, 200};
    for (int dx = 0; dx < 4; ++dx) {
        CHECK(greenAt(2 + dx, 20) == expected[dx]);
    }
}
