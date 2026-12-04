#include <kr/asset_import/unlock_script.hpp>
#include <kr/data/mission_script.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace kr;

TEST_CASE("a script that is not the shared lock frame is refused", "[asset_import][unlocks]") {
    const asset_import::UnlockImportResult result = asset_import::importMissionUnlocks(
        asset_import::readCampaignScript(
            "procedure OnMissionStart();\nbegin\n  Actions.HouseAllow(1, 5, false);\nend;"),
        data::MissionScript{});
    CHECK_FALSE(result.ok());
    CHECK_FALSE(result.error.empty());
}

TEST_CASE("TSK20's script imports into hand 0's start locks and rules", "[asset_import][unlocks]") {
    const char* kamDir = std::getenv("KR_KAM_REMAKE_DIR");
    if (kamDir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const std::filesystem::path dir =
        std::filesystem::path(kamDir) / "Campaigns" / "The Shattered Kingdom" / "TSK20";
    std::ifstream scriptFile(dir / "TSK20.script", std::ios::binary);
    REQUIRE(scriptFile);
    const std::string text((std::istreambuf_iterator<char>(scriptFile)), std::istreambuf_iterator<char>());
    const data::MissionReadResult dat = data::readMission(dir / "TSK20.dat");
    REQUIRE(dat.ok());

    const asset_import::UnlockImportResult result =
        asset_import::importMissionUnlocks(asset_import::readCampaignScript(text), dat.script);
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.unlocks->hands.size() == 1);
    const data::HandUnlocks& hand = result.unlocks->hands[0];
    CHECK(hand.hand == 0);
    CHECK_FALSE(hand.rules.empty());
    CHECK(hand.start[11] == data::UnlockMode::Granted); // the Store
}

namespace {

    // The hand 0 locks of one TSK or TPR mission read from the installation, or a failed REQUIRE.
    data::HandUnlocks importFromInstallation(const std::string& campaign, const std::string& mission) {
        const std::filesystem::path dir =
            std::filesystem::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / campaign / mission;
        std::ifstream scriptFile(dir / (mission + ".script"), std::ios::binary);
        REQUIRE(scriptFile);
        const std::string text((std::istreambuf_iterator<char>(scriptFile)),
                               std::istreambuf_iterator<char>());
        const data::MissionReadResult dat = data::readMission(dir / (mission + ".dat"));
        REQUIRE(dat.ok());
        const asset_import::UnlockImportResult result =
            asset_import::importMissionUnlocks(asset_import::readCampaignScript(text), dat.script);
        INFO(mission << ": " << result.error);
        REQUIRE(result.ok());
        return result.unlocks->hands.at(0);
    }

}

// campaign-house-locks.md section 1 (TSK08 start grants) and section 2 (the TPR14 script leaves type 17
// alone).
TEST_CASE("TSK08 grants the Watch tower and Quarry at the start, the Store is only allowed",
          "[asset_import][unlocks]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const data::HandUnlocks hand = importFromInstallation("The Shattered Kingdom", "TSK08");
    CHECK(hand.start[11] == data::UnlockMode::Default);
    CHECK(hand.start[17] == data::UnlockMode::Granted);
    CHECK(hand.start[14] == data::UnlockMode::Granted);
    CHECK(hand.start[6] == data::UnlockMode::Blocked); // the Fisherman is never opened
}

TEST_CASE("TPR14 keeps the Watch tower the .dat releases and TPR04 (no parentheses) imports",
          "[asset_import][unlocks]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const data::HandUnlocks tpr14 = importFromInstallation("The Peasants Rebellion", "TPR14");
    CHECK(tpr14.start[17] == data::UnlockMode::Granted);
    CHECK(tpr14.start[11] == data::UnlockMode::Default);
    CHECK_FALSE(tpr14.rules.empty());

    const data::HandUnlocks tpr04 = importFromInstallation("The Peasants Rebellion", "TPR04");
    CHECK(tpr04.start[17] == data::UnlockMode::Blocked);
    CHECK_FALSE(tpr04.rules.empty());
}

TEST_CASE("every scripted TSK and TPR mission imports", "[asset_import][unlocks]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    for (const char* mission : {"TSK01", "TSK02", "TSK04", "TSK05", "TSK07", "TSK09", "TSK11", "TSK12",
                                "TSK14", "TSK15", "TSK16", "TSK18"}) {
        CHECK_FALSE(importFromInstallation("The Shattered Kingdom", mission).rules.empty());
    }
    for (const char* mission : {"TPR03", "TPR06", "TPR07", "TPR09", "TPR10", "TPR12"}) {
        CHECK_FALSE(importFromInstallation("The Peasants Rebellion", mission).rules.empty());
    }
}
