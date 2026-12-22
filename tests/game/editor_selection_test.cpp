// What the editor's selection holds is a place in the document, found again after undo, redo, the removal
// of a player and the erasing of an earlier house.

#include "../content/game_packs.hpp"
#include "../content/test_logger.hpp"
#include "editor/selection.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/place.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/mapdoc/units.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

TEST_CASE("The editor's selection follows the document through undo, redo and removals", "[game][editor]") {
    const std::filesystem::path packDir = kr::content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("game data packs are not built");
    }
    const auto sim = kr::content::loadSimData(KR_GAME_DATA_DIR, packDir);
    REQUIRE(sim.ok());
    const auto import = kr::content::loadImportData(KR_GAME_DATA_DIR, packDir, *sim.data);
    REQUIRE(import.ok());
    kr::mapdoc::EditorDocument document =
        kr::mapdoc::EditorDocument::flat(48, 48, {.sim = *sim.data, .import = *import.data});
    kr::mapdoc::DisplayWorld display(document.data(), *sim.data, kr::content::testing::testLogger());
    const auto edit = [&](const auto& write) {
        kr::mapdoc::Stroke& stroke = document.beginStroke();
        write(stroke);
        display.mirror(document.data(), stroke.takeChange());
        display.settle();
        document.endStroke();
    };
    const auto store = std::ranges::find_if(sim.data->houseTypes.types, [](const auto& type) {
        return type.accepts == kr::data::HouseAccepts::Any;
    });
    REQUIRE(store != sim.data->houseTypes.types.end());
    const auto type = static_cast<std::uint8_t>(store - sim.data->houseTypes.types.begin());
    const kr::sim::TilePos first{8, 10};
    const kr::sim::TilePos second{24, 10};

    edit([&](kr::mapdoc::Stroke& stroke) { REQUIRE(stroke.addPlayer()); });
    edit([&](kr::mapdoc::Stroke& stroke) {
        REQUIRE(kr::mapdoc::placeHouse(stroke, display.world(), 0, type, first));
    });
    edit([&](kr::mapdoc::Stroke& stroke) {
        REQUIRE(kr::mapdoc::placeHouse(stroke, display.world(), 1, type, second));
    });
    const auto selected = kr::game::selectionAt(document.data(), sim.data->houseTypes, second);
    REQUIRE(selected);
    CHECK_FALSE(kr::game::selectionAt(document.data(), sim.data->houseTypes, {40, 40}));
    const auto at = [&] { return kr::game::resolveSelection(document.data(), *selected); };
    CHECK(at() == 1U);

    // An earlier house goes, so the selected one moves up the list.
    edit([&](kr::mapdoc::Stroke& stroke) { stroke.remove(kr::mapdoc::EntityKind::House, 0); });
    CHECK(at() == 0U);
    REQUIRE(document.undo());
    CHECK(at() == 1U);

    // Removing another player keeps it; the owner is renumbered.
    edit([&](kr::mapdoc::Stroke& stroke) { REQUIRE(stroke.removePlayer(0)); });
    REQUIRE(at());
    CHECK(document.data().map.houses[*at()].owner == 0);
    REQUIRE(document.undo());
    // Removing its own player takes it along, and undo brings it back.
    edit([&](kr::mapdoc::Stroke& stroke) { REQUIRE(stroke.removePlayer(1)); });
    CHECK_FALSE(at());
    REQUIRE(document.undo());
    CHECK(at());
    // Undoing its placement loses it, redo restores it.
    REQUIRE(document.undo());
    CHECK_FALSE(at());
    REQUIRE(document.redo());
    CHECK(at());
}
