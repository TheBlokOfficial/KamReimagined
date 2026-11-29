#include "scenario_support.hpp"

#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

using kr::content::SaveFile;
using kr::content::SaveStatus;

namespace {

    constexpr std::uint64_t kFingerprint = 0x1234'5678'9ABC'DEF0ULL;

    fs::path tempSave(const std::string& name) {
        return fs::temp_directory_path() / ("kr_save_file_test_" + name + ".krsave");
    }

    std::vector<kr::content::CommandLogEntry> sampleLog() {
        const std::vector<kr::sim::IssuedCommand> first{{.hand = 0, .command = kr::sim::SetDeliveryMode{}}};
        const std::vector<kr::sim::IssuedCommand> second{
            {.hand = 1, .command = kr::sim::SchoolMove{.house = {}, .from = 1, .to = 2}},
            {.hand = 0, .command = kr::sim::SetWoodcutterMode{}}};
        return {{.tick = 0, .commands = kr::sim::encodeCommands(first)},
                {.tick = 17, .commands = kr::sim::encodeCommands(second)}};
    }

    // Every part present but no real world, enough for the container's own checks.
    SaveFile headlessSave() {
        SaveFile save;
        save.header.rulesFingerprint = kFingerprint;
        save.header.mapName = "Test map";
        save.session.look.looks.resize(2);
        save.session.look.kindSnapshot = {1, 2, 3};
        save.startSnapshot = {std::byte{1}, std::byte{2}};
        save.commandLog = sampleLog();
        save.world = {std::byte{3}, std::byte{4}, std::byte{5}};
        return save;
    }

    std::string fileBytes(const fs::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    void writeBytes(const fs::path& path, const std::string& bytes) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }

}

TEST_CASE("A save round-trips its header, session, log and world", "[content][save]") {
    using kr::content::testing::stateHash;
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint = kr::content::rulesFingerprint(KR_ASSETS_DIR, std::getenv("KR_KAM_REMAKE_DIR"));
    REQUIRE(fingerprint.has_value());

    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    SaveFile save;
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    kr::content::ScenarioRun run(scenario);
    run.advance(50);
    save.world = kr::sim::saveWorld(scenario.world);
    save.header = {.rulesFingerprint = *fingerprint,
                   .buildId = "build 1",
                   .saveTime = 1'800'000'000,
                   .mapName = "Feed",
                   .gameTicks = scenario.world.tickCount(),
                   .localHand = 2};
    save.session.playerColors[3] = {10, 20, 30};
    save.session.look = scenario.look;
    save.session.seed = scenario.world.seed();
    save.session.localHand = 2;
    save.session.lastSaveName = "autosave01";
    save.session.camera = {.centreX = 12.5F, .centreY = 7.25F, .zoom = 1.5F};
    save.commandLog = sampleLog();

    const fs::path path = tempSave("round_trip");
    REQUIRE(kr::content::writeSave(path, save));

    const auto header = kr::content::readSaveHeader(path, *fingerprint);
    REQUIRE(header.status == SaveStatus::Ok);
    REQUIRE(header.header.has_value());
    CHECK(header.header->buildId == "build 1");
    CHECK(header.header->saveTime == 1'800'000'000);
    CHECK(header.header->mapName == "Feed");
    CHECK(header.header->gameTicks == 50);
    CHECK(header.header->localHand == 2);

    auto loaded = kr::content::loadSave(path, data->sim, *fingerprint);
    REQUIRE(loaded.status == SaveStatus::Ok);
    REQUIRE(loaded.world.has_value());
    CHECK(loaded.world->tickCount() == scenario.world.tickCount());
    CHECK(stateHash(*loaded.world) == stateHash(scenario.world));
    const kr::content::SaveSession& session = loaded.save->session;
    CHECK(session.playerColors[3] == kr::data::Rgb8{10, 20, 30});
    CHECK(session.look.looks == scenario.look.looks);
    CHECK(session.look.kindSnapshot == scenario.look.kindSnapshot);
    CHECK(session.seed == scenario.world.seed());
    CHECK(session.lastSaveName == "autosave01");
    CHECK(session.camera.centreX == 12.5F);
    CHECK(session.camera.zoom == 1.5F);
    CHECK(loaded.save->commandLog == save.commandLog);
    CHECK(loaded.save->startSnapshot == save.startSnapshot);
    fs::remove(path);
}

TEST_CASE("A save of other rules or another world version is incompatible", "[content][save]") {
    const fs::path path = tempSave("incompatible");
    SaveFile save = headlessSave();
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Ok);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Ok);

    // The header is still there for the Load list's red row.
    const auto otherRules = kr::content::readSaveHeader(path, kFingerprint + 1);
    CHECK(otherRules.status == SaveStatus::Incompatible);
    CHECK(otherRules.header.has_value());
    CHECK(kr::content::readSave(path, kFingerprint + 1).status == SaveStatus::Incompatible);

    save.header.worldVersion = kr::sim::kWorldSaveVersion - 1;
    REQUIRE(kr::content::writeSave(path, save));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Incompatible);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Incompatible);
    fs::remove(path);
}

TEST_CASE("A truncated or foreign save fails cleanly", "[content][save]") {
    const fs::path path = tempSave("truncated");
    REQUIRE(kr::content::writeSave(path, headlessSave()));
    const std::string whole = fileBytes(path);
    REQUIRE(kr::content::readSave(path, kFingerprint).save->commandLog == sampleLog());

    for (const std::size_t length : {std::size_t{0}, std::size_t{5}, std::size_t{14}}) {
        writeBytes(path, whole.substr(0, length));
        CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
        CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);
    }
    // Only the tail is missing: the header still lists, the save does not load.
    writeBytes(path, whole.substr(0, whole.size() - 1));
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Ok);
    CHECK(kr::content::readSave(path, kFingerprint).status == SaveStatus::Corrupt);

    std::string foreign = whole;
    foreign[0] = 'X';
    writeBytes(path, foreign);
    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Corrupt);
    fs::remove(path);

    CHECK(kr::content::readSaveHeader(path, kFingerprint).status == SaveStatus::Unreadable);
}
