#include <kr/core/version.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("engine name is exposed", "[core][version]") {
    REQUIRE(kr::core::engineName() == "KaM Reimagined");
}

TEST_CASE("engine version is set", "[core][version]") {
    const kr::core::Version version = kr::core::engineVersion();

    REQUIRE(version.major >= 0);
    REQUIRE(version.minor >= 0);
    REQUIRE(version.patch >= 0);
    REQUIRE((version.major + version.minor + version.patch) > 0);
}
