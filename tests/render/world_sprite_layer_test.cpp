#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <vector>

using kr::data::HouseAction;
using kr::data::HouseDatFile;
using kr::data::HouseDatRecord;
using kr::data::HouseTypeTable;
using kr::render::collectHouses;
using kr::render::HouseDrawItem;
using kr::render::SpriteGeometry;
using kr::render::SpriteInstance;
using kr::render::spriteWithTeam;
using kr::render::TileRect;
using kr::sim::Terrain;

namespace {

    // Houses archive slots used by the tests.
    constexpr std::int16_t kBody = 2; // 120 x 100, bottom edge 10 px below the anchor
    constexpr std::int16_t kWood = 3; // bottom edge 15 px below the anchor: the sort key's edge
    constexpr std::int16_t kPole = 4;
    constexpr std::int16_t kFlagA = 5;
    constexpr std::int16_t kFlagB = 6;
    constexpr std::int16_t kIdle = 7;
    constexpr std::uint32_t kBase = 100; // archiveBase of the houses archive
    constexpr std::uint8_t kBakery = 0;  // type ids
    constexpr std::uint8_t kMarket = 1;

    std::vector<SpriteGeometry> houseGeometry() {
        std::vector<SpriteGeometry> sprites(10);
        sprites[kBody] = {120, 100, -100, -90};
        sprites[kWood] = {110, 95, -95, -80};
        sprites[kPole] = {4, 30, -2, -30};
        sprites[kFlagA] = {10, 8, 0, 0};
        sprites[kFlagB] = {12, 8, 1, 2};
        sprites[kIdle] = {5, 5, 0, 0};
        return sprites;
    }

    void setAnim(HouseDatRecord& record, HouseAction action, std::initializer_list<std::int16_t> steps,
                 std::int32_t moveX, std::int32_t moveY) {
        kr::data::HouseAnimLoop& anim = record.anims[static_cast<std::size_t>(action)];
        std::copy(steps.begin(), steps.end(), anim.steps.begin());
        anim.count = static_cast<std::uint16_t>(steps.size());
        anim.moveX = moveX;
        anim.moveY = moveY;
    }

    HouseDatFile houseDat() {
        HouseDatRecord bakery;
        bakery.stonePic = kBody;
        bakery.woodPic = kWood;
        setAnim(bakery, HouseAction::Work1, {kIdle}, 0, 0); // never drawn without a worker
        setAnim(bakery, HouseAction::Idle, {kIdle}, 0, 0);
        setAnim(bakery, HouseAction::Flagpole, {kPole}, 5, -7);
        setAnim(bakery, HouseAction::Flag1, {kFlagA, kFlagB, kFlagA}, 10, -50);
        setAnim(bakery, HouseAction::Flag3, {kFlagB}, 0, 0); // Flag2 has no frames
        HouseDatFile file;
        file.records[7] = bakery;
        return file;
    }

    HouseTypeTable houseTypes() {
        HouseTypeTable table;
        table.types.resize(2);
        table.types[kBakery].id = kBakery;
        table.types[kBakery].scriptId = 7;
        table.types[kMarket].id = kMarket;
        table.types[kMarket].scriptId = 29; // no houses.dat record
        return table;
    }

    Terrain flatTerrain(std::uint8_t height) {
        Terrain terrain(8, 8);
        for (std::int32_t y = 0; y <= 8; ++y) {
            for (std::int32_t x = 0; x <= 8; ++x) {
                terrain.setVertexHeight(x, y, height);
            }
        }
        return terrain;
    }

    std::vector<SpriteInstance> collect(const Terrain& terrain, std::vector<HouseDrawItem> houses,
                                        std::uint32_t tick = 0, TileRect clip = {0, 0, 8, 8}) {
        std::vector<SpriteInstance> out;
        collectHouses(terrain.view(), houses, houseDat(), houseTypes(), houseGeometry(), kBase, clip, tick,
                      out);
        return out;
    }

}

TEST_CASE("a house draws its body, flagpole and flags at its position, lifted and in enum order",
          "[render]") {
    const Terrain terrain = flatTerrain(85); // lift 60
    const auto out = collect(terrain, {{kBakery, 2, 3, 4}});
    // Anchor (120, 160); sort key 160 - 20 + 15 (the wood frame's bottom is lower than the body's).
    const std::vector<SpriteInstance> expected{
        {20, 10, kBase + kBody, 155},
        {123, 63, spriteWithTeam(kBase + kPole, 3), 155},
        {130, 50, spriteWithTeam(kBase + kFlagA, 3), 155},
        {121, 102, spriteWithTeam(kBase + kFlagB, 3), 155},
    };
    CHECK(out == expected);
}

TEST_CASE("a house is lifted by the one vertex below the left of its position tile", "[render]") {
    Terrain terrain = flatTerrain(0);
    terrain.setVertexHeight(3, 5, 170); // lift 120
    const auto lifted = collect(terrain, {{kBakery, 0, 3, 4}});
    REQUIRE(!lifted.empty());
    CHECK(lifted[0].y == 160 - 120 - 90);
    CHECK(lifted[0].sortKey == 155); // no lift in the key

    // Other corners of the position tile and the plan do not move it.
    Terrain others = flatTerrain(0);
    others.setVertexHeight(4, 5, 170);
    others.setVertexHeight(3, 4, 170);
    others.setVertexHeight(2, 5, 170);
    CHECK(collect(others, {{kBakery, 0, 3, 4}})[0].y == 160 - 90);
}

TEST_CASE("house flags step with the tick and every layer keeps the body's sort key", "[render]") {
    const Terrain terrain = flatTerrain(0);
    for (const std::uint32_t tick : {1U, 4U}) {
        const auto out = collect(terrain, {{kBakery, 0, 3, 4}}, tick);
        REQUIRE(out.size() == 4);
        CHECK(out[2] == SpriteInstance{131, 112, spriteWithTeam(kBase + kFlagB, 1), 155});
    }
    CHECK(collect(terrain, {{kBakery, 0, 3, 4}}, 2)[2].sprite == spriteWithTeam(kBase + kFlagA, 1));
    CHECK(collect(terrain, {{kBakery, 255, 3, 4}})[1].sprite == kBase + kPole); // no colour past 254
}

TEST_CASE("houses sort among map objects by the body's key, objects first on a tie", "[render]") {
    Terrain terrain = flatTerrain(0);
    // A tree whose foot is 35 px below its tile corner: rows 2, 3 and 4 give keys 115, 155 and 195.
    std::vector<SpriteGeometry> trees(1);
    trees[0] = {20, 30, -10, 5};
    kr::render::MapElementTable elements{};
    elements[1].frameCount = 1;
    terrain.setTileObject(0, 4, 1);
    terrain.setTileObject(0, 3, 1);
    terrain.setTileObject(0, 2, 1);

    std::vector<SpriteInstance> out;
    kr::render::collectMapObjects(terrain.view(), elements, trees, {0, 0, 8, 8}, 0, out);
    const auto objects = static_cast<std::ptrdiff_t>(out.size());
    const std::vector<HouseDrawItem> houses{{kBakery, 0, 6, 4}, {kBakery, 1, 3, 4}};
    collectHouses(terrain.view(), houses, houseDat(), houseTypes(), houseGeometry(), kBase, {0, 0, 8, 8}, 0,
                  out);
    std::inplace_merge(
        out.begin(), out.begin() + objects, out.end(),
        [](const SpriteInstance& a, const SpriteInstance& b) { return a.sortKey < b.sortKey; });

    REQUIRE(out.size() == 3 + 2 * 4);
    CHECK(out[0].sortKey == 115);
    CHECK(out[1] == SpriteInstance{-10, 125, 0, 155}); // the tie: the object first
    CHECK(out[2].sprite == kBase + kBody);
    CHECK(out[2].x == 6 * 40 - 100); // houses keep their list order
    CHECK(out[6].sprite == kBase + kBody);
    CHECK(out[6].x == 3 * 40 - 100);
    CHECK(out[10].sortKey == 195);
}

TEST_CASE("houses without a record, of unknown types or outside the clip are skipped", "[render]") {
    const Terrain terrain = flatTerrain(0);
    CHECK(collect(terrain, {{kMarket, 0, 3, 4}, {9, 0, 3, 4}}).empty());
    CHECK(collect(terrain, {{kBakery, 0, 3, 4}}, 0, {0, 0, 3, 8}).empty());
    CHECK(collect(terrain, {{kBakery, 0, 3, 4}}, 0, {0, 5, 8, 8}).empty());
    CHECK(collect(terrain, {{kBakery, 0, 3, 4}}, 0, {3, 4, 4, 5}).size() == 4);
}

TEST_CASE("the house clip widens the object clip by the sprites' reach", "[render]") {
    // Reach: the body's 100 px left of the anchor, 3 tiles.
    CHECK(kr::render::houseSpriteReach(houseDat(), houseGeometry()) == 100);
    const kr::render::TerrainCamera camera{20.0F, 20.0F, 40.0F};
    const kr::render::Viewport viewport{400, 400}; // tiles 15..25 across and down
    const TileRect objects = kr::render::mapObjectClip(camera, viewport, 64, 64, 100);
    const TileRect houses = kr::render::houseClip(camera, viewport, 64, 64, 100);
    CHECK(houses == TileRect{objects.x0 - 3, objects.y0 - 3, objects.x1 + 3, objects.y1});
    CHECK(kr::render::houseClip(camera, viewport, 20, 20, 100).x1 == 20);
    // A view past the bottom right corner of a 12 x 12 map has no tiles of its own, yet the houses of the
    // last 3 rows and columns can reach into it.
    CHECK(kr::render::mapObjectClip(camera, viewport, 12, 12, 100).empty());
    CHECK(kr::render::houseClip(camera, viewport, 12, 12, 100) == TileRect{9, 9, 12, 12});
}

TEST_CASE("a house type's hidden animations are not drawn", "[render]") {
    // KaM Remake's tannery has Flag3 frames it never plays (sprites-houses.md §5.2).
    HouseTypeTable types = houseTypes();
    types.types[kBakery].hiddenActions = 1U << static_cast<unsigned>(HouseAction::Flag3);
    std::vector<SpriteInstance> out;
    const Terrain terrain = flatTerrain(0);
    const std::vector<HouseDrawItem> houses{{kBakery, 0, 3, 4}};
    collectHouses(terrain.view(), houses, houseDat(), types, houseGeometry(), kBase, {0, 0, 8, 8}, 0, out);
    REQUIRE(out.size() == 3);
    CHECK(out[2].sprite == spriteWithTeam(kBase + kFlagA, 1));
}

TEST_CASE("Bakery flag pixels under the team mask are the KaM grey or white", "[render][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::filesystem::path kam(kamDir);
    const auto houses =
        kr::data::readRxx(kam / "data" / "Sprites" / "Houses_a.rxx", kr::data::RxxLayout::Standard);
    REQUIRE(houses.ok());
    const auto dat = kr::data::readHouseDat(kam / "data" / "defines" / "houses.dat");
    INFO(dat.message);
    REQUIRE(dat.ok());
    REQUIRE(dat.file.records[7].has_value()); // bakery
    const kr::data::HouseAnimLoop& flag = dat.file.records[7]->anim(HouseAction::Flag1);
    REQUIRE(flag.count > 0);
    std::size_t masked = 0;
    std::size_t other = 0;
    for (std::size_t frame = 0; frame < flag.count; ++frame) {
        const kr::data::RxxSprite& sprite =
            houses.file.sprites.at(static_cast<std::size_t>(flag.steps[frame]));
        INFO("sprite " << sprite.index);
        REQUIRE(sprite.hasTeamMask);
        for (std::size_t i = 0; i < sprite.teamMask.size(); ++i) {
            if (sprite.teamMask[i] == 0) {
                continue;
            }
            const std::uint8_t r = sprite.rgba[i * 4];
            const bool grey = r == 0x10 || r == 0xFF;
            ++(grey && sprite.rgba[i * 4 + 1] == r && sprite.rgba[i * 4 + 2] == r ? masked : other);
        }
    }
    INFO(masked << " masked pixels grey or white, " << other << " other");
    CHECK(masked > 0);
    CHECK(other == 0);
}
