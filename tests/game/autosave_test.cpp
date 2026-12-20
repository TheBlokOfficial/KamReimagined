#include "../content/scenario_support.hpp"

#include <kr/content/save_file.hpp>
#include <kr/content/scenario.hpp>
#include <kr/game/autosave.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

using kr::game::AutosaveStep;

TEST_CASE("Only a new solo match autosaves when it opens", "[game][autosave]") {
    CHECK(kr::game::autosaveOnOpen(0, false));
    CHECK_FALSE(kr::game::autosaveOnOpen(0, true));
    CHECK_FALSE(kr::game::autosaveOnOpen(kr::game::kAutosaveInterval, false));
}

TEST_CASE("Autosave files are named by place, newest first", "[game][autosave]") {
    CHECK(kr::game::autosaveName(1) == "autosave01");
    CHECK(kr::game::autosaveName(5) == "autosave05");
}

TEST_CASE("The rotation of three autosaves drops the oldest and makes the fresh one newest",
          "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave03", ""},
                                             {"autosave02", "autosave03"},
                                             {"autosave01", "autosave02"},
                                             {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(3) == expected);
}

TEST_CASE("The default rotation keeps five autosaves", "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave05", ""},           {"autosave04", "autosave05"},
                                             {"autosave03", "autosave04"}, {"autosave02", "autosave03"},
                                             {"autosave01", "autosave02"}, {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(kr::game::kAutosaveCount) == expected);
}

TEST_CASE("The rotation of one autosave replaces the previous one", "[game][autosave]") {
    const std::vector<AutosaveStep> expected{{"autosave01", ""}, {"autosave", "autosave01"}};
    CHECK(kr::game::autosaveRotation(1) == expected);
}

TEST_CASE("A named save is written as <name>.krsave and may be overwritten", "[game][autosave]") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "kr_named_save_test";
    std::filesystem::remove_all(dir);
    const kr::content::SaveFile save;
    CHECK(kr::game::writeNamedSave(dir, "My game", save));
    CHECK(std::filesystem::exists(dir / "My game.krsave"));
    CHECK(kr::game::writeNamedSave(dir, "My game", save));
    std::filesystem::remove_all(dir);
}

// What a desync leaves for an offline diff must hold the frozen world exactly, so it is read back here the
// way the Load page does and hashed.
TEST_CASE("A diagnostic save is named by the desync tick and loads back to the same state",
          "[game][autosave][save]") {
    const kr::content::testing::ScenarioData* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto fingerprint =
        kr::content::rulesFingerprint(KR_ASSETS_DIR, kr::content::testing::gamePackDir());
    REQUIRE(fingerprint.has_value());
    kr::content::Scenario scenario = kr::content::testing::loadTestScenario("feed_hungry_warrior");
    kr::content::ScenarioRun run(scenario);
    run.advance(50);

    kr::content::SaveFile save;
    save.header.rulesFingerprint = *fingerprint;
    save.header.saveTime = 1765929600;
    save.header.gameTicks = static_cast<std::uint32_t>(scenario.world.tickCount());
    save.session.look = scenario.look;
    save.session.seed = scenario.world.seed();
    save.startSnapshot = kr::sim::saveWorld(scenario.world);
    save.world = kr::sim::saveWorld(scenario.world);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "kr_diagnostic_save_test";
    std::filesystem::remove_all(dir);
    const kr::game::DiagnosticSaveResult written = kr::game::writeDiagnosticSave(dir, 40, save);
    CHECK(written.error.empty());
    CHECK(written.path == dir / "desync_40_1765929600.krsave");
    kr::content::LoadSaveResult loaded = kr::content::loadSave(written.path, data->sim, *fingerprint);
    REQUIRE(loaded.status == kr::content::SaveStatus::Ok);
    CHECK(kr::content::testing::stateHash(*loaded.world) == kr::content::testing::stateHash(scenario.world));

    // A saves folder that cannot be made is reported, not thrown.
    const std::filesystem::path blocked = dir / "file";
    std::ofstream(blocked) << "not a folder";
    const kr::game::DiagnosticSaveResult failed = kr::game::writeDiagnosticSave(blocked, 40, save);
    CHECK_FALSE(failed.error.empty());
    std::filesystem::remove_all(dir);
}
