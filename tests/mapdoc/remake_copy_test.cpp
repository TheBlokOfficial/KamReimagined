#include "mapdoc_support.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/mapdoc/map_file.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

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

    content::AssembleResult assemble(const fs::path& mapPath, const std::vector<content::MatchSlot>& slots,
                                     const content::ImportData& importData) {
        content::MatchRequest request;
        request.mapPath = mapPath;
        request.seed = 1;
        request.slots = slots;
        return content::assembleMatch(request, testing::gameData().sim, importData,
                                      content::testing::testLogger());
    }

    std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // Both starts give the same match.
    void checkSameStart(const fs::path& map, const fs::path& copy,
                        const std::vector<content::MatchSlot>& slots, const content::ImportData& importData,
                        bool sameColors = true) {
        const content::AssembleResult direct = assemble(map, slots, importData);
        const content::AssembleResult ours = assemble(copy, slots, importData);
        INFO((slots.empty() ? "single player" : "lobby") << ' ' << direct.error << ' ' << ours.error);
        REQUIRE(direct.setup.has_value() == ours.setup.has_value());
        if (!direct.setup) {
            return;
        }
        CHECK(direct.setup->localHand == ours.setup->localHand);
        CHECK(direct.setup->mode == ours.setup->mode);
        if (sameColors) {
            CHECK(direct.setup->playerColors == ours.setup->playerColors);
        }
        CHECK(direct.setup->startTiles == ours.setup->startTiles);
        CHECK(stateHash(direct.setup->world) == stateHash(ours.setup->world));
    }

}

TEST_CASE("A copy of a Remake map keeps its title, description and author", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const fs::path dir = freshDir("kr_mapdoc_remake_text_test");
    std::ofstream(dir / "Old Ford.dat") << "!SET_MAX_PLAYER 1\n";
    // A tab is no character of a map's text, and 0xB3 alone is no UTF-8.
    std::ofstream(dir / "Old Ford.txt", std::ios::binary)
        << "SmallDesc\r\nShort\r\nBigDesc\r\nOne ford.|Two\tsides.\r\nAuthor\r\nW\xB3 "
        << std::string(300, 'a') << "\r\n";
    content::MapDocument document = EditorDocument::flat(16, 16, testing::rules()).data();

    completeRemakeMap(document, dir / "Old Ford.map", testing::gameData().import);

    CHECK(document.meta.title == "Old Ford");
    CHECK(document.meta.description == "One ford.\nTwo sides.");
    CHECK(document.meta.author == "W? " + std::string(197, 'a'));
    CHECK(content::toMapText("a\xC5\x82", 2) == "a"); // never half a character
    fs::remove_all(dir);
}

TEST_CASE("A location left closed leaves no trace in a match", "[mapdoc]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const fs::path dir = freshDir("kr_mapdoc_closed_test");
    content::MapDocument plain = EditorDocument::flat(32, 32, testing::rules()).data();
    plain.meta.locations = {{.human = true}, {.human = true}};
    content::MapDocument laden = plain;
    content::OriginalMap& map = laden.map;
    map.centerScreens[1] = sim::TilePos{20, 20};
    map.houseLocks = {{.hand = 1, .type = 0, .mode = sim::HouseLock::Granted, .all = true}};
    map.unlockRules = {{.hand = 1, .when = 0, .type = 1}};
    map.clearUps = {{.hand = 1, .all = true, .at = {}, .radius = 0}};
    map.alliances = {{.hand = 0, .other = 1, .alliance = sim::Alliance::Ally}};
    map.goals = {{.hand = 0, .kind = content::MissionGoalKind::Victory, .condition = 3, .target = 1}};
    REQUIRE(saveNewMap(plain, dir, "Plain", testing::rules()).empty());
    REQUIRE(saveNewMap(laden, dir, "Laden", testing::rules()).empty());

    checkSameStart(dir / "Plain" / "Plain.krmap", dir / "Laden" / "Laden.krmap",
                   {{.kind = content::SlotKind::Human, .location = 0}}, testing::gameData().import);
    fs::remove_all(dir);
}

namespace {

    // Scripted events are the one part of a mission a copy drops, so each Remake map is loaded without them.
    void compareStarts(const std::vector<fs::path>& maps) {
        const testing::GameData& data = testing::gameData();
        content::ImportData importData = data.import;
        importData.eventsDir.clear();
        const auto missionRules = content::makeMissionRules(data.sim, importData);
        const fs::path out = freshDir("kr_mapdoc_remake_start_test");
        for (const fs::path& path : maps) {
            INFO(path.string());
            std::string note;
            auto loaded = content::loadMapFile(path, importData.transitions, &missionRules, note);
            INFO(loaded.error << note);
            CHECK((loaded.ok() && note.empty()));
            if (!loaded.ok() || !note.empty()) {
                continue;
            }
            content::MapDocument document{.map = std::move(*loaded.map)};
            completeRemakeMap(document, path, importData);
            const std::string name = "copy";
            const auto issues = saveNewMap(document, out, name, testing::rules());
            if (!issues.empty()) {
                UNSCOPED_INFO(issues.front().where << ": " << issues.front().message);
                CHECK(issues.empty());
                continue;
            }
            const fs::path copy = out / name / (name + ".krmap");

            checkSameStart(path, copy, {}, importData);
            std::vector<content::MatchSlot> everyone;
            for (std::size_t i = 0; i < document.meta.locations.size(); ++i) {
                if (document.meta.locations[i].human) {
                    everyone.push_back(
                        {.kind = content::SlotKind::Human, .location = static_cast<std::uint8_t>(i)});
                }
            }
            if (!everyone.empty()) {
                checkSameStart(path, copy, everyone, importData);
            }
            // A closed location matches too where the mission laid no road, field or house for it, which a
            // copy would keep. Its colour, which nobody sees, stays as the map stores it.
            if (path.stem() == "Cursed Land") {
                REQUIRE(everyone.size() > 1);
                everyone.pop_back();
                checkSameStart(path, copy, everyone, importData, false);
            }
            fs::remove_all(out / name);
        }
        fs::remove_all(out);
    }

}

TEST_CASE("Varied installed Remake maps saved as copies start the same match", "[mapdoc][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    compareStarts(testing::variedRemakeMaps(kamDir));
}

TEST_CASE("Every installed Remake map saved as a copy starts the same match",
          "[.all-maps][mapdoc][kam][slow]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr || content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const std::vector<fs::path> maps = testing::allRemakeMaps(kamDir);
    CHECK_FALSE(maps.empty());
    compareStarts(maps);
}
