#include <kr/game/application.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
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

TEST_CASE("parseCommandLine defaults the seed and the KaM directory", "[game][cli]") {
    const auto result = parse({});
    CHECK(result.options.seed == kr::game::kDefaultMapSeed);
    CHECK(result.options.kamDir.empty());
}

TEST_CASE("parseCommandLine reads --seed N and --kam-dir path", "[game][cli]") {
    const auto result = parse({"--seed", "0", "--kam-dir", "D:\\Games\\KaM Remake", "--frames", "3"});
    REQUIRE(result.ok());
    CHECK(result.options.seed == 0);
    CHECK(result.options.kamDir == std::filesystem::path("D:\\Games\\KaM Remake"));
    CHECK(*result.options.maxFrames == 3);
    CHECK(parse({"--seed", "18446744073709551615"}).options.seed == 18446744073709551615ULL);
}

TEST_CASE("parseCommandLine rejects bad --seed and --kam-dir", "[game][cli]") {
    CHECK_FALSE(parse({"--seed"}).ok());
    CHECK_FALSE(parse({"--seed", "-1"}).ok());
    CHECK_FALSE(parse({"--seed", "1e3"}).ok());
    CHECK_FALSE(parse({"--seed", "18446744073709551616"}).ok());
    CHECK_FALSE(parse({"--kam-dir"}).ok());
    CHECK_FALSE(parse({"--kam-dir", ""}).ok());
}

TEST_CASE("parseCommandLine rejects bad input", "[game][cli]") {
    CHECK_FALSE(parse({"--frames"}).ok());
    CHECK_FALSE(parse({"--frames", "0"}).ok());
    CHECK_FALSE(parse({"--frames", "-3"}).ok());
    CHECK_FALSE(parse({"--frames", "12x"}).ok());
    CHECK_FALSE(parse({"--frames", ""}).ok());
    CHECK_FALSE(parse({"--fullscreen"}).ok());
}
