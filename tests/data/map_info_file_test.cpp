#include <kr/data/map_info_file.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::data::parseMapInfo;

TEST_CASE("parseMapInfo reads literal descriptions, author and version", "[data][map-info]") {
    const auto info = parseMapInfo("SmallDesc\r\nA mission|by Hellracer\r\n\r\nbigdesc\r\nLong text\r\n\r\n"
                                   "Author\r\nStrangelove\r\n\r\nVersion\r\n0.8.1 (23.09.2021)\r\n");
    CHECK(info.smallDesc == "A mission|by Hellracer");
    CHECK(info.bigDesc == "Long text");
    CHECK(info.author == "Strangelove");
    CHECK(info.version == "0.8.1 (23.09.2021)");
    CHECK(info.smallDescLibx == -1);
    CHECK_FALSE(info.playableAsSp);
}

TEST_CASE("parseMapInfo reads LIBX ids and valueless flags; the later description form wins",
          "[data][map-info]") {
    const auto info = parseMapInfo("SmallDesc\nliteral\n\nSmallDescLIBX\n10\n\nBigDescLIBX\n11\n\n"
                                   "PlayableAsSP\n\nBlockPeacetime\n\nSetSpecial\n\nSetCoop\n");
    CHECK(info.smallDescLibx == 10);
    CHECK(info.smallDesc.empty());
    CHECK(info.bigDescLibx == 11);
    CHECK(info.playableAsSp);
    CHECK(info.special);
    CHECK(info.coop);
    CHECK(info.blockTeamSelection); // SetCoop implies it
    CHECK(info.blockFullMapPreview);
}

TEST_CASE("parseMapInfo reads BlockFullMapPreview on its own", "[data][map-info]") {
    const auto info = parseMapInfo("BlockFullMapPreview\r\n");
    CHECK(info.blockFullMapPreview);
    CHECK_FALSE(info.coop);
    CHECK_FALSE(info.blockTeamSelection);
}

TEST_CASE("parseMapInfo reads BlockTeamSelection on its own", "[data][map-info]") {
    const auto info = parseMapInfo("BlockTeamSelection\r\n");
    CHECK(info.blockTeamSelection);
    CHECK_FALSE(info.coop);
}

TEST_CASE("parseMapInfo of an empty file is empty", "[data][map-info]") {
    const auto info = parseMapInfo("");
    CHECK(info.smallDesc.empty());
    CHECK(info.bigDescLibx == -1);
}
