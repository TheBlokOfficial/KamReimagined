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
        "procedure OnMissionStart();\nbegin\n  Actions.HouseAllow(1, 5, false);\nend;",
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

    const asset_import::UnlockImportResult result = asset_import::importMissionUnlocks(text, dat.script);
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.unlocks->hands.size() == 1);
    const data::HandUnlocks& hand = result.unlocks->hands[0];
    CHECK(hand.hand == 0);
    CHECK_FALSE(hand.rules.empty());
    CHECK(hand.start[11] == data::UnlockMode::Granted); // the Store
}
