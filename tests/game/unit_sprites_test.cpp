#include <kr/content/original_map.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/unit_pick.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

using kr::data::UnitAction;
using kr::data::UnitDirection;
using kr::game::WorldDrawBatch;
using kr::game::WorldDrawList;
using kr::render::SpriteGeometry;
using kr::render::SpriteInstance;
using kr::sim::Direction;
using kr::sim::TilePos;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    // Ids of assets_src/units/units.json.
    constexpr UnitType kSerf{0};
    constexpr UnitType kMilitia{14};
    constexpr UnitType kBowman{17};
    constexpr UnitType kPikeman{20};
    constexpr UnitType kScout{21};
    constexpr UnitType kFish{29};

    constexpr std::uint32_t kArchiveBase = 1000;
    constexpr std::size_t kSyntheticSprites = 100;
    constexpr std::array<Direction, 8> kDirections{Direction::N, Direction::NE, Direction::E, Direction::SE,
                                                   Direction::S, Direction::SW, Direction::W, Direction::NW};
    using Members = std::vector<World::MemberPlacement>;

    kr::data::UnitTypeTable unitTypes() {
        const kr::data::UnitTypesResult result =
            kr::data::readUnitTypes(fs::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(result.ok());
        return result.table;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const kr::data::TerrainKindsResult kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    // A store whose position (x, y) covers x-2..x, y-2..y.
    kr::data::HouseTypeTable houseTypes() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        table.types.push_back(
            {.id = 0, .key = "store", .scriptId = 11, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    World makeWorld(const kr::data::UnitDatFile& dat, kr::sim::Terrain terrain = kr::sim::Terrain(12, 12)) {
        constexpr std::uint64_t kSeed = 1; // a fixed match seed
        return World(std::move(terrain), kSeed, houseTypes(),
                     kr::sim::makeUnitDefinitions(unitTypes(), dat, {}), passabilityRules());
    }

    // Every loop has 4 frames; frame i of direction d is sprite 10 d + i + 1.
    kr::data::UnitDatFile syntheticDat() {
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        for (kr::data::UnitDatRecord& record : dat.records) {
            record.stats.hitPoints = 5;
            for (kr::data::UnitDirectionLoops& loops : record.anims) {
                for (std::size_t d = 0; d < loops.size(); ++d) {
                    loops[d].count = 4;
                    for (std::size_t i = 0; i < 4; ++i) {
                        loops[d].steps[i] = static_cast<std::int16_t>(10 * d + i + 1);
                    }
                }
            }
        }
        // The serf has no hand frames, so each unit here draws its body alone; T11 checks the hand layer on
        // the real files.
        auto& serf = dat.records[unitTypes().types[static_cast<std::size_t>(kSerf)].datRecord];
        for (auto hand = static_cast<std::size_t>(UnitAction::WalkArm);
             hand <= static_cast<std::size_t>(UnitAction::WalkBooty2); ++hand) {
            serf.anims[hand] = {};
        }
        return dat;
    }

    std::vector<SpriteGeometry> syntheticSprites() {
        std::vector<SpriteGeometry> sprites(kSyntheticSprites);
        for (std::size_t i = 0; i < sprites.size(); ++i) {
            sprites[i] = {8, 16, -4, static_cast<std::int16_t>(-10 - static_cast<std::int32_t>(i % 7))};
        }
        return sprites;
    }

    WorldDrawList build(const World& world, const kr::data::UnitDatFile& dat,
                        std::span<const SpriteGeometry> sprites,
                        const kr::game::WorldDrawFilter& filter = {}) {
        WorldDrawList list;
        kr::game::buildWorldDrawList(world, dat, {sprites, kArchiveBase}, kr::core::Fixed::fromInt(1),
                                     static_cast<std::uint32_t>(world.tickCount()), filter, list);
        return list;
    }

    std::uint32_t slotOf(const SpriteInstance& sprite) {
        return (sprite.sprite & kr::render::kSpriteSlotMask) - kArchiveBase;
    }
    std::uint8_t teamOf(const SpriteInstance& sprite) {
        return static_cast<std::uint8_t>(sprite.sprite >> kr::render::kSpriteSlotBits);
    }

    // Records the calls addWorldDrawList makes.
    struct FakeLayer {
        struct Call {
            bool houses = false;
            std::size_t count = 0;
        };
        std::vector<Call> calls;
        std::vector<SpriteInstance> sprites;
        std::vector<kr::render::HouseDrawItem> houses;

        // Like WorldSpriteLayer: the frame index of the first sprite added, here counting sprites only.
        std::uint32_t addSprites(std::span<const SpriteInstance> added) {
            const auto base = static_cast<std::uint32_t>(sprites.size());
            calls.push_back({false, added.size()});
            sprites.insert(sprites.end(), added.begin(), added.end());
            return base;
        }
        void addHouses(std::span<const kr::render::HouseDrawItem> added) {
            calls.push_back({true, added.size()});
            houses.insert(houses.end(), added.begin(), added.end());
        }
    };

    bool flagBehind(Direction direction) {
        return direction == Direction::SE || direction == Direction::S || direction == Direction::SW ||
               direction == Direction::W;
    }

    // The real game files, read once; nullopt without KR_KAM_REMAKE_DIR.
    struct RealData {
        kr::data::UnitDatFile dat;
        std::vector<SpriteGeometry> sprites;
    };

    const std::optional<RealData>& realData() {
        static const std::optional<RealData> data = []() -> std::optional<RealData> {
            const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
            if (dir == nullptr) {
                return std::nullopt;
            }
            const fs::path kam(dir);
            kr::data::UnitDatResult dat = kr::data::readUnitDat(kam / "data" / "defines" / "unit.dat");
            REQUIRE(dat.ok());
            const kr::data::RxxReadResult rxx = kr::data::readRxx(kam / "data" / "Sprites" / "Units.rxx",
                                                                  kr::data::RxxLayout::WithBodyBounds);
            REQUIRE(rxx.ok());
            return RealData{std::move(dat.file), kr::render::spriteGeometry(rxx.file.sprites)};
        }();
        return data;
    }

    // Places `type` facing `direction` at `tile`: a one-member group for warriors, a single unit otherwise.
    // Fully fed, so no hunger or death bubble joins its sprites (economy-g4-people.md T1).
    void place(World& world, UnitType type, Direction direction, TilePos tile, std::uint8_t owner = 0) {
        const std::int32_t fed = unitTypes().rules.maxCondition;
        if (unitTypes().types[static_cast<std::size_t>(type)].groupType) {
            REQUIRE_FALSE(world.insertGroup(owner, direction, 1, Members{{type, tile, fed}}).empty());
        } else {
            REQUIRE_FALSE(world.insertUnit(type, owner, tile, direction, fed).empty());
        }
    }

    // unit-render.md §5, columns N..NW.
    struct FlagOffsets {
        UnitType bearer;
        std::array<std::int32_t, 8> x;
        std::array<std::int32_t, 8> y;
    };
    const std::array<FlagOffsets, 4> kFlagOffsets{{
        {kMilitia, {10, -1, 2, 1, -6, -10, 4, 13}, {28, 30, 30, 26, 25, 24, 25, 27}},
        {kPikeman, {6, 5, 7, -3, -10, -4, 10, 9}, {23, 25, 25, 21, 20, 19, 20, 22}},
        {kBowman, {8, 6, 6, -6, -8, -3, 8, 6}, {28, 30, 30, 26, 25, 24, 25, 27}},
        {kScout, {6, 2, 3, -5, -10, -8, 5, 6}, {4, 16, 16, 4, 5, 2, 3, 4}},
    }};

}

TEST_CASE("Per player units, flags and houses come in KaM Remake's order of addition, animals last",
          "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    // Player 1 first, so pool slots do not follow owners.
    REQUIRE_FALSE(world.insertUnit(kSerf, 1, {1, 1}, Direction::S, 0).empty());
    place(world, kMilitia, Direction::N, {3, 1}, 1);
    REQUIRE_FALSE(world.insertBuiltHouse(0, 1, 9, 3).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, kr::sim::kNatureOwner, {1, 10}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {2, 5}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {1, 5}, Direction::S, 0).empty());
    place(world, kBowman, Direction::S, {4, 5}, 0);
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty());

    const WorldDrawList list = build(world, dat, sprites);
    using Kind = WorldDrawBatch::Kind;
    CHECK(list.batches == std::vector<WorldDrawBatch>{{Kind::Sprites, 0, 4},
                                                      {Kind::Houses, 0, 1},
                                                      {Kind::Sprites, 4, 7},
                                                      {Kind::Houses, 1, 2},
                                                      {Kind::Sprites, 7, 8}});
    // Player 0: serfs in slot order, the bowman, his flag.
    CHECK(list.sprites[0].x == 2 * 40 + 20 - 4);
    CHECK(list.sprites[1].x == 1 * 40 + 20 - 4);
    CHECK(list.sprites[2].x == 4 * 40 + 20 - 4);
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(teamOf(list.sprites[i]) == 1);
    }
    CHECK(list.houses[0].owner == 0);
    CHECK(list.houses[1].owner == 1);
    for (std::size_t i = 4; i < 7; ++i) {
        CHECK(teamOf(list.sprites[i]) == 2);
    }
    // T14: the animal carries no team colour.
    CHECK(teamOf(list.sprites[7]) == 0);
    CHECK(list.sprites[7].x == 1 * 40 + 20 - 4);

    FakeLayer layer;
    kr::game::addWorldDrawList(list, layer);
    REQUIRE(layer.calls.size() == 5);
    CHECK(layer.calls[1].houses);
    CHECK(layer.calls[3].houses);
    CHECK(layer.sprites == list.sprites);

    // Sorted, the keys win over the order of addition: player 1's units on row 1 come first.
    std::vector<SpriteInstance> sorted = layer.sprites;
    kr::render::SpriteSorter sorter;
    sorter.sort(sorted);
    CHECK(teamOf(sorted[0]) == 2); // row 1 first
}

TEST_CASE("Ties between players' units keep the player order", "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    REQUIRE_FALSE(world.insertUnit(kSerf, 2, {1, 4}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {3, 4}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, kr::sim::kNatureOwner, {5, 4}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, 1, {7, 4}, Direction::S, 0).empty());

    FakeLayer layer;
    kr::game::addWorldDrawList(build(world, dat, sprites), layer);
    kr::render::SpriteSorter sorter;
    sorter.sort(layer.sprites);
    REQUIRE(layer.sprites.size() == 4);
    CHECK(layer.sprites[0].sortKey == layer.sprites[3].sortKey);
    CHECK(teamOf(layer.sprites[0]) == 1);
    CHECK(teamOf(layer.sprites[1]) == 2);
    CHECK(teamOf(layer.sprites[2]) == 3);
    CHECK(teamOf(layer.sprites[3]) == 0);
}

TEST_CASE("Group flags advance with the animation clock while the world stands still",
          "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    place(world, kMilitia, Direction::S, {2, 2});
    const auto flagSlot = [&](std::uint32_t animTick) {
        WorldDrawList list;
        kr::game::buildWorldDrawList(world, dat, {sprites, kArchiveBase}, kr::core::Fixed::fromInt(1),
                                     animTick, {}, list);
        REQUIRE(list.sprites.size() == 2); // the bearer, then the flag
        return slotOf(list.sprites[1]);
    };

    CHECK(flagSlot(1) == flagSlot(0) + 1);
    CHECK(flagSlot(2) == flagSlot(0) + 2);
    CHECK(world.tickCount() == 0);
}

TEST_CASE("A step of -1 draws nothing: the body and the flag are skipped separately",
          "[game][unit_sprites]") {
    kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    const kr::data::UnitTypeTable types = unitTypes();
    const auto record = [&](UnitType type) -> kr::data::UnitDatRecord& {
        return dat.records[types.types[static_cast<std::size_t>(type)].datRecord];
    };
    // Militia facing S shows walk step stillFrames[S] mod 4; bowman flags have no frames.
    const std::size_t south = static_cast<std::size_t>(UnitDirection::S);
    record(kMilitia)
        .anims[static_cast<std::size_t>(UnitAction::Walk)][south]
        .steps[types.render.stillFrames[south] % 4] = -1;
    for (kr::data::AnimLoop& loop : record(kBowman).anims[static_cast<std::size_t>(UnitAction::WalkArm)]) {
        loop.steps.fill(-1);
    }
    record(kSerf).anims[static_cast<std::size_t>(UnitAction::Walk)][south].count = 0;

    World world = makeWorld(dat);
    place(world, kMilitia, Direction::S, {2, 2});
    place(world, kBowman, Direction::S, {5, 2});
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {8, 2}, Direction::S, 0).empty());

    const WorldDrawList list = build(world, dat, sprites);
    // Militia body skipped, bowman body drawn, serf (empty loop) skipped; then only the militia flag.
    REQUIRE(list.sprites.size() == 2);
    CHECK(list.sprites[0].x == 5 * 40 + 20 - 4);
    const std::int16_t flagStep =
        record(kMilitia).anims[static_cast<std::size_t>(UnitAction::WalkArm)][south].steps[0];
    CHECK(slotOf(list.sprites[1]) == static_cast<std::uint32_t>(flagStep));
    // Its still frame is gone too, so the bearer's key falls back to the feet alone.
    CHECK(list.sprites[1].sortKey == 5 * (2 * 40 + 24) - 2);
}

TEST_CASE("Visible tiles leave out units, flags and houses on hidden tiles", "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    place(world, kMilitia, Direction::S, {2, 2});
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {2, 8}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty());

    CHECK(build(world, dat, sprites).sprites.size() == 3);
    CHECK(build(world, dat, sprites).houses.size() == 1);
    const kr::sim::TerrainView view = world.terrainView();
    std::vector<std::uint8_t> visible(static_cast<std::size_t>(view.width * view.height), 0);
    for (std::int32_t x = 0; x < view.width; ++x) {
        visible[view.tileIndex(x, 8)] = 1;
    }
    const WorldDrawList list = build(world, dat, sprites, {.visibleTiles = visible, .ownHand = {}});
    REQUIRE(list.sprites.size() == 1);
    CHECK(list.sprites[0].y < 8 * 40 + 24);
    // Row 8 crosses the house's footprint (rows 7 to 9), yet lights no vertex: every vertex needs all its
    // tiles visible, and those of vertex rows 8 and 9 reach rows 7 and 9.
    CHECK(list.houses.empty());
    // Rows 9 and 10 light vertex row 10, the bottom edge of the view extent: another hand's house is drawn
    // while any vertex of it is lit.
    for (std::int32_t x = 0; x < view.width; ++x) {
        visible[view.tileIndex(x, 8)] = 0;
        visible[view.tileIndex(x, 9)] = 1;
        visible[view.tileIndex(x, 10)] = 1;
    }
    CHECK(build(world, dat, sprites, {.visibleTiles = visible, .ownHand = {}}).houses.size() == 1);
    std::ranges::fill(visible, std::uint8_t{0});
    for (std::int32_t x = 0; x < view.width; ++x) {
        visible[view.tileIndex(x, 10)] = 1;
    }
    CHECK(build(world, dat, sprites, {.visibleTiles = visible, .ownHand = {}}).houses.empty());
}

TEST_CASE("Only units and flags whose tile lies in the unit clip are drawn", "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    place(world, kMilitia, Direction::S, {2, 2});
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {6, 6}, Direction::S, 0).empty());
    REQUIRE_FALSE(world.insertBuiltHouse(0, 0, 9, 9).empty());

    // [3, 12) x [3, 12): the militia and his flag are out, the serf in; houses are the layer's to clip.
    const WorldDrawList list =
        build(world, dat, sprites, {.unitClip = {3, 3, 12, 12}, .visibleTiles = {}, .ownHand = {}});
    REQUIRE(list.sprites.size() == 1);
    CHECK(list.sprites[0].x == 6 * 40 + 20 - 4);
    CHECK(list.houses.size() == 1);
    CHECK(build(world, dat, sprites, {.unitClip = {2, 2, 3, 3}, .visibleTiles = {}, .ownHand = {}})
              .sprites.size() == 2);
}

TEST_CASE("The unit clip is the view widened by KaM Remake's 2 tile margin", "[game][unit_sprites]") {
    kr::render::TerrainCamera camera;
    camera.centreX = 20.0F;
    camera.centreY = 20.0F;
    camera.pixelsPerTile = 40.0F;
    const kr::render::Viewport viewport{400, 400};
    const kr::render::TileRect view = kr::render::mapObjectClip(camera, viewport, 64, 64, 0);
    REQUIRE_FALSE(view.empty());
    const kr::render::TileRect clip = kr::game::unitClip(camera, viewport, 64, 64);
    CHECK(clip.x0 == std::max(view.x0 - 2, 0));
    CHECK(clip.y0 == std::max(view.y0 - 2, 0));
    CHECK(clip.x1 == std::min(view.x1 + 2, 64));
    CHECK(clip.y1 == std::min(view.y1 + 2, 64));
    CHECK(kr::game::unitClip(camera, {0, 0}, 64, 64).empty());
}

TEST_CASE("Units move alpha of the way from the previous to the current snapshot", "[game][unit_sprites]") {
    using kr::core::Fixed;
    const kr::sim::EntityId<kr::sim::Unit> id{0, 3};
    kr::sim::Unit unit;
    unit.tile = {9, 9};
    unit.direction = Direction::W;
    unit.animStep = 77;
    kr::sim::UnitSnapshot previous;
    kr::sim::UnitSnapshot current;
    previous.resize(1);
    current.resize(1);
    previous.generation[0] = 3;
    previous.posX[0] = Fixed::fromInt(2).raw();
    previous.posY[0] = Fixed::fromInt(5).raw();
    current.generation[0] = 3;
    current.posX[0] = Fixed::fromInt(3).raw();
    current.posY[0] = Fixed::fromInt(4).raw();
    current.direction[0] = Direction::NE;
    current.animId[0] = UnitAction::Work;
    current.animStep[0] = 5;
    current.flags[0] = 0;
    const kr::sim::UnitSnapshotView snapshot{previous, current};

    // Feet at x + 0.5, y + 0.6 tiles, in 1/5 px (200 per tile); direction, action and step from current.
    const kr::game::UnitPose quarter = kr::game::unitPose(snapshot, id, unit, Fixed::fromRatio(1, 4));
    CHECK(quarter.footX5 == 450 + 100);
    CHECK(quarter.footY5 == 950 + 120);
    CHECK(quarter.direction == UnitDirection::NE);
    CHECK(quarter.action == UnitAction::Work);
    CHECK(quarter.animStep == 5);
    CHECK(kr::game::unitPose(snapshot, id, unit, Fixed{}).footX5 == 400 + 100);
    CHECK(kr::game::unitPose(snapshot, id, unit, Fixed::fromInt(1)).footY5 == 800 + 120);
    // A third of a tile floors to whole fifths of a pixel: 200 / 3 = 66.67.
    CHECK(kr::game::unitPose(snapshot, id, unit, Fixed::fromRatio(1, 3)).footX5 == 400 + 66 + 100);

    // Without --smooth-units every frame draws current, whatever the frame's alpha; with it, alpha applies.
    for (const Fixed alpha : {Fixed{}, Fixed::fromRatio(1, 4), Fixed::fromRatio(1, 3), Fixed::fromInt(1)}) {
        const kr::game::UnitPose still =
            kr::game::unitPose(snapshot, id, unit, kr::game::unitAlpha(alpha, false));
        CHECK(still.footX5 == 600 + 100);
        CHECK(still.footY5 == 800 + 120);
        CHECK(kr::game::unitPose(snapshot, id, unit, kr::game::unitAlpha(alpha, true)) ==
              kr::game::unitPose(snapshot, id, unit, alpha));
    }
    CHECK(kr::game::unitPose(snapshot, id, unit, kr::game::unitAlpha(Fixed::fromRatio(1, 4), true)) ==
          quarter);

    // kNoInterpolate (spawn, teleport) and a reused slot draw current as it is.
    current.flags[0] = kr::sim::kNoInterpolate;
    CHECK(kr::game::unitPose(snapshot, id, unit, Fixed::fromRatio(1, 4)).footX5 == 600 + 100);
    current.flags[0] = 0;
    previous.generation[0] = 2;
    CHECK(kr::game::unitPose(snapshot, id, unit, Fixed::fromRatio(1, 4)).footX5 == 600 + 100);

    // Not in current yet: the unit's own tile, direction and step.
    current.generation[0] = 1;
    const kr::game::UnitPose own = kr::game::unitPose(snapshot, id, unit, Fixed::fromRatio(1, 4));
    CHECK(own == kr::game::UnitPose{9 * 200 + 100, 9 * 200 + 120, UnitDirection::W, UnitAction::Walk, 77});
    CHECK(kr::game::unitPose(snapshot, {5, 3}, unit, Fixed{}).footX5 == 9 * 200 + 100);
}

TEST_CASE("The pose carries the snapshot's exchanging flag", "[game][unit_sprites]") {
    const kr::sim::EntityId<kr::sim::Unit> id{0, 3};
    kr::sim::Unit unit;
    kr::sim::UnitSnapshot previous;
    kr::sim::UnitSnapshot current;
    previous.resize(1);
    current.resize(1);
    current.generation[0] = 3;
    current.flags[0] = 0;
    const kr::sim::UnitSnapshotView snapshot{previous, current};
    CHECK_FALSE(kr::game::unitPose(snapshot, id, unit, kr::core::Fixed{}).exchanging);
    current.flags[0] = kr::sim::kExchanging;
    CHECK(kr::game::unitPose(snapshot, id, unit, kr::core::Fixed{}).exchanging);
}

TEST_CASE("The slide follows the drawn pose along the step's axis", "[game][unit_sprites]") {
    using kr::core::Fixed;
    const kr::data::SlideTable table = unitTypes().render.slide;
    const kr::sim::EntityId<kr::sim::Unit> id{0, 3};
    const kr::sim::Unit unit;
    kr::sim::UnitSnapshot previous;
    kr::sim::UnitSnapshot current;
    previous.resize(1);
    current.resize(1);
    previous.generation[0] = 3;
    current.generation[0] = 3;
    current.flags[0] = kr::sim::kExchanging;
    const kr::sim::UnitSnapshotView snapshot{previous, current};
    const auto setPosition = [](kr::sim::UnitSnapshot& snap, Fixed x, Fixed y) {
        snap.posX[0] = x.raw();
        snap.posY[0] = y.raw();
    };
    const auto slideAt = [&](TilePos from, TilePos to, Fixed alpha) {
        return kr::game::poseSlide(table, from, to, kr::game::unitPose(snapshot, id, unit, alpha));
    };
    const auto half = [](std::int32_t tile) { return Fixed::fromRatio(2 * tile + 1, 2); };
    const auto quarters = [](std::int32_t whole, std::int32_t quarter) {
        return Fixed::fromRatio(4 * whole + quarter, 4);
    };

    // South along y: from 0.5 of the step (9 px) at alpha 0 to 0.75 (index 30, 3 px) at alpha 1; x gets +px.
    setPosition(previous, Fixed::fromInt(5), half(5));
    setPosition(current, Fixed::fromInt(5), quarters(5, 3));
    CHECK(slideAt({5, 5}, {5, 6}, Fixed{}).x5 == 45);
    CHECK(slideAt({5, 5}, {5, 6}, Fixed{}).y5 == 0);
    CHECK(slideAt({5, 5}, {5, 6}, Fixed::fromRatio(1, 2)).x5 == 35); // 0.625: index 25, 7 px
    CHECK(slideAt({5, 5}, {5, 6}, Fixed::fromInt(1)).x5 == 15);

    // kNoInterpolate draws current whatever alpha is.
    current.flags[0] = kr::sim::kExchanging | kr::sim::kNoInterpolate;
    CHECK(slideAt({5, 5}, {5, 6}, Fixed{}).x5 == 15);
    current.flags[0] = kr::sim::kExchanging;

    // Diagonal: both axes advance, the progress is taken on x (0.5: index 28, 7 px; 0.75: index 42, 2 px).
    setPosition(previous, half(5), half(5));
    setPosition(current, quarters(5, 3), quarters(5, 3));
    CHECK(slideAt({5, 5}, {6, 6}, Fixed{}).x5 == 35);
    CHECK(slideAt({5, 5}, {6, 6}, Fixed{}).y5 == -35);
    CHECK(slideAt({5, 5}, {6, 6}, Fixed::fromInt(1)).x5 == 10);
    CHECK(slideAt({5, 5}, {6, 6}, Fixed::fromInt(1)).y5 == -10);

    // West along x: the position runs below the start tile, the progress is its absolute value.
    setPosition(previous, half(4), Fixed::fromInt(5));
    setPosition(current, half(4), Fixed::fromInt(5));
    CHECK(slideAt({5, 5}, {4, 5}, Fixed{}).y5 == 45);
    CHECK(slideAt({5, 5}, {4, 5}, Fixed{}).x5 == 0);

    // Without the flag, or standing, there is no slide.
    current.flags[0] = 0;
    CHECK(slideAt({5, 5}, {4, 5}, Fixed{}).y5 == 0);
    current.flags[0] = kr::sim::kExchanging;
    CHECK(slideAt({5, 5}, {5, 5}, Fixed{}).y5 == 0);
}

TEST_CASE("Exchanging units slide sideways by KaM Remake's SLIDE_LOOKUP", "[game][unit_sprites]") {
    // unit-walk.md Q1: index Round(progress * 40 * sqrt(d)); X += dY * px, Y -= dX * px. Progress is in
    // 1/5 px (200 per tile), the offsets in 1/5 px too.
    const kr::data::SlideTable slide = unitTypes().render.slide;
    const auto offset = [&](TilePos from, TilePos to, std::int32_t progress5) {
        return kr::game::exchangeSlide(slide, from, to, progress5);
    };

    // Straight east: half a tile is index 20, the 9 px peak, along -y (Y -= dX * px).
    CHECK(offset({5, 5}, {6, 5}, 100).x5 == 0);
    CHECK(offset({5, 5}, {6, 5}, 100).y5 == -45);
    // The same step walked south slides along +x; west along +y; north along -x.
    CHECK(offset({5, 5}, {5, 6}, 100).x5 == 45);
    CHECK(offset({5, 5}, {5, 6}, 100).y5 == 0);
    CHECK(offset({5, 5}, {4, 5}, 100).y5 == 45);
    CHECK(offset({5, 5}, {5, 4}, 100).x5 == -45);
    // Other points of the straight row: 6 px is 1 px, the ends and a tile are 0.
    CHECK(offset({5, 5}, {6, 5}, 30).y5 == -5);
    CHECK(offset({5, 5}, {6, 5}, 0).y5 == 0);
    CHECK(offset({5, 5}, {6, 5}, 200).y5 == 0);
    CHECK(offset({5, 5}, {6, 5}, 500).y5 == 0); // clamped to a tile

    // Diagonal: half a tile on an axis is index Round(20 * sqrt(2)) = 28, the 7 px peak, on both axes.
    const kr::game::SlideOffset diagonal = offset({5, 5}, {6, 6}, 100);
    CHECK(diagonal.x5 == 35);
    CHECK(diagonal.y5 == -35);
    CHECK(offset({5, 5}, {4, 4}, 100).x5 == -35);
    CHECK(offset({5, 5}, {4, 6}, 100).x5 == 35); // dX = -1, dY = 1
    CHECK(offset({5, 5}, {4, 6}, 100).y5 == 35);
    // Three quarters of the way: index Round(30 * sqrt(2)) = 42, 2 px.
    CHECK(offset({5, 5}, {6, 6}, 150).x5 == 10);
    CHECK(offset({5, 5}, {6, 6}, 200).x5 == 0); // index 57, past the row

    // No step, no slide.
    CHECK(offset({5, 5}, {5, 5}, 100).x5 == 0);
    CHECK(offset({5, 5}, {5, 5}, 100).y5 == 0);
}

TEST_CASE("Fish draw the action of their fish count stage", "[game][unit_sprites]") {
    const kr::data::UnitTypeTable types = unitTypes();
    CHECK(kr::game::drawnAction(types, kFish, UnitAction::Walk, 10) == UnitAction::Work1);
    CHECK(kr::game::drawnAction(types, kFish, UnitAction::Walk, 8) == UnitAction::Die);
    CHECK(kr::game::drawnAction(types, kFish, UnitAction::Walk, 5) == UnitAction::Special);
    CHECK(kr::game::drawnAction(types, kFish, UnitAction::Walk, 3) == UnitAction::Work);
    CHECK(kr::game::drawnAction(types, kFish, UnitAction::Walk, 1) == UnitAction::Walk);
    CHECK(kr::game::drawnAction(types, kSerf, UnitAction::Work, 10) == UnitAction::Work);
    // Without a fish type in the rules nothing draws by stage.
    kr::data::UnitTypeTable noFish = types;
    noFish.rules.fishType.reset();
    CHECK(kr::game::drawnAction(noFish, kFish, UnitAction::Walk, 10) == UnitAction::Walk);
}

// ADR-0011 pkt 15: the corpse plays Die one step per tick, steps 0..Count-1, and the renderer reads the
// frame straight from the loop (no clamp, no held last frame).
TEST_CASE("A dying unit draws the Die frame of its animation step", "[game][unit_sprites]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    const kr::data::UnitTypeTable types = unitTypes();
    World world = makeWorld(dat);
    const auto serf = world.insertUnit(kSerf, 0, {4, 4}, Direction::S, 0);
    REQUIRE_FALSE(serf.empty());
    world.kill(serf, 1);
    world.tick();
    world.tick();

    const kr::sim::Unit* unit = world.units().get(serf);
    REQUIRE(unit != nullptr);
    REQUIRE(kr::sim::animationOf(unit->action) == UnitAction::Die);
    REQUIRE(unit->animStep == 2);
    const kr::data::AnimLoop& loop = dat.records[types.types[static_cast<std::size_t>(kSerf)].datRecord].anim(
        UnitAction::Die, UnitDirection::S);
    REQUIRE(loop.count > unit->animStep);

    const WorldDrawList list = build(world, dat, sprites);
    REQUIRE(list.sprites.size() == 1);
    CHECK(slotOf(list.sprites[0]) == static_cast<std::uint32_t>(loop.steps[unit->animStep]));
}

TEST_CASE("T13: units stand at the bilinear terrain height of their feet", "[game][unit_sprites]") {
    // KaM Remake heights 10, 30 / 20, 30 around tile (3, 4): gentle enough to walk.
    constexpr std::array<std::int32_t, 4> kRemake{10, 30, 20, 30}; // (3,4) (4,4) (3,5) (4,5)
    kr::sim::Terrain terrain(12, 12);
    terrain.setVertexHeight(3, 4, kr::content::scaleMapHeight(10));
    terrain.setVertexHeight(4, 4, kr::content::scaleMapHeight(30));
    terrain.setVertexHeight(3, 5, kr::content::scaleMapHeight(20));
    terrain.setVertexHeight(4, 5, kr::content::scaleMapHeight(30));
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat, std::move(terrain));
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {3, 4}, Direction::S, 0).empty());

    const WorldDrawList list = build(world, dat, sprites);
    REQUIRE(list.sprites.size() == 1);
    // RenderFlatToHeight at (x + 0.5, y + 0.6), CELL_HEIGHT_DIV 33.333, then RoundToTilePixel.
    const double h =
        kRemake[0] * 0.5 * 0.4 + kRemake[1] * 0.5 * 0.4 + kRemake[2] * 0.5 * 0.6 + kRemake[3] * 0.5 * 0.6;
    const auto expectedTop = static_cast<std::int32_t>(std::floor(40.0 * (4.6 - h / 33.333) + 0.5));
    const SpriteGeometry& frame = sprites[slotOf(list.sprites[0])];
    CHECK(list.sprites[0].y == expectedTop + frame.pivotY);
    CHECK(list.sprites[0].sortKey == 5 * (4 * 40 + 24 + frame.pivotY + frame.height));

    // Over a whole sloped map: the same rounding as KaM Remake away from exact .5 ties.
    kr::sim::Terrain slope(6, 6);
    std::vector<std::int32_t> remake(slope.view().heights.size());
    for (std::int32_t y = 0; y <= 6; ++y) {
        for (std::int32_t x = 0; x <= 6; ++x) {
            // Multiples of 10 scale to our heights exactly (x 1.7).
            const std::int32_t value = (x * 37 + y * 53) % 11 * 10;
            remake[slope.vertexIndex(x, y)] = value;
            slope.setVertexHeight(x, y, kr::content::scaleMapHeight(static_cast<std::uint8_t>(value)));
        }
    }
    const kr::sim::TerrainView view = slope.view();
    std::int32_t compared = 0;
    for (std::int32_t y5 = 0; y5 < 6 * 200; y5 += 7) {
        for (std::int32_t x5 = 0; x5 < 6 * 200; x5 += 11) {
            const std::int32_t tx = x5 / 200;
            const std::int32_t ty = y5 / 200;
            const double fx = (x5 % 200) / 200.0;
            const double fy = (y5 % 200) / 200.0;
            const auto at = [&](std::int32_t x, std::int32_t y) {
                return static_cast<double>(remake[slope.vertexIndex(x, y)]);
            };
            const double height = at(tx, ty) * (1 - fx) * (1 - fy) + at(tx + 1, ty) * fx * (1 - fy) +
                                  at(tx, ty + 1) * (1 - fx) * fy + at(tx + 1, ty + 1) * fx * fy;
            const double value = y5 / 5.0 - 40.0 * height / 33.333;
            if (std::abs(value - std::floor(value) - 0.5) < 0.01) {
                continue; // a .5 tie: KaM Remake's 33.333 and our exact 100/3 may round apart
            }
            ++compared;
            CHECK(kr::game::liftedPixelY(view, x5, y5) == static_cast<std::int32_t>(std::floor(value + 0.5)));
        }
    }
    CHECK(compared > 5000);
}

TEST_CASE("T11, T12: real sprites give KaM Remake's unit keys, flag keys, positions and phases",
          "[game][unit_sprites][realdata]") {
    const std::optional<RealData>& real = realData();
    if (!real) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const kr::data::UnitTypeTable types = unitTypes();
    const auto loopOf = [&](UnitType type, UnitAction action,
                            std::size_t direction) -> const kr::data::AnimLoop& {
        return real->dat.records[types.types[static_cast<std::size_t>(type)].datRecord]
            .anims[static_cast<std::size_t>(action)][direction];
    };
    constexpr TilePos kTile{5, 6};
    const std::array<UnitType, 5> unitTypesToCheck{kSerf, kMilitia, kBowman, kPikeman, kScout};
    for (const UnitType type : unitTypesToCheck) {
        for (std::size_t d = 0; d < kDirections.size(); ++d) {
            CAPTURE(static_cast<int>(type), d);
            World world = makeWorld(real->dat);
            place(world, type, kDirections[d], kTile);
            const WorldDrawList list = build(world, real->dat, real->sprites);
            REQUIRE(!list.sprites.empty());

            // T11: the still frame of walk, key 5 (40 y + 24 + pivotY + sizeY); a placed unit shows it.
            const std::int16_t still =
                kr::data::stillStep(loopOf(type, UnitAction::Walk, d), types.render.stillFrames[d]);
            REQUIRE(still >= 0);
            const SpriteGeometry& body = real->sprites[static_cast<std::size_t>(still)];
            const SpriteInstance& unit = list.sprites[0];
            CHECK(slotOf(unit) == static_cast<std::uint32_t>(still));
            CHECK(unit.sortKey == 5 * (40 * kTile.y + 24 + body.pivotY + body.height));
            CHECK(unit.x == 40 * kTile.x + 20 + body.pivotX);
            CHECK(unit.y == 40 * kTile.y + 24 + body.pivotY);
            if (type == kSerf) {
                // A citizen standing in the Walk pose holds its empty hand: WalkArm at the body's step, drawn
                // just over the body (economy-woodcutter-render.md Q3).
                REQUIRE(list.sprites.size() == 2);
                const std::int16_t hand =
                    kr::data::stillStep(loopOf(type, UnitAction::WalkArm, d), types.render.stillFrames[d]);
                REQUIRE(hand >= 0);
                const SpriteGeometry& handSprite = real->sprites[static_cast<std::size_t>(hand)];
                CHECK(slotOf(list.sprites[1]) == static_cast<std::uint32_t>(hand));
                CHECK(list.sprites[1].sortKey == unit.sortKey + 1);
                CHECK(list.sprites[1].x == 40 * kTile.x + 20 + handSprite.pivotX);
                CHECK(list.sprites[1].y == 40 * kTile.y + 24 + handSprite.pivotY);
                continue;
            }

            // T12: flag at pX + (Pivot + FlagXOffset) / 40 - 0.5, FlatToHeight + (Pivot + FlagYOffset + Size)
            // / 40 - 2.25 (its top edge: minus Size), frame WalkArm Step[flagFrame mod Count].
            REQUIRE(list.sprites.size() == 2);
            const FlagOffsets* offsets = nullptr;
            for (const FlagOffsets& candidate : kFlagOffsets) {
                offsets = candidate.bearer == type ? &candidate : offsets;
            }
            REQUIRE(offsets != nullptr);
            const kr::data::AnimLoop& arm = loopOf(type, UnitAction::WalkArm, d);
            const auto checkFlag = [&](const SpriteInstance& flag, std::uint32_t frame) {
                const std::int16_t step = arm.steps[frame % arm.count];
                const SpriteGeometry& sprite = real->sprites[static_cast<std::size_t>(step)];
                CHECK(slotOf(flag) == static_cast<std::uint32_t>(step));
                CHECK(teamOf(flag) == 1);
                CHECK(flag.sortKey == unit.sortKey + (flagBehind(kDirections[d]) ? -2 : 2));
                CHECK(flag.x == 40 * kTile.x + sprite.pivotX + offsets->x[d]);
                CHECK(flag.y == 40 * kTile.y + 24 + sprite.pivotY + offsets->y[d] - 90);
            };
            checkFlag(list.sprites[1], 0);
            for (std::uint32_t tick = 1; tick <= 3; ++tick) {
                world.tick();
            }
            checkFlag(build(world, real->dat, real->sprites).sprites[1], 3);
        }
    }
}

TEST_CASE("A click selects the group of a living warrior of the local hand and nothing else",
          "[game][selection]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    World world = makeWorld(dat);
    const auto own =
        world.insertGroup(0, Direction::S, 2, Members{{kBowman, {2, 2}, 0}, {kBowman, {3, 2}, 0}});
    const auto enemy = world.insertGroup(1, Direction::S, 1, Members{{kBowman, {5, 2}, 0}});
    const auto serf = world.insertUnit(kSerf, 0, {7, 2}, Direction::S, 0);
    const auto animal = world.insertUnit(kSerf, kr::sim::kNatureOwner, {9, 2}, Direction::S, 0);
    REQUIRE_FALSE((own.empty() || enemy.empty() || serf.empty() || animal.empty()));
    const auto second = world.groups().get(own)->members[1];

    using kr::game::GroupSelection;
    CHECK(kr::game::selectionFor(world, 0, second) == GroupSelection{own, second});
    CHECK_FALSE(kr::game::selectionFor(world, 0, world.groups().get(enemy)->members[0]).has_value());
    CHECK_FALSE(kr::game::selectionFor(world, 0, serf).has_value());
    CHECK_FALSE(kr::game::selectionFor(world, 0, animal).has_value());
    CHECK_FALSE(kr::game::selectionFor(world, 0, {}).has_value());

    // A click on an own citizen selects him alone: not a warrior, an enemy citizen or an animal.
    const auto enemySerf = world.insertUnit(kSerf, 1, {11, 2}, Direction::S, 0);
    REQUIRE_FALSE(enemySerf.empty());
    CHECK(kr::game::isSelectableCitizen(world, 0, serf));
    CHECK_FALSE(kr::game::isSelectableCitizen(world, 0, enemySerf));
    CHECK_FALSE(kr::game::isSelectableCitizen(world, 0, animal));
    CHECK_FALSE(kr::game::isSelectableCitizen(world, 0, second));
    CHECK_FALSE(kr::game::isSelectableCitizen(world, 0, {}));

    // The Info cursor shows over any unit of the hand, a civilian included, not over an enemy or an animal.
    CHECK(kr::game::isOwnUnit(world, 0, serf));
    CHECK(kr::game::isOwnUnit(world, 0, second));
    CHECK_FALSE(kr::game::isOwnUnit(world, 0, world.groups().get(enemy)->members[0]));
    CHECK_FALSE(kr::game::isOwnUnit(world, 0, animal));
    CHECK_FALSE(kr::game::isPickableUnit(world, animal));

    CHECK(kr::game::selectionHolds(world, {own, second}));
    CHECK_FALSE(kr::game::selectionHolds(world, {}));
}

// unit-render.md:27: the original skips units in the Die action when it picks, so a corpse is no target.
TEST_CASE("A unit in its death task can no longer be picked", "[game][selection]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    World world = makeWorld(dat);
    const auto serf = world.insertUnit(kSerf, 0, {4, 4}, Direction::S, 0);
    REQUIRE_FALSE(serf.empty());
    REQUIRE(kr::game::isPickableUnit(world, serf));
    REQUIRE(kr::game::isOwnUnit(world, 0, serf));

    world.kill(serf, 1);
    world.tick();
    REQUIRE(world.units().isAlive(serf)); // the corpse is still in the pool, on its tile
    CHECK_FALSE(kr::game::isPickableUnit(world, serf));
    CHECK_FALSE(kr::game::isOwnUnit(world, 0, serf));
    CHECK_FALSE(kr::game::selectionFor(world, 0, serf).has_value());
}

TEST_CASE("The selected group's flag takes the selection colour, every unit maps back to its sprite",
          "[game][selection]") {
    const kr::data::UnitDatFile dat = syntheticDat();
    const std::vector<SpriteGeometry> sprites = syntheticSprites();
    World world = makeWorld(dat);
    const auto first = world.insertGroup(0, Direction::S, 1, Members{{kBowman, {2, 2}, 0}});
    const auto second = world.insertGroup(1, Direction::S, 1, Members{{kBowman, {6, 2}, 0}});
    REQUIRE_FALSE((first.empty() || second.empty()));

    WorldDrawList list;
    kr::game::buildWorldDrawList(world, dat, {sprites, kArchiveBase}, kr::core::Fixed::fromInt(1), 0, {},
                                 list, {second, 11});
    // Player 0: bowman, flag; player 1: bowman, flag.
    REQUIRE(list.sprites.size() == 4);
    REQUIRE(list.spriteUnits.size() == 4);
    CHECK(teamOf(list.sprites[1]) == 1);
    CHECK(teamOf(list.sprites[3]) == 11);
    CHECK(teamOf(list.sprites[0]) == 1);
    CHECK(teamOf(list.sprites[2]) == 2);
    CHECK(list.spriteUnits[0] == world.groups().get(first)->members[0]);
    CHECK(list.spriteUnits[1].empty());
    CHECK(list.spriteUnits[2] == world.groups().get(second)->members[0]);
    CHECK(list.spriteUnits[3].empty());

    // The frame map: the layer put two house sprites before the first batch of units.
    struct OffsetLayer : FakeLayer {
        std::uint32_t addSprites(std::span<const SpriteInstance> added) {
            return FakeLayer::addSprites(added) + 2;
        }
    } layer;
    std::vector<std::int32_t> frameSprites;
    kr::game::addWorldDrawList(list, layer, &frameSprites);
    CHECK(frameSprites == std::vector<std::int32_t>{-1, -1, 0, 1, 2, 3});
}
