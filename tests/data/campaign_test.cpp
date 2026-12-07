#include <kr/data/campaign_info.hpp>
#include <kr/data/campaign_progress.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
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
    // A node count larger than the bytes left.
    CHECK_FALSE(parseCampaignInfo(bytesOf({3, 0, 'T', 'S', 'K', 1, 0, 0, 0, 0, 200, 1, 2})).has_value());
}

TEST_CASE("info.cmp accepts exactly 64 missions", "[data][campaign]") {
    std::vector<std::byte> bytes = bytesOf({3, 0, 'T', 'S', 'K', 64});
    for (int i = 0; i < 64; ++i) {
        for (const std::byte b : bytesOf({0, 0, 0, 0, 0, 0})) {
            bytes.push_back(b);
        }
    }
    const auto info = parseCampaignInfo(bytes);
    REQUIRE(info.has_value());
    CHECK(info->missions.size() == 64);
}

TEST_CASE("info.cmp refuses an id that is not three ASCII letters or digits", "[data][campaign]") {
    // The id becomes a file and folder name: no separators, drive letters, dots, NUL, wrong length.
    const std::vector<std::string> bad = {"../", "a/b", "a\\b", "C:x", std::string("a\0b", 3), "..\\", "TS",
                                          " TK", "TSK1", "T.K", "T\xC9K"};
    for (const std::string& id : bad) {
        std::vector<std::byte> bytes = bytesOf({static_cast<int>(id.size()), 0});
        for (const char c : id) {
            bytes.push_back(static_cast<std::byte>(c));
        }
        for (const std::byte b : bytesOf({0})) {
            bytes.push_back(b);
        }
        CAPTURE(id);
        CHECK_FALSE(parseCampaignInfo(bytes).has_value());
        CHECK_FALSE(isValidCampaignId(id));
    }
    // A long traversal id with a matching length field.
    const std::string traversal = "..\\..\\..\\Users\\x\\Documents\\notes";
    std::vector<std::byte> bytes = bytesOf({static_cast<int>(traversal.size()), 0});
    for (const char c : traversal) {
        bytes.push_back(static_cast<std::byte>(c));
    }
    bytes.push_back(std::byte{0});
    CHECK_FALSE(parseCampaignInfo(bytes).has_value());
    CHECK(isValidCampaignId("TSK"));
    CHECK(isValidCampaignId("a1Z"));
    CHECK(campaignProgressPath("saves", "../x").empty());
    CHECK(campaignProgressPath("saves", "TSK") == std::filesystem::path("saves") / "Campaigns" / "TSK.txt");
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

    CampaignProgress beyond;
    recordMissionWin(beyond, 12, 10); // a mission the campaign does not have changes nothing
    CHECK(beyond == CampaignProgress{});
    recordMissionWin(beyond, 64, 80);
    CHECK(beyond == CampaignProgress{});
}

TEST_CASE("campaign progress files that are malformed are detected and read as defaults", "[data][campaign]") {
    const auto dir = std::filesystem::temp_directory_path() /
                     ("kr_campaign_malformed_" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    const auto path = dir / "TSK.txt";
    const std::vector<std::string> bad = {
        "",
        "unlocked -1\ncompleted 0\n",
        "unlocked 64\ncompleted 0\n",
        "unlocked 99999999999999999999\ncompleted 0\n",
        "completed 0\nunlocked 1\n",
        "unlocked 3\n",
        "unlocked 3\ncompleted x\n",
        "unlocked 3\ncompleted -1\n",
        "unlocked 3\ncompleted 18446744073709551616\n", // 2^64
        "unlocked 3\ncompleted 12abc\n",
    };
    for (const std::string& text : bad) {
        std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
        CAPTURE(text);
        CHECK_FALSE(loadCampaignProgress(path).has_value());
        CHECK(readCampaignProgress(path) == CampaignProgress{});
    }
    std::ofstream(path, std::ios::binary | std::ios::trunc) << "unlocked 7\ncompleted 18446744073709551615\n";
    const auto good = loadCampaignProgress(path);
    REQUIRE(good.has_value());
    CHECK(good->unlocked == 7);
    CHECK(good->completedMask == 0xFFFFFFFFFFFFFFFFULL);
    CHECK(loadCampaignProgress(dir / "missing.txt") == CampaignProgress{}); // missing is not malformed
    std::filesystem::remove_all(dir);
}

TEST_CASE("campaign progress writer refuses a path that climbs out or is not a .txt", "[data][campaign]") {
    const auto dir = std::filesystem::temp_directory_path() /
                     ("kr_campaign_escape_" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK_FALSE(writeCampaignProgress({}, CampaignProgress{}));
    CHECK_FALSE(writeCampaignProgress(dir / "Campaigns" / ".." / ".." / "escape.txt", CampaignProgress{}));
    CHECK_FALSE(writeCampaignProgress(dir / "Campaigns" / "x.dat", CampaignProgress{}));
    CHECK_FALSE(std::filesystem::exists(dir));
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
