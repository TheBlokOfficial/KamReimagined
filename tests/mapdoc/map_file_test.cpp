#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/mapdoc/map_file.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace kr;
using namespace kr::mapdoc;

namespace {

    namespace fs = std::filesystem;

    fs::path freshDir(const char* name) {
        const fs::path dir = fs::temp_directory_path() / name;
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    std::string bytesOf(const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    content::KrMapRules readRules() {
        const testing::GameData& data = testing::gameData();
        return {.tiles = data.import.tileDefinitions,
                .houses = data.sim.houseTypes,
                .units = data.sim.unitDefinitions.types,
                .wares = data.sim.wares,
                .fieldStages = data.sim.fieldStages,
                .playerColors = data.import.playerColors};
    }

    void raise(EditorDocument& document, std::uint8_t height) {
        Stroke& stroke = document.beginStroke();
        stroke.setHeight(1, 1, height);
        document.endStroke();
    }

}

TEST_CASE("A saved new map reads back as the document and keeps its name", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const fs::path maps = freshDir("kr_mapdoc_save_test");
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    raise(document, 40);
    Stroke& planting = document.beginStroke();
    TileState planted = planting.tile(3, 3);
    planted.object = 0;
    planting.setTile(3, 3, planted);
    document.endStroke();

    REQUIRE(saveNewMap(document.data(), maps, "Mine", testing::rules()).empty());
    const fs::path path = maps / "Mine" / "Mine.krmap";
    const content::KrMapReadResult read = content::readKrMap(path, readRules());
    REQUIRE(read.ok());
    CHECK(read.document->meta == document.data().meta);
    CHECK(read.document->meta.playableAsSp);
    CHECK(read.document->map.terrain.objectAt(3, 3) == 0);
    CHECK(std::ranges::equal(read.document->map.terrain.heights(), document.data().map.terrain.heights()));

    // A taken name is refused and the map under it stays.
    const std::string before = bytesOf(path);
    raise(document, 60);
    CHECK_FALSE(saveNewMap(document.data(), maps, "Mine", testing::rules()).empty());
    CHECK(isMapNameTaken("mine", {&maps, 1}));
    CHECK(bytesOf(path) == before);

    CHECK(savesInPlace(path));
    CHECK_FALSE(savesInPlace(maps / "Shipped" / "Shipped.map"));
    CHECK_FALSE(savesInPlace({}));
    REQUIRE(saveMap(document.data(), path, testing::rules()).empty());
    CHECK(bytesOf(maps / "Mine" / "Mine.krlayers").size() > 0);
    CHECK(content::readKrMap(path, readRules()).document->map.terrain.heightAt(1, 1) == 60);

    // A save that cannot be written says why and leaves no folder behind.
    std::ofstream(maps / "file") << "x";
    CHECK_FALSE(saveNewMap(document.data(), maps / "file", "Other", testing::rules()).empty());
    fs::remove_all(maps);
}

TEST_CASE("Undoing back to the saved step reads as saved", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    CHECK_FALSE(document.unsaved());
    raise(document, 40);
    CHECK(document.unsaved());
    document.markSaved();
    raise(document, 50);
    CHECK(document.unsaved());
    CHECK(document.undo());
    CHECK_FALSE(document.unsaved());
    CHECK(document.undo());
    CHECK(document.unsaved());
    CHECK(document.redo());
    CHECK_FALSE(document.unsaved());
    CHECK(document.undo());
    raise(document, 40); // equal bytes, but the saved step is gone from the history
    CHECK(document.unsaved());
}

TEST_CASE("A test copy starts a match and leaves the document alone", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const fs::path user = freshDir("kr_mapdoc_try_test");
    EditorDocument document = EditorDocument::flat(32, 32, testing::rules());
    raise(document, 40);
    const fs::path folder = user / "EditorTry";

    REQUIRE(writeTryCopy(document.data(), folder, "New", tryPlayer(document.data(), 0), testing::rules())
                .empty());
    CHECK(document.data().map.clearUps.empty());
    CHECK(document.unsaved());
    CHECK(document.canUndo());

    const fs::path copy = tryCopyPath(folder, "New");
    content::MatchRequest request;
    request.mapPath = copy;
    request.seed = 1;
    const content::AssembleResult match =
        content::assembleMatch(request, data.sim, data.import, content::testing::testLogger());
    CHECK(match.error.empty());

    removeTryCopy(copy);
    CHECK_FALSE(fs::exists(folder));
    fs::remove_all(user);
}

// A Remake map names its players in its script only; the copy must still be a map the format takes.
TEST_CASE("Installed Remake maps can be saved as copies", "[mapdoc][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const testing::GameData& data = testing::gameData();
    const auto missionRules = content::makeMissionRules(data.sim, data.import);
    const fs::path out = freshDir("kr_mapdoc_remake_copy_test");
    int saved = 0;
    for (const char* root : {"Campaigns", "Maps", "MapsMP"}) {
        std::error_code error;
        for (const auto& entry : fs::recursive_directory_iterator(fs::path(kamDir) / root, error)) {
            fs::path path = entry.path();
            if (path.extension() != ".map" || !fs::exists(fs::path(path).replace_extension(".dat"))) {
                continue;
            }
            std::string note;
            auto loaded = content::loadMapFile(path, data.import.transitions, &missionRules, note);
            if (!loaded.ok() || !note.empty()) {
                continue;
            }
            content::MapDocument document{.map = std::move(*loaded.map)};
            completeRemakeMap(document, path, data.import);
            const std::string name = "copy" + std::to_string(saved);
            const auto issues = saveNewMap(document, out, name, testing::rules());
            INFO(path.string());
            if (!issues.empty()) {
                UNSCOPED_INFO(issues.front().where << ": " << issues.front().message);
            }
            CHECK(issues.empty());
            ++saved;
            fs::remove_all(out / name);
        }
    }
    CHECK(saved > 0);
    fs::remove_all(out);
}
