#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using kr::data::MapElement;
using kr::data::RxxSprite;
using kr::render::collectMapObjects;
using kr::render::MapElementTable;
using kr::render::SpriteGeometry;
using kr::render::SpriteInstance;
using kr::render::spriteLiftAt;
using kr::render::TileRect;
using kr::sim::Terrain;

namespace {

    // Slots used by the tests (sprite number - 1).
    constexpr std::int16_t kTree = 5; // 20 x 30, anchor 10 px right of the left edge, 5 px above the bottom
    constexpr std::int16_t kTreeWide = 6; // another frame of a different size
    constexpr std::int16_t kLow = 8;      // hangs below its anchor
    constexpr std::int16_t kEmpty = 7;
    constexpr std::int32_t kKey = kr::render::kSortKeyScale; // sort key units per sprite pixel

    std::vector<SpriteGeometry> geometry() {
        std::vector<SpriteGeometry> sprites(10);
        sprites[kTree] = {20, 30, -10, -25};
        sprites[kTreeWide] = {34, 40, -17, -36};
        sprites[kLow] = {12, 30, -6, 20};
        return sprites;
    }

    MapElement element(std::initializer_list<std::int16_t> steps, bool wineOrCorn = false) {
        MapElement result;
        std::size_t i = 0;
        for (const std::int16_t step : steps) {
            result.steps[i++] = step;
        }
        result.frameCount = static_cast<std::uint8_t>(steps.size());
        result.wineOrCorn = wineOrCorn;
        return result;
    }

    Terrain flatTerrain(std::uint8_t height) {
        Terrain terrain(6, 6);
        for (std::int32_t y = 0; y <= 6; ++y) {
            for (std::int32_t x = 0; x <= 6; ++x) {
                terrain.setVertexHeight(x, y, height);
            }
        }
        return terrain;
    }

    std::vector<SpriteInstance> collect(const Terrain& terrain, const MapElementTable& elements,
                                        std::uint32_t tick = 0) {
        std::vector<SpriteInstance> out;
        collectMapObjects(terrain.view(), elements, geometry(), TileRect{0, 0, 6, 6}, tick, out);
        return out;
    }

}

TEST_CASE("sprite lift is the bilinear corner height in the terrain's lift units", "[render]") {
    // Height 170 lifts 3 tiles (H * 3 / 170), 120 sprite pixels.
    REQUIRE(spriteLiftAt(flatTerrain(170).view(), 37, 51) == 120);
    REQUIRE(spriteLiftAt(flatTerrain(0).view(), 37, 51) == 0);
    REQUIRE(spriteLiftAt(flatTerrain(85).view(), 0, 0) == 60);

    Terrain slope = flatTerrain(0);
    for (std::int32_t y = 0; y <= 6; ++y) {
        slope.setVertexHeight(1, y, 170);
    }
    // Halfway between vertex columns 0 and 1 (x is in half sprite pixels): half the height.
    REQUIRE(spriteLiftAt(slope.view(), 40, 13) == 60);
    REQUIRE(spriteLiftAt(slope.view(), 80, 13) == 120);
    REQUIRE(spriteLiftAt(slope.view(), 20, 13) == 30);
    // Off the map: clamped to the edge.
    REQUIRE(spriteLiftAt(slope.view(), -100, -5) == 0);
    REQUIRE(spriteLiftAt(slope.view(), 1000, 1000) == 0);
}

TEST_CASE("a map object sits at its tile corner plus pivot, lifted by the height at its foot", "[render]") {
    Terrain terrain = flatTerrain(85); // lift 60
    terrain.setTileObject(1, 2, 3);
    MapElementTable elements{};
    elements[3] = element({kTree});

    const auto out = collect(terrain, elements);
    REQUIRE(out.size() == 1);
    // Anchor (40, 80); foot at y 80 - 25 + 30 = 85.
    CHECK(out[0] == SpriteInstance{30, 80 - 60 - 25, kTree, 85 * kKey, kr::render::kRevealFull,
                                   kr::render::fogFootCode(kr::render::FogFoot::Ground, 2),
                                   kr::render::fogFootSpan(1, 1), 60});
}

TEST_CASE("the frame follows the tick and the height stays at the first frame's foot", "[render]") {
    Terrain terrain = flatTerrain(0);
    for (std::int32_t y = 0; y <= 6; ++y) {
        for (std::int32_t x = 0; x <= 6; ++x) {
            terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(y * 30 + x * 7));
        }
    }
    terrain.setTileObject(2, 2, 10);
    MapElementTable elements{};
    elements[10] = element({kTree, kTreeWide, kTree});

    // Foot of frame 0 (kTree) at anchor (80, 80): x 80 - 10 + 10 = 80 (160 half pixels), y 85.
    const std::int32_t lift = spriteLiftAt(terrain.view(), 160, 85);
    REQUIRE(lift > 0);
    CHECK(collect(terrain, elements, 0)[0] ==
          SpriteInstance{70, 80 - lift - 25, kTree, 85 * kKey, kr::render::kRevealFull,
                         kr::render::fogFootCode(kr::render::FogFoot::Ground, 2),
                         kr::render::fogFootSpan(2, 2), static_cast<std::uint32_t>(lift)});
    CHECK(collect(terrain, elements, 4)[0] ==
          SpriteInstance{63, 80 - lift - 36, kTreeWide, 85 * kKey, kr::render::kRevealFull,
                         kr::render::fogFootCode(kr::render::FogFoot::Ground, 2),
                         kr::render::fogFootSpan(2, 2), static_cast<std::uint32_t>(lift)});
    CHECK(collect(terrain, elements, 5)[0].sprite == kTree);
    CHECK(collect(terrain, elements, 3'000'000'001U)[0].sprite == kTreeWide); // 3e9 + 1 mod 3 == 1
}

TEST_CASE("corn draws four sprites and grapes two, with KaM Remake's anchors and frame pairs", "[render]") {
    const Terrain flat = flatTerrain(0);
    MapElementTable elements{};
    elements[58] = element({kTree, kTreeWide}, true);
    elements[54] = element({kTree, kTreeWide}, true);

    Terrain corn = flat;
    corn.setTileObject(1, 1, 58);
    const auto cornSprites = collect(corn, elements, 0);
    // Sub-anchors (50, 50), (70, 50), (50, 70), (70, 70); sort keys from frame 0: anchor y + 5.
    const std::vector<SpriteInstance> expectedCorn{
        {40, 25, kTree, 55 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0},
        {53, 14, kTreeWide, 55 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0},
        {33, 34, kTreeWide, 75 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0},
        {60, 45, kTree, 75 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0}};
    CHECK(cornSprites == expectedCorn);
    // One tick later every sub-sprite shows the other frame.
    const auto nextTick = collect(corn, elements, 1);
    REQUIRE(nextTick.size() == 4);
    CHECK(nextTick[0].sprite == kTreeWide);
    CHECK(nextTick[1].sprite == kTree);

    Terrain grapes = flat;
    grapes.setTileObject(1, 1, 54);
    const std::vector<SpriteInstance> expectedGrapes{
        {40, 31, kTree, 61 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0},
        {53, 20, kTreeWide, 61 * kKey, kr::render::kRevealFull,
         kr::render::fogFootCode(kr::render::FogFoot::Ground, 1), kr::render::fogFootSpan(1, 1), 0}};
    CHECK(collect(grapes, elements, 0) == expectedGrapes);
}

TEST_CASE("objects without a picture are not drawn, the last column and row are", "[render]") {
    Terrain terrain = flatTerrain(0);
    MapElementTable elements{};
    elements[1] = element({kTree});
    elements[2] = element({kEmpty});
    elements[3] = element({-1});
    elements[4] = element({99}); // past the archive
    elements[kr::data::kMapElementBlock] = element({kTree});
    elements[255] = element({kTree});
    // elements[5] has no frames.
    terrain.setTileObject(0, 0, 2);
    terrain.setTileObject(1, 0, 3);
    terrain.setTileObject(2, 0, 4);
    terrain.setTileObject(3, 0, kr::data::kMapElementBlock);
    terrain.setTileObject(4, 0, 5);
    REQUIRE(collect(terrain, elements).empty());

    terrain.setTileObject(5, 1, 1); // last column
    terrain.setTileObject(1, 5, 1); // last row
    terrain.setTileObject(5, 5, 1); // last tile
    const auto out = collect(terrain, elements);
    REQUIRE(out.size() == 3);
    CHECK(out[0] == SpriteInstance{190, 15, kTree, 45 * kKey, kr::render::kRevealFull,
                                   kr::render::fogFootCode(kr::render::FogFoot::Ground, 1),
                                   kr::render::fogFootSpan(5, 5), 0});
    CHECK(out[2] == SpriteInstance{190, 175, kTree, 205 * kKey, kr::render::kRevealFull,
                                   kr::render::fogFootCode(kr::render::FogFoot::Ground, 5),
                                   kr::render::fogFootSpan(5, 5), 0});
}

TEST_CASE("objects are added row by row and sort by foot y, ties in row-major order", "[render]") {
    Terrain terrain = flatTerrain(0);
    MapElementTable elements{};
    elements[1] = element({kTree});
    elements[2] = element({kLow});
    terrain.setTileObject(3, 1, 2); // foot 40 + 20 + 30 = 90
    terrain.setTileObject(4, 2, 1); // foot 80 - 25 + 30 = 85
    terrain.setTileObject(1, 2, 1); // same foot, earlier in the row
    terrain.setTileObject(0, 0, 1); // foot 5

    auto out = collect(terrain, elements);
    REQUIRE(out.size() == 4);
    CHECK(out[1].sortKey == 90 * kKey); // unsorted: the order of addition
    CHECK(out[2].x == 30);
    kr::render::SpriteSorter().sort(out);
    CHECK(out[0].x == -10);
    CHECK(out[1].x == 30);
    CHECK(out[2].x == 150);
    CHECK(out[3].sprite == static_cast<std::uint32_t>(kLow));
}

TEST_CASE("the object clip covers the view, one row above and the highest lift plus sprite below",
          "[render]") {
    using kr::render::mapObjectClip;
    const kr::render::Viewport viewport{400, 300};
    // Origin (-1080, -1130): tiles 27..37 across, 28.25..35.75 down. Lift at height 255 is 180 sprite pixels,
    // plus a 60 px sprite: 6 rows below, a 61 px sprite: 7.
    CHECK(mapObjectClip({32.0F, 32.0F, 40.0F}, viewport, 64, 64, 60) == TileRect{27, 27, 37, 42});
    CHECK(mapObjectClip({32.0F, 32.0F, 40.0F}, viewport, 64, 64, 61) == TileRect{27, 27, 37, 43});
    CHECK(mapObjectClip({0.0F, 0.0F, 40.0F}, viewport, 64, 64, 60) == TileRect{0, 0, 5, 10});
    CHECK(mapObjectClip({64.0F, 64.0F, 40.0F}, viewport, 64, 64, 60) == TileRect{59, 59, 64, 64});
}

TEST_CASE("the sprite extent is the tallest reach above the anchor of any object frame", "[render]") {
    MapElementTable elements{};
    elements[1] = element({kLow});
    CHECK(kr::render::mapObjectSpriteExtent(elements, geometry()) == 30);
    elements[9] = element({kTree, kTreeWide, -1, kEmpty});
    CHECK(kr::render::mapObjectSpriteExtent(elements, geometry()) == 40);
    CHECK(kr::render::mapObjectSpriteExtent(MapElementTable{}, geometry()) == 0);
}

TEST_CASE("sprites are shelf-packed tallest first into as many pages as needed", "[render]") {
    const auto sprite = [](std::uint16_t width, std::uint16_t height) {
        RxxSprite result;
        result.present = true;
        result.width = width;
        result.height = height;
        result.rgba.resize(std::size_t{width} * height * 4);
        return result;
    };
    const std::vector<RxxSprite> sprites{sprite(30, 10), sprite(30, 30), sprite(30, 20), RxxSprite{},
                                         sprite(70, 5)};
    const auto onePage = kr::render::packSprites(sprites, 64);
    CHECK(onePage.pageCount == 1);
    CHECK(onePage.entries[1] == kr::render::SpriteAtlasEntry{0, 0, 0, 30, 30});
    CHECK(onePage.entries[2] == kr::render::SpriteAtlasEntry{0, 31, 0, 30, 20});
    CHECK(onePage.entries[0] == kr::render::SpriteAtlasEntry{0, 0, 31, 30, 10});
    CHECK(onePage.entries[3].width == 0); // empty slot
    CHECK(onePage.entries[4].width == 0); // wider than a page

    const auto twoPages = kr::render::packSprites(sprites, 40);
    CHECK(twoPages.pageCount == 2);
    CHECK(twoPages.entries[1] == kr::render::SpriteAtlasEntry{0, 0, 0, 30, 30});
    CHECK(twoPages.entries[2] == kr::render::SpriteAtlasEntry{1, 0, 0, 30, 20});
    CHECK(twoPages.entries[0] == kr::render::SpriteAtlasEntry{1, 0, 21, 30, 10});

    const auto geometry = kr::render::spriteGeometry(sprites);
    CHECK(geometry[1].present());
    CHECK_FALSE(geometry[3].present());
}

TEST_CASE("a falling tree plays one frame per tick, not looped, and lives count - 1 ticks", "[render]") {
    using kr::render::fallFrame;
    CHECK(fallFrame(10, 10, 5) == 0);
    CHECK(fallFrame(10, 13, 5) == 3);
    CHECK(fallFrame(10, 14, 5) == -1);
    CHECK(fallFrame(10, 9, 5) == -1);
    CHECK(fallFrame(10, 10, 1) == -1);
}
