#include <kr/data/terrain_base_tiles.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

using Catch::Matchers::ContainsSubstring;
using kr::data::parseTerrainBaseTiles;

TEST_CASE("parseTerrainBaseTiles reads kinds, comments and blank lines", "[data][terrain]") {
    const auto result = parseTerrainBaseTiles("# header comment\n"
                                              "\n"
                                              "1  0  1   # Grass\r\n"
                                              "0\t5\t0\n"
                                              "   # indented comment\n"
                                              "2 192 -4");
    REQUIRE(result.ok());
    REQUIRE(result.kinds.size() == 3);
    CHECK(result.kinds[0].tileId == 5);
    CHECK(result.kinds[0].order == 0);
    CHECK(result.kinds[1].tileId == 0);
    CHECK(result.kinds[1].order == 1);
    CHECK(result.kinds[2].tileId == 192);
    CHECK(result.kinds[2].order == -4);
}

TEST_CASE("parseTerrainBaseTiles reports the line of the first error", "[data][terrain]") {
    CHECK_THAT(parseTerrainBaseTiles("0 0 0\n1 0\n").error,
               ContainsSubstring("line 2") && ContainsSubstring("order"));
    CHECK_THAT(parseTerrainBaseTiles("0 x 0\n").error,
               ContainsSubstring("line 1") && ContainsSubstring("'x'"));
    CHECK_THAT(parseTerrainBaseTiles("0 0 0 7\n").error, ContainsSubstring("unexpected text '7'"));
    CHECK_THAT(parseTerrainBaseTiles("0 0 0\n0 1 1\n").error,
               ContainsSubstring("line 2") && ContainsSubstring("already defined on line 1"));
    CHECK_THAT(parseTerrainBaseTiles("256 0 0\n").error, ContainsSubstring("kind number 256"));
    CHECK_THAT(parseTerrainBaseTiles("0 65536 0\n").error, ContainsSubstring("base tile id 65536"));
    CHECK_THAT(parseTerrainBaseTiles("0 0 40000\n").error, ContainsSubstring("order 40000"));
    CHECK_THAT(parseTerrainBaseTiles("0 0 1.5\n").error, ContainsSubstring("not an integer"));
}

TEST_CASE("parseTerrainBaseTiles rejects gaps and empty input", "[data][terrain]") {
    const auto gap = parseTerrainBaseTiles("0 0 0\n2 0 2\n");
    CHECK_FALSE(gap.ok());
    CHECK(gap.kinds.empty());
    CHECK_THAT(gap.error, ContainsSubstring("kind 1 is missing"));
    CHECK_FALSE(parseTerrainBaseTiles("").ok());
    CHECK_FALSE(parseTerrainBaseTiles("# only a comment\n").ok());
}

TEST_CASE("readTerrainBaseTiles reports a missing file", "[data][terrain]") {
    const auto result = kr::data::readTerrainBaseTiles("this/file/does/not/exist.txt");
    CHECK_FALSE(result.ok());
    CHECK_THAT(result.error, ContainsSubstring("cannot read"));
}
