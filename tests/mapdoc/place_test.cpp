#include "mapdoc_support.hpp"

#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/place.hpp>

#include <cstdlib>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    std::uint8_t houseType(std::string_view key) {
        const auto& types = testing::gameData().sim.houseTypes.types;
        const auto found = std::ranges::find(types, key, &data::HouseTypeDefinition::key);
        REQUIRE(found != types.end());
        return found->id;
    }

    // The first tile, row by row, for which `fits` holds.
    template <typename Fits> sim::TilePos findTile(const content::MapDocument& document, const Fits& fits) {
        for (std::int32_t y = 0; y < document.map.terrain.height(); ++y) {
            for (std::int32_t x = 0; x < document.map.terrain.width(); ++x) {
                if (fits(sim::TilePos{x, y})) {
                    return {x, y};
                }
            }
        }
        FAIL("no tile fits");
        return {};
    }

    // Runs `edit` as one stroke and shows it.
    template <typename Edit> void apply(EditorDocument& document, DisplayWorld& display, const Edit& edit) {
        Stroke& stroke = document.beginStroke();
        CHECK(edit(stroke));
        display.mirror(document.data(), stroke.takeChange());
        document.endStroke();
        display.settle();
    }

    void show(EditorDocument& document, DisplayWorld& display, const std::optional<Change>& change) {
        REQUIRE(change);
        display.mirror(document.data(), *change);
        display.settle();
    }

    void requireHashOfRebuild(const EditorDocument& document, const DisplayWorld& display) {
        const DisplayWorld rebuilt(document.data(), testing::gameData().sim, content::testing::testLogger());
        CHECK(testing::stateHash(display.world()) == testing::stateHash(rebuilt.world()));
    }

}

TEST_CASE("Placing and erasing on an imported map is undone and redone exactly", "[mapdoc][kam]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const auto missionRules = content::makeMissionRules(data.sim, data.import);
    std::optional<content::MapDocument> source;
    for (const std::filesystem::path& path : testing::variedRemakeMaps(kamDir)) {
        std::string note;
        auto loaded = content::loadMapFile(path, data.import.transitions, &missionRules, note);
        REQUIRE(loaded.ok());
        if (!loaded.map->fields.empty() && !loaded.map->look.looks.empty()) {
            source = content::MapDocument{.map = std::move(*loaded.map)};
            completeRemakeMap(*source, path, data.import);
            break;
        }
    }
    REQUIRE(source);

    EditorDocument document(std::move(*source), testing::rules());
    DisplayWorld display(document.data(), data.sim, content::testing::testLogger());
    const std::string start = testing::fileBytes(document);
    const content::MissionField imported = document.data().map.fields.front();
    const std::uint8_t store = houseType("store");

    const sim::TilePos entrance = findTile(document.data(), [&](sim::TilePos tile) {
        return canPlaceHouse(document.data(), display.world(), 0, store, tile);
    });
    apply(document, display,
          [&](Stroke& stroke) { return placeHouse(stroke, display.world(), 0, store, entrance); });
    requireHashOfRebuild(document, display);

    const auto sow = [&](sim::FieldKind kind, std::uint8_t stage) {
        const sim::TilePos tile = findTile(document.data(), [&](sim::TilePos candidate) {
            Stroke& probe = document.beginStroke();
            const bool fits =
                eraseTargetAt(probe.data(), display.world(), candidate).kind == EraseKind::Nothing &&
                placeField(probe, display.world(), 0, candidate, kind, stage);
            static_cast<void>(document.cancelStroke());
            return fits;
        });
        apply(document, display,
              [&](Stroke& stroke) { return placeField(stroke, display.world(), 0, tile, kind, stage); });
        return tile;
    };
    const sim::TilePos corn = sow(sim::FieldKind::Corn, 1);
    const sim::TilePos wine = sow(sim::FieldKind::Wine, 0);
    apply(document, display, [&](Stroke& stroke) {
        return placeField(stroke, display.world(), 0, corn, sim::FieldKind::Corn, 3);
    });
    apply(document, display, [&](Stroke& stroke) {
        return placeField(stroke, display.world(), 0, wine, sim::FieldKind::Wine, 2);
    });
    requireHashOfRebuild(document, display);

    // Over the vineyard, which the road replaces.
    apply(document, display, [&](Stroke& stroke) { return placeRoad(stroke, display.world(), 0, wine); });
    CHECK(eraseTargetAt(document.data(), display.world(), wine).kind == EraseKind::Road);
    requireHashOfRebuild(document, display);

    CHECK(eraseTargetAt(document.data(), display.world(), imported.tile).kind == EraseKind::Field);
    apply(document, display, [&](Stroke& stroke) { return eraseAt(stroke, display.world(), imported.tile); });
    CHECK(document.data()
              .map.look.looks[document.data().map.terrain.tileIndex(imported.tile.x, imported.tile.y)]
              .baseTile == data::kNoSavedLook);
    apply(document, display, [&](Stroke& stroke) { return eraseAt(stroke, display.world(), wine); });
    apply(document, display, [&](Stroke& stroke) { return eraseAt(stroke, display.world(), entrance); });

    const std::string end = testing::fileBytes(document);
    CHECK(end != start);
    while (document.canUndo()) {
        show(document, display, document.undo());
    }
    CHECK(testing::fileBytes(document) == start);
    while (document.canRedo()) {
        show(document, display, document.redo());
    }
    CHECK(testing::fileBytes(document) == end);
    CHECK(display.builds() == 1);
}

TEST_CASE("A refused placement writes nothing", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    content::MapDocument source = testing::furnishedMap();
    source.map.units = {{.type = {}, .owner = 0, .tile = {25, 25}}};
    EditorDocument document(std::move(source), testing::rules());
    const DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::uint8_t store = houseType("store");
    const std::uint64_t revision = document.revision();

    Stroke& stroke = document.beginStroke();
    CHECK_FALSE(placeHouse(stroke, display.world(), 0, store, {10, 12})); // on the other storehouse
    CHECK_FALSE(placeHouse(stroke, display.world(), 0, store, {20, 21})); // on the field
    CHECK_FALSE(placeHouse(stroke, display.world(), 0, store, {25, 25})); // on the unit
    CHECK_FALSE(placeHouse(stroke, display.world(), 1, store, {16, 24})); // no such player
    CHECK_FALSE(placeRoad(stroke, display.world(), 0, {5, 4}));           // on a road
    CHECK_FALSE(placeRoad(stroke, display.world(), 0, {25, 25}));
    CHECK_FALSE(placeField(stroke, display.world(), 0, {5, 4}, sim::FieldKind::Corn, 0));
    CHECK_FALSE(placeField(stroke, display.world(), 0, {20, 20}, sim::FieldKind::Wine, 0));
    CHECK_FALSE(placeField(stroke, display.world(), 0, {16, 24}, sim::FieldKind::Wine, 200));
    CHECK_FALSE(eraseAt(stroke, display.world(), {16, 24}));
    const Change change = stroke.takeChange();
    CHECK(change.terrain.empty());
    CHECK(change.added.empty());
    CHECK(change.removed.empty());
    document.endStroke();
    CHECK(document.revision() == revision);
}

TEST_CASE("A placed road has its owner until it is erased", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const sim::TilePos tile{16, 24};

    apply(document, display, [&](Stroke& stroke) { return placeRoad(stroke, display.world(), 0, tile); });
    CHECK(document.data().map.terrain.roadOwnerAt(tile.x, tile.y) == 0);
    requireHashOfRebuild(document, display);
    apply(document, display, [&](Stroke& stroke) { return eraseAt(stroke, display.world(), tile); });
    CHECK(document.data().map.terrain.roadOwnerAt(tile.x, tile.y) == sim::kRoadOwnerNone);
    show(document, display, document.undo());
    CHECK(document.data().map.terrain.roadOwnerAt(tile.x, tile.y) == 0);
    requireHashOfRebuild(document, display);
}

TEST_CASE("A replaced entity is undone and redone in place", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document(testing::furnishedMap(), testing::rules());
    DisplayWorld display(document.data(), testing::gameData().sim, content::testing::testLogger());
    const std::string start = testing::fileBytes(document);

    content::MissionHouse stocked = document.data().map.houses.front();
    stocked.stock[0] = 12;
    apply(document, display, [&](Stroke& stroke) {
        stroke.replace(EntityKind::House, 0, stocked);
        return true;
    });
    const std::string end = testing::fileBytes(document);
    CHECK(end != start);

    show(document, display, document.undo());
    CHECK(testing::fileBytes(document) == start);
    show(document, display, document.redo());
    CHECK(testing::fileBytes(document) == end);
    CHECK(display.builds() == 1);
}
