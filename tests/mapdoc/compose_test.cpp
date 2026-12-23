#include "mapdoc_support.hpp"

#include <kr/content/mine_sites.hpp>
#include <kr/content/original_map.hpp>
#include <kr/mapdoc/compose.hpp>

#include <array>
#include <chrono>
#include <iostream>

using namespace kr;
using namespace kr::mapdoc;
using sim::TerrainKind;

namespace {

    constexpr auto kGrass = TerrainKind::Grass;
    constexpr std::uint8_t kBase = sim::kTileBaseSet | 7;

    // A flat grass map with one mountain of each sort, ore and coal, trees, chosen turns and saved pictures,
    // and what only an imported map holds: rock as the ground under rock, a target off the height on plain
    // ground, and base overrides and mine sites of its own.
    content::MapDocument landscape() {
        content::MapDocument document = testing::furnishedMap();
        sim::Terrain& terrain = document.map.terrain;
        for (std::int32_t y = 0; y <= testing::kEdge; ++y) {
            for (std::int32_t x = 0; x <= testing::kEdge; ++x) {
                TerrainKind kind = kGrass;
                TerrainKind ground = kGrass;
                auto height = static_cast<std::uint8_t>((x * 3 + y * 5) % 90);
                std::uint8_t target = height;
                if (y >= 24 && x < 8) {
                    kind = TerrainKind::Stone;
                    ground = x < 4 ? TerrainKind::Stone : TerrainKind::Dirt;
                    target = static_cast<std::uint8_t>(height / 2);
                } else if (y >= 24 && x < 16) {
                    kind = TerrainKind::IronMount;
                    target = static_cast<std::uint8_t>(height + 40); // a surface below the ground
                } else if (y >= 24 && x < 24) {
                    kind = TerrainKind::Coal;
                } else if (y < 3 && x > 24) {
                    kind = ground = TerrainKind::Water;
                    target = static_cast<std::uint8_t>(255 - height);
                }
                terrain.setVertexHeight(x, y, height);
                terrain.setVertexKind(x, y, kind);
                terrain.setVertexGround(x, y, ground);
                terrain.setVertexTarget(x, y, target);
            }
        }
        const auto tiles = static_cast<std::size_t>(testing::kEdge) * testing::kEdge;
        document.map.look.looks.assign(tiles, data::TileLook{.baseTile = data::kNoSavedLook});
        document.map.look.styles.assign(tiles, 0);
        for (std::int32_t i = 0; i < 8; ++i) {
            terrain.setTileObject(i, 1, static_cast<std::uint8_t>(90 + i));
            terrain.setDeposit(i + 8, 26, sim::encodeDeposit({data::DepositResource::Iron, 3, false}));
            terrain.setDeposit(i, 0, sim::encodeDeposit({data::DepositResource::Stone, 2, false}));
            document.map.look.styles[terrain.tileIndex(i, 2)] = data::makeTileStyle(1, false);
            document.map.look.looks[terrain.tileIndex(i, 3)] = {.baseTile = 5, .rotation = 2};
        }
        // A field draws its crop with a base override, and digging beside stone and coal uncovers a ground
        // that may differ from the plain kind on top.
        terrain.setTileBase(20, 20, kBase);
        terrain.setVertexGround(24, 24, TerrainKind::Dirt);
        terrain.setTileBase(3, 6, kBase);
        terrain.setMineSite(4, 6, sim::kMineSiteGold);
        for (std::int32_t y = 0; y < testing::kEdge; ++y) {
            for (std::int32_t x = 0; x < testing::kEdge; ++x) {
                if (x != 4 || y != 6) {
                    terrain.setMineSite(x, y,
                                        content::mineSiteOfTile(terrain, x, y,
                                                                testing::gameData().sim.terrainKinds,
                                                                testing::gameData().import.tileDefinitions));
                }
            }
        }
        terrain.clearTileWrites();
        terrain.clearVertexWrites();
        return document;
    }

    // `document` with every byte the composer writes wiped; what belongs to fields stays.
    content::MapDocument wiped(const content::MapDocument& document) {
        const sim::Terrain& source = document.map.terrain;
        content::MapDocument blank = document;
        sim::Terrain terrain(source.width(), source.height());
        for (std::int32_t y = 0; y < source.height(); ++y) {
            for (std::int32_t x = 0; x < source.width(); ++x) {
                terrain.setTileOverlay(x, y, source.overlayAt(x, y));
                terrain.setRoadOwner(x, y, source.roadOwnerAt(x, y));
            }
        }
        for (const content::MissionField& field : document.map.fields) {
            const auto [x, y] = field.tile;
            terrain.setTileObject(x, y, source.objectAt(x, y));
            terrain.setTileBase(x, y, source.tileBaseAt(x, y));
        }
        blank.map.terrain = std::move(terrain);
        std::ranges::fill(blank.map.look.styles, std::uint8_t{0});
        std::ranges::fill(blank.map.look.looks, data::TileLook{});
        for (const content::MissionField& field : document.map.fields) {
            if (!blank.map.look.looks.empty()) {
                const std::size_t i = source.tileIndex(field.tile.x, field.tile.y);
                blank.map.look.looks[i] = document.map.look.looks[i];
            }
        }
        return blank;
    }

    void checkSameLandscape(const content::MapDocument& a, const content::MapDocument& b) {
        const sim::Terrain& left = a.map.terrain;
        const sim::Terrain& right = b.map.terrain;
        CHECK(std::ranges::equal(left.heights(), right.heights()));
        CHECK(std::ranges::equal(left.kinds(), right.kinds()));
        CHECK(std::ranges::equal(left.ground(), right.ground()));
        CHECK(std::ranges::equal(left.target(), right.target()));
        CHECK(std::ranges::equal(left.objects(), right.objects()));
        CHECK(std::ranges::equal(left.overlays(), right.overlays()));
        CHECK(std::ranges::equal(left.tileBases(), right.tileBases()));
        CHECK(std::ranges::equal(left.mineSites(), right.mineSites()));
        CHECK(std::ranges::equal(left.deposits(), right.deposits()));
        CHECK(a.map.look.looks == b.map.look.looks);
        // No style at all and a grid of zeros say the same.
        const auto styled = [](const content::MapDocument& document) {
            std::vector<std::uint8_t> styles = document.map.look.styles;
            styles.resize(document.map.terrain.objects().size());
            return styles;
        };
        CHECK(styled(a) == styled(b));
    }

    Layer emptyLayer(std::int32_t edge) {
        return {.name = {}, .content = LayerContent(edge, edge)};
    }

    // A grass base of height 10 under `count` empty layers.
    LayerStack stackOf(std::int32_t edge, std::size_t count) {
        const auto vertices = static_cast<std::size_t>(edge + 1) * static_cast<std::size_t>(edge + 1);
        LayerStack stack{.width = edge,
                         .height = edge,
                         .base = std::make_shared<const LayerBase>(LayerBase{
                             .kinds = std::vector<std::uint8_t>(vertices, static_cast<std::uint8_t>(kGrass)),
                             .heights = std::vector<std::uint8_t>(vertices, 10)}),
                         .layers = {}};
        for (std::size_t i = 0; i < count; ++i) {
            stack.layers.push_back(std::make_shared<Layer>(emptyLayer(edge)));
        }
        return stack;
    }

    content::MapDocument emptyDocument(std::int32_t edge) {
        return {.map = {.terrain = sim::Terrain(edge, edge),
                        .look = {},
                        .houses = {},
                        .playerColors = {},
                        .units = {},
                        .groups = {},
                        .groupOrders = {},
                        .alliances = {},
                        .houseLocks = {},
                        .fields = {}}};
    }

    LayerHeight difference(int value) {
        return {.value = static_cast<std::int16_t>(value)};
    }

    void checkSplit(const content::MapDocument& original) {
        const LayerStack stack = splitFlatMap(original, testing::rules());
        content::MapDocument same = original;
        CHECK(composeMap(stack, same, testing::rules()).terrain.empty());
        content::MapDocument rebuilt = wiped(original);
        (void)composeMap(stack, rebuilt, testing::rules());
        checkSameLandscape(rebuilt, original);
    }

    void checkInstalledSplits(const std::vector<std::filesystem::path>& maps) {
        const testing::GameData& data = testing::gameData();
        const content::MissionTerrainRules rules = content::makeMissionRules(data.sim, data.import);
        for (const std::filesystem::path& path : maps) {
            INFO(path.string());
            std::string note;
            auto loaded = content::loadMapFile(path, data.import.transitions, &rules, note);
            INFO(loaded.error);
            REQUIRE(loaded.ok());
            checkSplit(content::MapDocument{.map = std::move(*loaded.map)});
        }
    }

}

TEST_CASE("A split map composes back to the flat map", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    checkSplit(landscape());
}

TEST_CASE("Varied installed Remake maps split and compose back", "[mapdoc][kam][slow]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("needs the game data packs and KR_KAM_REMAKE_DIR");
    }
    checkInstalledSplits(testing::variedRemakeMaps(dir));
}

TEST_CASE("Installed Remake maps split and compose back", "[.all-maps][mapdoc][kam][slow]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("needs the game data packs and KR_KAM_REMAKE_DIR");
    }
    checkInstalledSplits(testing::allRemakeMaps(dir));
}

TEST_CASE("Composing the changed rectangle equals composing the whole map", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const content::MapDocument original = landscape();
    LayerStack stack = splitFlatMap(original, testing::rules());
    stack.layers.push_back(std::make_shared<Layer>(emptyLayer(testing::kEdge)));
    content::MapDocument patched = original;
    (void)composeMap(stack, patched, testing::rules());

    // Over the trees, the pictures, the house and across a block edge of the layer's storage.
    const sim::VertexRect rect{2, 2, testing::kEdge + 1, 15};
    LayerContent& top = stack.editLayer(1).content;
    for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
        for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
            top.setGround(x, y, TerrainKind::Dirt);
            top.setCover(x, y, x % 7 == 0 ? TerrainKind::GoldMount : kNoCover);
            top.setGroundHeight(x, y, difference(5));
            if (x < testing::kEdge && y < testing::kEdge) {
                top.setObject(x, y, std::uint8_t{90});
                top.setStyle(x, y, data::makeTileStyle(2, true));
            }
        }
    }
    const Change change = composeRect(stack, patched, testing::rules(), rect);
    content::MapDocument whole = wiped(original);
    (void)composeMap(stack, whole, testing::rules());
    checkSameLandscape(patched, whole);
    // One column more than the vertices: tile (1, 3) lies left of them and loses its saved picture.
    CHECK(change.terrain.rect == sim::VertexRect{rect.x0 - 1, rect.y0, rect.x1, rect.y1});
    CHECK(patched.map.terrain.tileWrites().empty());
}

TEST_CASE("Unset shows what lies below, empty hides it, a hidden layer is not played", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kEdge = 4;
    const std::uint8_t iron = sim::encodeDeposit({data::DepositResource::Iron, 3, false});
    LayerStack stack = stackOf(kEdge, 2);
    LayerContent& lower = stack.editLayer(0).content;
    lower.setObject(1, 1, std::uint8_t{90});
    lower.setDeposit(1, 1, iron);
    lower.setCover(1, 1, TerrainKind::Stone);
    content::MapDocument document = emptyDocument(kEdge);
    const auto compose = [&] { (void)composeMap(stack, document, testing::rules()); };
    const sim::Terrain& terrain = document.map.terrain;

    compose();
    CHECK(terrain.objectAt(1, 1) == 90);
    CHECK(terrain.depositAt(1, 1) == iron);
    CHECK(terrain.kindAt(1, 1) == TerrainKind::Stone);

    const LayerStack before = stack;
    LayerContent& upper = stack.editLayer(1).content;
    upper.setObject(1, 1, sim::Terrain::kNoObject);
    upper.setDeposit(1, 1, sim::kDepositNone);
    upper.setCover(1, 1, kNoCover);
    compose();
    CHECK(terrain.objectAt(1, 1) == sim::Terrain::kNoObject);
    CHECK(terrain.depositAt(1, 1) == sim::kDepositNone);
    CHECK(terrain.kindAt(1, 1) == kGrass);
    // A copy of the stack keeps its own layers.
    CHECK_FALSE(before.layers[1]->content.object(1, 1).has_value());

    stack.editLayer(1).hidden = true;
    compose();
    CHECK(terrain.objectAt(1, 1) == 90);

    stack = before;
    stack.editLayer(0).hidden = true;
    compose();
    CHECK(terrain.objectAt(1, 1) == sim::Terrain::kNoObject);
    CHECK(terrain.kindAt(1, 1) == kGrass);
}

TEST_CASE("Height differences and mountains follow the layers below", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kEdge = 4;
    LayerStack stack = stackOf(kEdge, 2);
    LayerContent& upper = stack.editLayer(1).content;
    upper.setCover(2, 2, TerrainKind::Stone);
    upper.setSurfaceHeight(2, 2, difference(30));
    upper.setGroundHeight(3, 3, difference(-4));
    content::MapDocument document = emptyDocument(kEdge);
    const auto compose = [&] { (void)composeMap(stack, document, testing::rules()); };
    const sim::Terrain& terrain = document.map.terrain;

    compose();
    CHECK(terrain.heightAt(2, 2) == 40);
    CHECK(terrain.targetAt(2, 2) == 10);
    CHECK(terrain.groundAt(2, 2) == kGrass);
    CHECK(terrain.heightAt(3, 3) == 6);
    CHECK(terrain.targetAt(3, 3) == 6);

    LayerContent& lower = stack.editLayer(0).content;
    for (const std::int32_t at : {2, 3}) {
        lower.setGround(at, at, TerrainKind::Dirt);
        lower.setGroundHeight(at, at, difference(100));
    }
    compose();
    CHECK(terrain.heightAt(2, 2) == 140);
    CHECK(terrain.targetAt(2, 2) == 110);
    CHECK(terrain.groundAt(2, 2) == TerrainKind::Dirt);
    CHECK(terrain.heightAt(3, 3) == 106);

    // Rock of a lower layer under a mountain painted above is not left to be uncovered.
    lower.setGround(2, 2, TerrainKind::Stone);
    // Clamped step by step: the surface adds to the ground as clamped.
    lower.setGroundHeight(2, 2, difference(255));
    stack.editLayer(1).content.setSurfaceHeight(2, 2, difference(-5));
    compose();
    CHECK(terrain.groundAt(2, 2) == kGrass);
    CHECK(terrain.targetAt(2, 2) == 255);
    CHECK(terrain.heightAt(2, 2) == 250);

    // A constant holds against the layers below.
    stack.editLayer(1).content.setGroundHeight(3, 3, LayerHeight{.value = 20, .constant = true});
    compose();
    CHECK(terrain.heightAt(3, 3) == 20);
}

TEST_CASE("A tile picture applies only to the corners it was made for", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kEdge = 4;
    LayerStack stack = stackOf(kEdge, 2);
    const auto grass = static_cast<std::uint8_t>(kGrass);
    stack.editLayer(0).content.setPicture(1, 1,
                                          TilePicture{.tileBase = kBase,
                                                      .mineSite = sim::kMineSiteGold,
                                                      .corners = {grass, grass, grass, grass},
                                                      .look = {.baseTile = 5}});
    content::MapDocument document = emptyDocument(kEdge);
    document.map.look.looks.resize(static_cast<std::size_t>(kEdge) * kEdge);
    const auto compose = [&] { (void)composeMap(stack, document, testing::rules()); };
    const sim::Terrain& terrain = document.map.terrain;
    const std::size_t tile = terrain.tileIndex(1, 1);

    compose();
    CHECK(terrain.tileBaseAt(1, 1) == kBase);
    CHECK(terrain.mineSiteAt(1, 1) == sim::kMineSiteGold);
    CHECK(document.map.look.looks[tile].baseTile == 5);

    stack.editLayer(1).content.setGround(2, 2, TerrainKind::Dirt);
    compose();
    CHECK(terrain.tileBaseAt(1, 1) == sim::kTileBaseNone);
    CHECK(terrain.mineSiteAt(1, 1) == 0);
    CHECK(document.map.look.looks[tile].baseTile == data::kNoSavedLook);
}

TEST_CASE("Composition time on the largest map", "[mapdoc][.measure]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    constexpr std::int32_t kEdge = 1024;
    // Eight layers that all say something everywhere, so no lookup ends early.
    LayerStack stack = stackOf(kEdge, 8);
    for (std::size_t i = 0; i < stack.layers.size(); ++i) {
        LayerContent& content = stack.editLayer(i).content;
        for (std::int32_t y = 0; y <= kEdge; ++y) {
            for (std::int32_t x = 0; x <= kEdge; ++x) {
                content.setGroundHeight(x, y, difference(1));
                if (x < kEdge && y < kEdge) {
                    content.setObject(x, y, static_cast<std::uint8_t>(90 + i));
                }
            }
        }
    }
    content::MapDocument document = emptyDocument(kEdge);
    for (std::int32_t i = 0; i < 200; ++i) {
        document.map.houses.push_back({.type = testing::furnishedMap().map.houses.front().type,
                                       .owner = 0,
                                       .x = 10 + i % 20 * 8,
                                       .y = 10 + i / 20 * 8});
    }
    const auto milliseconds = [](auto&& function) {
        const auto start = std::chrono::steady_clock::now();
        function();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    const auto compose = [&](sim::VertexRect rect) {
        return milliseconds([&] { (void)composeRect(stack, document, testing::rules(), rect); });
    };
    const double first = milliseconds([&] { (void)composeMap(stack, document, testing::rules()); });
    const double whole = milliseconds([&] { (void)composeMap(stack, document, testing::rules()); });
    const double brush = compose({500, 500, 533, 533});
    std::cout << "compose 1024, 8 layers: whole map writing " << first << " ms, unchanged " << whole
              << " ms, 33x33 " << brush << " ms" << std::endl;
    CHECK(document.map.terrain.heightAt(1, 1) == 18);
}
