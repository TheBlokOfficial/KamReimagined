#include <kr/data/unit_voices.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::data::parseUnitVoices;

namespace {
    // A valid table; `citizens` replaces the citizens object.
    std::string
    voicesJson(const std::string& folders = R"({"militia": "militia", "scout": "cavalry"})",
               const std::string& citizens = R"({"serf": {"voice": "militia", "select": 3, "death": 1}})") {
        return R"({"folders": )" + folders + R"(, "backups": {"scout": "militia"}, "citizens": )" + citizens +
               "}";
    }
}

TEST_CASE("a unit voice table reads folders, backups and citizen voices", "[data][audio]") {
    const auto result = parseUnitVoices(voicesJson());
    REQUIRE(result.ok());
    CHECK(result.table.folders.at("scout") == "cavalry");
    CHECK(result.table.backups.at("scout") == "militia");
    CHECK(result.table.citizens.at("serf").voice == "militia");
    CHECK(result.table.citizens.at("serf").select == 3);
    CHECK(result.table.citizens.at("serf").death == 1);
}

TEST_CASE("a unit voice table rejects bad entries", "[data][audio]") {
    SECTION("an unknown member") {
        CHECK_FALSE(parseUnitVoices(R"({"folders": {}, "backups": {}, "citizens": {}, "extra": 1})").ok());
    }
    SECTION("a duplicate folder key") {
        const auto result = parseUnitVoices(voicesJson(R"({"militia": "a", "militia": "b"})"));
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find("duplicate") != std::string::npos);
    }
    SECTION("a citizen without a voice") {
        CHECK_FALSE(
            parseUnitVoices(voicesJson(R"({"militia": "militia"})", R"({"serf": {"select": 3, "death": 1}})"))
                .ok());
    }
    SECTION("a citizen borrowing a voice that has no folder") {
        CHECK_FALSE(parseUnitVoices(voicesJson(R"({"militia": "militia"})",
                                               R"({"serf": {"voice": "scout", "select": 0, "death": 0}})"))
                        .ok());
    }
    SECTION("a variant that is not a byte") {
        CHECK_FALSE(
            parseUnitVoices(voicesJson(R"({"militia": "militia"})",
                                       R"({"serf": {"voice": "militia", "select": 300, "death": 0}})"))
                .ok());
    }
}

TEST_CASE("voices.json reads", "[data][audio]") {
    const auto result = kr::data::readUnitVoices(KR_SOUND_ASSETS_DIR "/voices.json");
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.table.folders.size() == 14);
    CHECK(result.table.citizens.size() == 14);
}
