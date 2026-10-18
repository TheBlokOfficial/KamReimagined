#include <kr/game/application.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>
#include <vector>

using kr::game::parseCommandLine;

namespace {

kr::game::CommandLineResult parse(std::vector<std::string_view> args) {
    return parseCommandLine(args);
}

} // namespace

TEST_CASE("parseCommandLine accepts no arguments", "[game][cli]") {
    const auto result = parse({});
    CHECK(result.ok());
    CHECK_FALSE(result.options.maxFrames.has_value());
}

TEST_CASE("parseCommandLine reads --frames N", "[game][cli]") {
    const auto result = parse({"--frames", "120"});
    REQUIRE(result.ok());
    REQUIRE(result.options.maxFrames.has_value());
    CHECK(*result.options.maxFrames == 120);
}

TEST_CASE("parseCommandLine rejects bad input", "[game][cli]") {
    CHECK_FALSE(parse({"--frames"}).ok());
    CHECK_FALSE(parse({"--frames", "0"}).ok());
    CHECK_FALSE(parse({"--frames", "-3"}).ok());
    CHECK_FALSE(parse({"--frames", "12x"}).ok());
    CHECK_FALSE(parse({"--frames", ""}).ok());
    CHECK_FALSE(parse({"--fullscreen"}).ok());
}
