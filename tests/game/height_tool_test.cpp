#include "../content/game_packs.hpp"
#include "../content/test_logger.hpp"
#include "editor/terrain_page.hpp"

#include <kr/content/world_assembly.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace kr;

TEST_CASE("A height stroke gives a frame's time to one vertex and is one undo step", "[game][editor]") {
    const std::filesystem::path packDir = content::testing::gamePackDir();
    if (packDir.empty()) {
        SKIP("game data packs are not built");
    }
    const auto sim = content::loadSimData(KR_GAME_DATA_DIR, packDir);
    REQUIRE(sim.ok());
    const auto import = content::loadImportData(KR_GAME_DATA_DIR, packDir, *sim.data);
    REQUIRE(import.ok());
    mapdoc::EditorDocument document =
        mapdoc::EditorDocument::flat(32, 32, {.sim = *sim.data, .import = *import.data});
    mapdoc::DisplayWorld display(document.data(), *sim.data, content::testing::testLogger());
    game::EditorSession session{.document = document, .display = display, .mapPath = {}, .apply = {}};
    const mapdoc::BrushArea area{.radius = 2};
    game::HeightTool tool(area);
    const sim::Terrain& terrain = document.data().map.terrain;

    static_cast<void>(document.beginStroke());
    session.vertex = {4, 4};
    tool.press(session, {4, 4}, platform::MouseButton::Left);
    tool.drag(session, {4, 4}, 0);
    session.vertex = {24, 24};
    tool.drag(session, {24, 24}, 1000);
    tool.release(session);
    document.endStroke();

    CHECK(terrain.heightAt(24, 24) == mapdoc::kDefaultHeightSpeed);
    CHECK(terrain.heightAt(14, 14) == 0); // nothing painted on the way

    REQUIRE(document.undo());
    CHECK(terrain.heightAt(24, 24) == 0);
    CHECK_FALSE(document.canUndo());
}
