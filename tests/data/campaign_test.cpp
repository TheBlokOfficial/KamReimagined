#include <kr/data/campaign_info.hpp>
#include <kr/data/campaign_progress.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <vector>

using namespace kr::data;

namespace {

    std::vector<std::byte> bytesOf(std::initializer_list<int> values) {
        std::vector<std::byte> bytes;
        for (const int value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        return bytes;
    }

    // Two missions: the first with one node and the bottom-left corner, the second with none.
    std::vector<std::byte> sampleInfo() {
        return bytesOf({3,    0,    'T',  'S',  'K', 2,                         //
                        0xa7, 0x00, 0x9d, 0x02, 1,   0xec, 0x00, 0x34, 0x02, 1, //
                        0x9e, 0x00, 0xc5, 0x01, 0,   0});
    }

}

TEST_CASE("info.cmp parses the id, flags, nodes and corners", "[data][campaign]") {
    const auto info = parseCampaignInfo(sampleInfo());
    REQUIRE(info.has_value());
    CHECK(info->id == "TSK");
    REQUIRE(info->missions.size() == 2);
    CHECK(info->missions[0].flag == CampaignPoint{167, 669});
    REQUIRE(info->missions[0].nodes.size() == 1);
    CHECK(info->missions[0].nodes[0] == CampaignPoint{236, 564});
    CHECK(info->missions[0].briefingCorner == BriefingCorner::BottomLeft);
    CHECK(info->missions[1].flag == CampaignPoint{158, 453});
    CHECK(info->missions[1].nodes.empty());
}

TEST_CASE("info.cmp rejects truncated, padded and out-of-range data", "[data][campaign]") {
    auto bytes = sampleInfo();
    bytes.pop_back();
    CHECK_FALSE(parseCampaignInfo(bytes).has_value());
    bytes = sampleInfo();
    bytes.push_back(std::byte{0});
    CHECK_FALSE(parseCampaignInfo(bytes).has_value());
    CHECK_FALSE(parseCampaignInfo(bytesOf({3, 0, 'T', 'S', 'K', 65})).has_value());
    CHECK_FALSE(parseCampaignInfo(bytesOf({3, 0, 'T', 'S', 'K', 1, 0, 0, 0, 0, 0, 7})).has_value());
    CHECK_FALSE(parseCampaignInfo({}).has_value());
}

TEST_CASE("campaign progress unlocks only by wins and never lowers", "[data][campaign]") {
    CampaignProgress progress;
    CHECK(isMissionUnlocked(progress, 0, false));
    CHECK_FALSE(isMissionUnlocked(progress, 1, false));
    CHECK(isMissionUnlocked(progress, 5, true));

    recordMissionWin(progress, 0, 3);
    CHECK(progress.unlocked == 1);
    CHECK(isMissionCompleted(progress, 0));
    recordMissionWin(progress, 1, 3);
    recordMissionWin(progress, 0, 3); // a replay win does not lower
    CHECK(progress.unlocked == 2);
    recordMissionWin(progress, 2, 3); // the last mission opens nothing new
    CHECK(progress.unlocked == 2);
    CHECK(isMissionCompleted(progress, 2));
    CHECK_FALSE(isMissionUnlocked(progress, 3, false));
}

TEST_CASE("campaign progress round-trips through its file", "[data][campaign]") {
    const auto dir = std::filesystem::temp_directory_path() /
                     ("kr_campaign_progress_" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto path = campaignProgressPath(dir, "TSK");
    CHECK(readCampaignProgress(path) == CampaignProgress{});

    CampaignProgress progress;
    recordMissionWin(progress, 0, 20);
    recordMissionWin(progress, 1, 20);
    REQUIRE(writeCampaignProgress(path, progress));
    CHECK(readCampaignProgress(path) == progress);
    CHECK(path.extension() != ".krsave");
    std::filesystem::remove_all(dir);
}
