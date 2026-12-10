// Real KaM Remake campaigns. Runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation; otherwise
// the test is skipped. info.cmp layout: docs/research/kam-remake/campaign-data.md.

#include "test_logger.hpp"

#include <kr/content/campaign_catalog.hpp>
#include <kr/data/campaign_info.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

TEST_CASE("KaM Remake TSK and TPR campaigns parse with their mission counts",
          "[content][campaign][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const std::filesystem::path campaigns = std::filesystem::path(dir) / "Campaigns";
    CHECK(kr::data::readCampaignInfo(campaigns / "The Shattered Kingdom" / "info.cmp")->missions.size() ==
          20);
    CHECK(kr::data::readCampaignInfo(campaigns / "The Peasants Rebellion" / "info.cmp")->missions.size() ==
          14);

    const std::vector<std::string> chain = {"eng"};
    const auto catalog =
        kr::content::CampaignCatalog::scan(campaigns, chain, kr::content::testing::testLogger());
    int found = 0;
    for (const auto& entry : catalog.campaigns()) {
        if (entry.id == "TSK" || entry.id == "TPR") {
            ++found;
            CHECK_FALSE(entry.title.empty());
            CHECK_FALSE(entry.missions.front().name.empty());
            CHECK_FALSE(entry.missions.front().briefing.empty());
            CHECK_FALSE(entry.missions.front().briefingAudio.empty());
            CHECK(entry.missions.size() == (entry.id == "TSK" ? 20U : 14U));
        }
    }
    CHECK(found == 2);
}
