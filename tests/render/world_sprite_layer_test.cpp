#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/terrain.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

using kr::data::HouseAction;
using kr::data::HouseDatFile;
using kr::data::HouseDatRecord;
using kr::data::HouseTypeTable;
using kr::render::collectHouses;
using kr::render::HouseDrawItem;
using kr::render::SpriteGeometry;
using kr::render::SpriteInstance;
using kr::render::SpriteSorter;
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
    constexpr std::int16_t kWorkA = 8; // Work2 frames
    constexpr std::int16_t kWorkB = 9;
    constexpr std::int16_t kWorkC = 10;
    constexpr std::int16_t kSmoke = 11;
    constexpr std::int16_t kPile = 12;   // SupplyIn[0][n - 1] is kPile + n - 1
    constexpr std::int16_t kBeastA = 13; // swine farm beast 1 by stage
    constexpr std::int16_t kBeastB = 14;
    constexpr std::int16_t kBeastC = 15;
    constexpr std::int16_t kBeastD = 16;
    constexpr std::uint32_t kBase = 100; // archiveBase of the houses archive
    constexpr std::uint8_t kBakery = 0;  // type ids
    constexpr std::uint8_t kMarket = 1;
    constexpr std::uint8_t kSwineFarm = 2;
    constexpr std::int32_t kKey = kr::render::kSortKeyScale; // sort key units per sprite pixel

    std::vector<SpriteGeometry> houseGeometry() {
        std::vector<SpriteGeometry> sprites(17);
        for (std::size_t slot = kWorkA; slot < sprites.size(); ++slot) {
            sprites[slot] = {6, 6, 0, 0};
        }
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
        setAnim(bakery, HouseAction::Work2, {kWorkA, kWorkB, kWorkC}, 0, 0);
        setAnim(bakery, HouseAction::Smoke, {kSmoke}, 0, 0);
        setAnim(bakery, HouseAction::Idle, {kIdle}, 0, 0);
        for (std::size_t level = 0; level < 5; ++level) {
            bakery.supplyIn[0][level] = static_cast<std::int16_t>(kPile + level);
        }
        setAnim(bakery, HouseAction::Flagpole, {kPole}, 5, -7);
        setAnim(bakery, HouseAction::Flag1, {kFlagA, kFlagB, kFlagA}, 10, -50);
        setAnim(bakery, HouseAction::Flag3, {kFlagB}, 0, 0); // Flag2 has no frames
        HouseDatFile file;
        // Swine farm beast 1: age 1 loops two frames, age 2 one frame, age 3 another.
        const auto setBeast = [&file](std::size_t age, std::initializer_list<std::int16_t> steps) {
            kr::data::HouseAnimLoop& anim = file.beasts[kr::data::houseDatBeastIndex(0, 1, age)];
            std::copy(steps.begin(), steps.end(), anim.steps.begin());
            anim.count = static_cast<std::uint16_t>(steps.size());
        };
        setBeast(0, {kBeastA, kBeastB});
        setBeast(1, {kBeastC});
        setBeast(2, {kBeastD});
        file.records[7] = bakery;
        return file;
    }

    HouseTypeTable houseTypes() {
        HouseTypeTable table;
        table.types.resize(3);
        table.types[kSwineFarm].id = kSwineFarm;
        table.types[kSwineFarm].key = "swine_farm";
        table.types[kSwineFarm].beastAnimSet = 0;
        table.types[kSwineFarm].scriptId = 7; // the bakery's record stands in for the animations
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
    // Every layer is shaded by the fog at the foot: the row below the position row, the tile's two vertices
    // (the test plan is empty), and carries the lift.
    const std::uint32_t fog = kr::render::fogFootCode(kr::render::FogFoot::House, 5);
    const std::uint32_t span = kr::render::fogFootSpan(3, 4);
    const std::vector<SpriteInstance> expected{
        {20, 10, kBase + kBody, 155 * kKey, kr::render::kRevealFull, fog, span, 60},
        {123, 63, spriteWithTeam(kBase + kPole, 3), 155 * kKey, kr::render::kRevealFull, fog, span, 60},
        {130, 50, spriteWithTeam(kBase + kFlagA, 3), 155 * kKey, kr::render::kRevealFull, fog, span, 60},
        {121, 102, spriteWithTeam(kBase + kFlagB, 3), 155 * kKey, kr::render::kRevealFull, fog, span, 60},
    };
    CHECK(out == expected);
}

TEST_CASE("a working house draws its Work frame by the step, plus smoke; an idle one draws Idle",
          "[render]") {
    const Terrain terrain = flatTerrain(0);
    HouseDrawItem working{kBakery, 0, 3, 4};
    working.state = kr::sim::HouseWorkState::Work;
    working.work = HouseAction::Work2;
    working.workStep = 5; // frame (5 - 1) mod 3
    auto out = collect(terrain, {working}, 7);
    // Body, Work2, Smoke, Flagpole, Flag1 (tick 7 mod 3), Flag3.
    REQUIRE(out.size() == 6);
    CHECK(out[1].sprite == spriteWithTeam(kBase + kWorkB, 1));
    CHECK(out[2].sprite == spriteWithTeam(kBase + kSmoke, 1));
    working.workStep = 0; // the step before the first tick still shows frame 0
    CHECK(collect(terrain, {working}, 7)[1].sprite == spriteWithTeam(kBase + kWorkA, 1));
    working.work = std::nullopt; // no house step: smoke only
    out = collect(terrain, {working});
    REQUIRE(out.size() == 5);
    CHECK(out[1].sprite == spriteWithTeam(kBase + kSmoke, 1));

    HouseDrawItem idle{kBakery, 0, 3, 4};
    idle.state = kr::sim::HouseWorkState::Idle;
    out = collect(terrain, {idle});
    REQUIRE(out.size() == 5);
    CHECK(out[2].sprite == spriteWithTeam(kBase + kIdle, 1)); // after the flagpole
    for (const SpriteInstance& sprite : out) {
        CHECK(sprite.sprite != spriteWithTeam(kBase + kSmoke, 1));
    }
}

TEST_CASE("beasts draw per grown slot at stage min(age, 3), between the house layers and Work", "[render]") {
    const Terrain terrain = flatTerrain(0);
    HouseDrawItem farm{kSwineFarm, 0, 3, 4};
    farm.state = kr::sim::HouseWorkState::Work;
    farm.work = HouseAction::Work2;
    farm.workStep = 1;
    // Slot 1 is the only beast in the test data. Layers: body, smoke, pole, flags (2), beast, Work2.
    const auto draw = [&](std::uint8_t age) {
        farm.beastAge = {0, age, 0, 0, 0};
        return collect(terrain, {farm}, 3);
    };
    CHECK(draw(0).size() == 6);
    const auto young = draw(1); // tick 3 mod 2 frames
    REQUIRE(young.size() == 7);
    CHECK(young[5].sprite == kBase + kBeastB);                   // no team colour
    CHECK(young[6].sprite == spriteWithTeam(kBase + kWorkA, 1)); // the breeder stays on top
    CHECK(draw(2)[5].sprite == kBase + kBeastC);
    CHECK(draw(3)[5].sprite == kBase + kBeastD);
    CHECK(draw(200)[5].sprite == kBase + kBeastD); // clamped to stage 3
}

TEST_CASE("ware piles follow the count, capped at five, without team colour", "[render]") {
    const Terrain terrain = flatTerrain(0);
    HouseDrawItem item{kBakery, 0, 3, 4};
    item.wareIn[0] = 3;
    auto out = collect(terrain, {item});
    REQUIRE(out.size() == 5);
    CHECK(out[1].sprite == kBase + kPile + 2); // right after the body
    item.wareIn[0] = 9;
    CHECK(collect(terrain, {item})[1].sprite == kBase + kPile + 4);
    item.wareIn[0] = 0;
    CHECK(collect(terrain, {item}).size() == 4);
}

TEST_CASE("a house is lifted by the one vertex below the left of its position tile", "[render]") {
    Terrain terrain = flatTerrain(0);
    terrain.setVertexHeight(3, 5, 170); // lift 120
    const auto lifted = collect(terrain, {{kBakery, 0, 3, 4}});
    REQUIRE(!lifted.empty());
    CHECK(lifted[0].y == 160 - 120 - 90);
    CHECK(lifted[0].sortKey == 155 * kKey); // no lift in the key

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
        CHECK(out[2] == SpriteInstance{131, 112, spriteWithTeam(kBase + kFlagB, 1), 155 * kKey,
                                       kr::render::kRevealFull,
                                       kr::render::fogFootCode(kr::render::FogFoot::House, 5),
                                       kr::render::fogFootSpan(3, 4), 0});
    }
    CHECK(collect(terrain, {{kBakery, 0, 3, 4}}, 2)[2].sprite == spriteWithTeam(kBase + kFlagA, 1));
    CHECK(collect(terrain, {{kBakery, 255, 3, 4}})[1].sprite == kBase + kPole); // no colour past 254
}

TEST_CASE("houses sort among map objects by the body's key, objects first on a tie", "[render]") {
    Terrain terrain = flatTerrain(0);
    // A tree whose foot is 35 px below its tile corner: rows 2, 3 and 4 give keys 115, 155 and 195 px.
    std::vector<SpriteGeometry> trees(1);
    trees[0] = {20, 30, -10, 5};
    kr::render::MapElementTable elements{};
    elements[1].frameCount = 1;
    terrain.setTileObject(0, 4, 1);
    terrain.setTileObject(0, 3, 1);
    terrain.setTileObject(0, 2, 1);

    std::vector<SpriteInstance> out;
    kr::render::collectMapObjects(terrain.view(), elements, trees, {0, 0, 8, 8}, 0, out);
    const std::vector<HouseDrawItem> houses{{kBakery, 0, 6, 4}, {kBakery, 1, 3, 4}};
    collectHouses(terrain.view(), houses, houseDat(), houseTypes(), houseGeometry(), kBase, {0, 0, 8, 8}, 0,
                  out);
    // A unit sprite added last with the same key as the houses (in 1/5 px) stays after them on the tie.
    const auto base =
        static_cast<std::uint32_t>(out.size()); // what addSprites returns: after objects and houses
    out.push_back({0, 0, 999, 155 * kKey});
    SpriteSorter sorter;
    sorter.sort(out);

    // The order of the whole-pixel keys of before: the keys are only scaled by 5.
    REQUIRE(out.size() == 3 + 2 * 4 + 1);
    CHECK(out[0].sortKey == 115 * kKey);
    CHECK(out[1] == SpriteInstance{-10, 125, 0, 155 * kKey, kr::render::kRevealFull,
                                   kr::render::fogFootCode(kr::render::FogFoot::Ground, 3),
                                   kr::render::fogFootSpan(0, 0), 0}); // the tie: the object first
    CHECK(out[2].sprite == kBase + kBody);
    CHECK(out[2].x == 6 * 40 - 100); // houses keep their list order
    CHECK(out[6].sprite == kBase + kBody);
    CHECK(out[6].x == 3 * 40 - 100);
    CHECK(out[10].sprite == 999);
    CHECK(out[11].sortKey == 195 * kKey);

    // The order names each sprite by its place in the list before sorting: three objects, the houses'
    // layers, then the added sprite at ase.
    CHECK(base == 3 + 2 * 4);
    const std::vector<std::uint32_t> expected{0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 2};
    CHECK(std::vector<std::uint32_t>(sorter.order().begin(), sorter.order().end()) == expected);
}

TEST_CASE("the sprite sorter is stable and reuses its buffers", "[render]") {
    // A flag 0.01 tile (2 key units) in front of or behind its bearer no longer ties with it.
    std::vector<SpriteInstance> list{{0, 0, 1, 500}, {0, 0, 2, -7}, {0, 0, 3, 498}, {0, 0, 4, 500},
                                     {0, 0, 5, 502}, {0, 0, 6, -7}, {0, 0, 7, 500}};
    SpriteSorter sorter;
    sorter.sort(list);
    std::vector<std::uint32_t> order;
    for (const SpriteInstance& sprite : list) {
        order.push_back(sprite.sprite);
    }
    CHECK(order == std::vector<std::uint32_t>{2, 6, 3, 1, 4, 7, 5});
    // Ties (the keys -7 and 500) keep the order of addition; the indices are 0-based.
    CHECK(std::vector<std::uint32_t>(sorter.order().begin(), sorter.order().end()) ==
          std::vector<std::uint32_t>{1, 5, 2, 0, 3, 6, 4});

    // Two buffers swap places; once both are as large as the list, sorting it again allocates nothing.
    sorter.sort(list);
    const SpriteInstance* first = list.data();
    sorter.sort(list);
    const SpriteInstance* second = list.data();
    sorter.sort(list);
    CHECK(list.data() == first);
    sorter.sort(list);
    CHECK(list.data() == second);
    CHECK(list[0].sprite == 2);
    CHECK(list[6].sprite == 5);

    std::vector<SpriteInstance> empty;
    sorter.sort(empty);
    CHECK(empty.empty());
}

TEST_CASE("global sprite slots run through the trees, houses and units archives", "[render]") {
    const auto sprite = [](std::uint16_t width, std::uint16_t height) {
        kr::data::RxxSprite result;
        result.present = true;
        result.width = width;
        result.height = height;
        result.rgba.resize(std::size_t{width} * height * 4);
        return result;
    };
    const std::vector<kr::data::RxxSprite> trees{sprite(4, 4), kr::data::RxxSprite{}};
    const std::vector<kr::data::RxxSprite> houses{sprite(5, 6), sprite(7, 8), sprite(9, 3)};
    const std::vector<kr::data::RxxSprite> units{kr::data::RxxSprite{}, sprite(2, 11)};
    const std::array<std::span<const kr::data::RxxSprite>, kr::render::kWorldArchiveCount> archives{
        trees, houses, units};
    CHECK(kr::render::spriteArchiveBases(archives) == std::vector<std::uint32_t>{0, 2, 5, 7});

    // The atlas is indexed by global slot: base + 0-based index in the archive.
    const auto layout = kr::render::packSprites(archives, 64);
    REQUIRE(layout.entries.size() == 7);
    CHECK(layout.entries[0].width == 4);
    CHECK(layout.entries[1].width == 0);
    CHECK((layout.entries[2 + 1].width == 7 && layout.entries[2 + 1].height == 8));
    CHECK(layout.entries[5 + 0].width == 0);
    CHECK((layout.entries[5 + 1].width == 2 && layout.entries[5 + 1].height == 11));

    const std::array<std::span<const kr::data::RxxSprite>, kr::render::kWorldArchiveCount> noHouses{
        trees, {}, units};
    CHECK(kr::render::spriteArchiveBases(noHouses) == std::vector<std::uint32_t>{0, 2, 2, 4});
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
        REQUIRE(sprite.hasMask);
        for (std::size_t i = 0; i < sprite.mask.size(); ++i) {
            if (sprite.mask[i] == 0) {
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

// T14 of docs/archive/reviews/units.md: unit masks have no id limit (only KaM Remake's houses have one), so
// animal sprites carry team mask pixels too (palette 24..30 in the original) and the caller draws animals
// with team 0. Checked in both archives, Units_a.rxx being the one the world draws.
TEST_CASE("animal sprites of the real units archives have team mask pixels", "[render][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::filesystem::path kam(kamDir);
    const auto dat = kr::data::readUnitDat(kam / "data" / "defines" / "unit.dat");
    INFO(dat.message);
    REQUIRE(dat.ok());
    for (const char* name : {"Units.rxx", "Units_a.rxx"}) {
        INFO(name);
        const auto units =
            kr::data::readRxx(kam / "data" / "Sprites" / name, kr::data::RxxLayout::WithBodyBounds);
        REQUIRE(units.ok());
        std::size_t masked = 0;
        for (std::size_t slot = 30; slot <= 37; ++slot) { // wolf .. duck
            for (const kr::data::UnitDirectionLoops& loops : dat.file.records.at(slot).anims) {
                for (const kr::data::AnimLoop& loop : loops) {
                    for (std::size_t frame = 0; frame < loop.count; ++frame) {
                        const auto index = static_cast<std::size_t>(loop.steps[frame]);
                        if (index >= units.file.sprites.size()) {
                            continue;
                        }
                        const kr::data::RxxSprite& sprite = units.file.sprites[index];
                        masked += static_cast<std::size_t>(
                            std::count_if(sprite.mask.begin(), sprite.mask.end(),
                                          [](std::uint8_t value) { return value != 0; }));
                    }
                }
            }
        }
        INFO(masked << " team mask pixels in animal sprites");
        CHECK(masked > 0);
    }
}

TEST_CASE("a house under construction draws revealed bodies and its supplies, nothing else", "[render]") {
    const Terrain terrain = flatTerrain(0);
    std::vector<SpriteGeometry> sprites = houseGeometry();
    sprites.resize(272);
    for (std::size_t slot = 259; slot < 272; ++slot) {
        sprites[slot] = {8, 8, -4, -4}; // a pivot the supplies must not add
    }
    HouseDatFile dat = houseDat();
    dat.records[7]->buildSupply[0][1] = {10, -20};
    dat.records[7]->buildSupply[1][2] = {30, -40};
    const auto collectSite = [&](const HouseDrawItem& item) {
        std::vector<SpriteInstance> out;
        collectHouses(terrain.view(), std::array{item}, dat, houseTypes(), sprites, kBase, {0, 0, 8, 8}, 0,
                      out);
        return out;
    };
    // Anchor (120, 160), sort key 160 - 20 + 15 as for a finished house.
    HouseDrawItem site{kBakery, 0, 3, 4};
    site.build = kr::sim::BuildState::Wood;
    site.woodStep = 30000;
    site.stoneStep = 0;
    site.woodSupply = 2;
    site.stoneSupply = 3;
    site.wareIn[0] = 4; // a finished house's piles, animations and flags stay out
    site.state = kr::sim::HouseWorkState::Work;
    const std::uint32_t fog = kr::render::fogFootCode(kr::render::FogFoot::House, 5);
    const std::uint32_t span = kr::render::fogFootSpan(3, 4);
    constexpr std::uint32_t kFull = kr::render::kRevealFull;
    CHECK(collectSite(site) ==
          std::vector<SpriteInstance>{{25, 80, kBase + kWood, 155 * kKey, 30000, fog, span, 0},
                                      {130, 140, kBase + 260, 155 * kKey, kFull, fog, span, 0},
                                      {150, 120, kBase + 268, 155 * kKey, kFull, fog, span, 0}});

    site.build = kr::sim::BuildState::Stone;
    site.woodStep = 65535;
    site.stoneStep = 100;
    site.woodSupply = 9; // clamped to the sixth sprite
    site.stoneSupply = 0;
    CHECK(collectSite(site) ==
          std::vector<SpriteInstance>{{25, 80, kBase + kWood, 155 * kKey, kFull, fog, span, 0},
                                      {20, 70, kBase + kBody, 155 * kKey, 100, fog, span, 0},
                                      {120 + dat.records[7]->buildSupply[0][5].moveX,
                                       160 + dat.records[7]->buildSupply[0][5].moveY, kBase + 264, 155 * kKey,
                                       kFull, fog, span, 0}});

    site.build = kr::sim::BuildState::Fenced; // progress 0: no body
    site.woodStep = 0;
    site.stoneStep = 0;
    site.woodSupply = 1;
    const auto fenced = collectSite(site);
    REQUIRE(fenced.size() == 1);
    CHECK(fenced[0].sprite == kBase + 259);
}

TEST_CASE("houseFireLevel shows Fire N while damage exceeds (N - 1) * maxHealth / 8", "[render][house]") {
    using kr::render::houseFireLevel;
    CHECK(houseFireLevel(0, 800) == 0);
    CHECK(houseFireLevel(1, 800) == 1);
    CHECK(houseFireLevel(100, 800) == 1);
    CHECK(houseFireLevel(101, 800) == 2);
    CHECK(houseFireLevel(700, 800) == 7);
    CHECK(houseFireLevel(701, 800) == 8);
    CHECK(houseFireLevel(799, 800) == 8);
}
