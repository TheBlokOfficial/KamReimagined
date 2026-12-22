#include "mapdoc_support.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/mapdoc/map_file.hpp>

#include <array>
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

    // `map` and `meta` are what opening the saved copy of `document` gave. Events are not stored.
    void checkCopy(const content::MapDocument& document, const content::OriginalMap& map,
                   const std::optional<content::MapMeta>& meta) {
        const sim::Terrain& a = document.map.terrain;
        const sim::Terrain& b = map.terrain;
        REQUIRE(a.width() == b.width());
        REQUIRE(a.height() == b.height());
        CHECK(std::ranges::equal(a.heights(), b.heights()));
        CHECK(std::ranges::equal(a.kinds(), b.kinds()));
        CHECK(std::ranges::equal(a.ground(), b.ground()));
        CHECK(std::ranges::equal(a.target(), b.target()));
        CHECK(std::ranges::equal(a.objects(), b.objects()));
        CHECK(std::ranges::equal(a.overlays(), b.overlays()));
        CHECK(std::ranges::equal(a.deposits(), b.deposits()));
        CHECK(std::ranges::equal(a.tileBases(), b.tileBases()));
        CHECK(std::ranges::equal(a.mineSites(), b.mineSites()));
        REQUIRE(meta);
        CHECK(*meta == document.meta);
        CHECK(map.houses.size() == document.map.houses.size());
        CHECK(map.units.size() == document.map.units.size());
        CHECK(map.groups.size() == document.map.groups.size());
        CHECK(map.groupOrders.size() == document.map.groupOrders.size());
        CHECK(map.alliances.size() == document.map.alliances.size());
        CHECK(map.houseLocks.size() == document.map.houseLocks.size());
        CHECK(map.fields.size() == document.map.fields.size());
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

TEST_CASE("Saving under a name overwrites only the map itself", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    using Status = SaveResult::Status;
    const fs::path root = freshDir("kr_mapdoc_save_under_test");
    const std::array dirs{root / "Maps", root / "MapsMP"};
    fs::create_directories(dirs[0]);
    fs::create_directories(dirs[1] / "Shipped");
    const fs::path shipped = dirs[1] / "Shipped" / "Shipped.map";
    std::ofstream(shipped) << "original";
    const auto entries = [&root] {
        return std::distance(fs::recursive_directory_iterator(root), fs::recursive_directory_iterator());
    };
    EditorDocument document = EditorDocument::flat(16, 16, testing::rules());
    const auto save = [&](const fs::path& mapPath, std::string_view name) {
        return saveUnder(document.data(), mapPath, name, dirs, testing::rules());
    };
    const auto heightIn = [](const fs::path& path) {
        return content::readKrMap(path, readRules()).document->map.terrain.heightAt(1, 1);
    };

    // A new map, a shipped one and a Remake one never write over what is there.
    const auto untouched = entries();
    CHECK(save({}, "").status == Status::NeedsName);
    CHECK(save(shipped, "").status == Status::NeedsName);
    CHECK(save({}, "Shipped").status == Status::NameTaken);
    CHECK(save(shipped, "Shipped").status == Status::NameTaken);
    CHECK(entries() == untouched);
    const SaveResult copied = save(shipped, "Converted");
    REQUIRE(copied.status == Status::Written);
    CHECK(copied.path == dirs[0] / "Converted" / "Converted.krmap");
    CHECK(bytesOf(shipped) == "original");

    raise(document, 40);
    const SaveResult first = save({}, "Mine");
    REQUIRE(first.status == Status::Written);
    const fs::path mine = dirs[0] / "Mine" / "Mine.krmap";
    CHECK(first.path == mine);

    // Its own name, or none, writes the same file and nothing else.
    const auto saved = entries();
    for (const char* name : {"Mine", ""}) {
        raise(document, name[0] != 0 ? 50 : 60);
        const SaveResult again = save(mine, name);
        REQUIRE(again.status == Status::Written);
        CHECK(again.path == mine);
        CHECK(entries() == saved);
        CHECK(heightIn(mine) == (name[0] != 0 ? 50 : 60));
    }

    // Another map's name is refused.
    const std::string kept = bytesOf(copied.path);
    CHECK(save(mine, "Converted").status == Status::NameTaken);
    CHECK(bytesOf(copied.path) == kept);

    // A new name writes a copy, which later saves go to. The name is not plain ASCII, as a map file
    // renamed by hand may be.
    const std::string before = bytesOf(mine);
    raise(document, 70);
    const SaveResult copy = save(mine, "\xC5\x81\xC4\x85ka");
    REQUIRE(copy.status == Status::Written);
    CHECK(fs::exists(copy.path));
    raise(document, 80);
    const SaveResult next = save(copy.path, "");
    REQUIRE(next.status == Status::Written);
    CHECK(next.path == copy.path);
    CHECK(heightIn(copy.path) == 80);
    CHECK(bytesOf(mine) == before);

    // A map in the multiplayer folder stays there.
    fs::rename(dirs[0] / "Mine", dirs[1] / "Mine");
    const auto moved = entries();
    CHECK(save(dirs[1] / "Mine" / "Mine.krmap", "Mine").status == Status::Written);
    CHECK(entries() == moved);
    fs::remove_all(root);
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

namespace {

    // A Remake map names its players in its script only; the copy must still be a map the format takes.
    void checkCopies(const std::vector<fs::path>& maps) {
        const testing::GameData& data = testing::gameData();
        const auto missionRules = content::makeMissionRules(data.sim, data.import);
        const fs::path out = freshDir("kr_mapdoc_remake_copy_test");
        int saved = 0;
        for (const fs::path& path : maps) {
            INFO(path.string());
            std::string note;
            auto loaded = content::loadMapFile(path, data.import.transitions, &missionRules, note);
            INFO(loaded.error << note);
            CHECK(loaded.ok());
            // A mission that cannot be read leaves a map without its content, which is not a copy of it.
            CHECK(note.empty());
            if (!loaded.ok() || !note.empty()) {
                continue;
            }
            content::MapDocument document{.map = std::move(*loaded.map)};
            completeRemakeMap(document, path, data.import);
            const std::string name = "copy" + std::to_string(saved);
            const auto issues = saveNewMap(document, out, name, testing::rules());
            if (!issues.empty()) {
                UNSCOPED_INFO(issues.front().where << ": " << issues.front().message);
                CHECK(issues.empty());
                continue;
            }
            ++saved;
            const fs::path copy = out / name / (name + ".krmap");
            auto reopened = content::loadMapFile(copy, data.import.transitions, &missionRules, note);
            INFO(reopened.error);
            CHECK(reopened.ok());
            if (reopened.ok()) {
                checkCopy(document, *reopened.map, reopened.meta);
                // What the reader dropped or changed would change the files of a second save.
                content::MapDocument again{.map = std::move(*reopened.map)};
                again.meta = reopened.meta.value_or(content::MapMeta{});
                REQUIRE(saveNewMap(again, out / "again", name, testing::rules()).empty());
                for (const char* extension : {".krmap", ".krlayers"}) {
                    const std::string file = name + extension;
                    CHECK(bytesOf(out / name / file) == bytesOf(out / "again" / name / file));
                }
                fs::remove_all(out / "again");
            }
            fs::remove_all(out / name);
        }
        CHECK(saved == static_cast<int>(maps.size()));
        fs::remove_all(out);
    }

}

TEST_CASE("Varied installed Remake maps can be saved as copies that open equal", "[mapdoc][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    checkCopies(testing::variedRemakeMaps(kamDir));
}

TEST_CASE("Installed Remake maps can be saved as copies that open equal", "[.all-maps][mapdoc][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<fs::path> maps = testing::allRemakeMaps(kamDir);
    CHECK_FALSE(maps.empty());
    checkCopies(maps);
}
