#include "mapdoc_support.hpp"

#include <kr/mapdoc/map_file.hpp>
#include <kr/mapdoc/new_map.hpp>

#include <filesystem>

using namespace kr;
using namespace kr::mapdoc;

TEST_CASE("A new map depends only on its size and seed", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const EditRules rules = testing::rules();
    const NewMap spec{.width = 64, .height = 48, .seed = 7};
    EditorDocument document = newMap(spec, rules);
    CHECK_FALSE(document.canUndo());
    CHECK_FALSE(document.unsaved());
    CHECK(document.playerCount() == 1);
    // The only player stays: neither undo nor removal takes them.
    CHECK_FALSE(document.undo());
    CHECK_FALSE(document.beginStroke().removePlayer(0));
    document.endStroke();
    CHECK_FALSE(document.canUndo());

    const std::string bytes = testing::fileBytes(document);
    CHECK(testing::fileBytes(newMap(spec, rules)) == bytes);
    CHECK(testing::fileBytes(newMap({.width = 64, .height = 48, .seed = 8}, rules)) != bytes);
}

TEST_CASE("A new map survives saving and loading", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const EditRules rules = testing::rules();
    const EditorDocument document = newMap({.width = 64, .height = 64, .seed = 5}, rules);
    const std::filesystem::path maps = std::filesystem::temp_directory_path() / "kr_mapdoc_new_map_test";
    std::filesystem::remove_all(maps);
    REQUIRE(saveNewMap(document.data(), maps, "Fresh", rules).empty());
    content::KrMapReadResult read =
        content::readKrMap(maps / "Fresh" / "Fresh.krmap", {.tiles = data.import.tileDefinitions,
                                                            .houses = data.sim.houseTypes,
                                                            .units = data.sim.unitDefinitions.types,
                                                            .wares = data.sim.wares,
                                                            .fieldStages = data.sim.fieldStages,
                                                            .playerColors = data.import.playerColors});
    REQUIRE(read.ok());
    const EditorDocument loaded(std::move(*read.document), rules);
    CHECK(loaded.playerCount() == 1);
    CHECK(testing::fileBytes(loaded) == testing::fileBytes(document));
    std::filesystem::remove_all(maps);
}

TEST_CASE("A map opened without players gets one and stays unchanged", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const EditRules rules = testing::rules();
    content::MapDocument bare = newMap({.width = 32, .height = 32, .seed = 1}, rules).data();
    bare.meta.locations.clear();

    const EditorDocument opened(std::move(bare), rules);
    CHECK(opened.playerCount() == 1);
    CHECK_FALSE(opened.canUndo());
    CHECK_FALSE(opened.unsaved());
}
