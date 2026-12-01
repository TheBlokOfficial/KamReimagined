#include "transition.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace kr::game;

// ADR-0025 "Restart": a restarted menu match draws a fresh seed, so the request leaves it at 0.
TEST_CASE("Restart of a menu match resets the seed and keeps the rest", "[game][transition]") {
    kr::content::MatchRequest request;
    request.mapPath = "Maps/Test/Test.map";
    request.seed = 12345;
    request.hand = 2;
    const Transition transition = Transition::restart(request);
    REQUIRE(transition.kind == Transition::Kind::Restart);
    REQUIRE(transition.request.has_value());
    CHECK(transition.request->seed == 0);
    CHECK(transition.request->mapPath == request.mapPath);
    CHECK(transition.request->hand == request.hand);
}

TEST_CASE("Restart of a loaded match carries the save path and no request", "[game][transition]") {
    const Transition transition = Transition::restart(std::filesystem::path("Saves/a.sav"));
    CHECK(transition.kind == Transition::Kind::Restart);
    CHECK_FALSE(transition.request.has_value());
    CHECK(transition.path == std::filesystem::path("Saves/a.sav"));
}
