#include <kr/data/ai_tactics.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::data::parseAiTactics;

// ADR-0030 S2c: the leash is 8 tiles beyond each defence position's own radius (s2-map open decision 1).
TEST_CASE("ai/tactics.json holds the leash beyond the position radius", "[data][ai]") {
    const auto read = kr::data::readAiTactics(KR_AI_ASSETS_DIR "/tactics.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    CHECK(read.tactics.leashBeyondRadius == 8);
}

TEST_CASE("AI tactics refuse a missing, mistyped or unknown key", "[data][ai]") {
    const auto valid = parseAiTactics(R"({"comment": "x", "leashBeyondRadius": 5})");
    REQUIRE(valid.ok());
    CHECK(valid.tactics.leashBeyondRadius == 5);

    CHECK_FALSE(parseAiTactics(R"({"comment": "x"})").ok());
    CHECK_FALSE(parseAiTactics(R"({"leashBeyondRadius": "8"})").ok());
    CHECK_FALSE(parseAiTactics(R"({"leashBeyondRadius": -1})").ok());
    CHECK_FALSE(parseAiTactics(R"({"leashBeyondRadius": 256})").ok());
    CHECK_FALSE(parseAiTactics(R"({"leashBeyondRadius": 8, "leashRadius": 8})").ok());
    CHECK_FALSE(parseAiTactics("[8]").ok());
}
