#include "viewpoint.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace kr;

TEST_CASE("canCommand: input is off for a spectator and for a defeated multiplayer player",
          "[game][viewpoint]") {
    const game::Viewpoint player = game::Viewpoint::of(2);
    CHECK(game::canCommand(player, sim::HandOutcome::Playing, false));
    CHECK(game::canCommand(player, sim::HandOutcome::Playing, true));
    CHECK(game::canCommand(player, sim::HandOutcome::Won, true));
    CHECK(game::canCommand(player, sim::HandOutcome::Lost, false)); // solo: Continue keeps the input
    CHECK_FALSE(game::canCommand(player, sim::HandOutcome::Lost, true));
    CHECK_FALSE(game::canCommand(game::Viewpoint::spectator(), sim::HandOutcome::Playing, false));
    CHECK_FALSE(game::canCommand(game::Viewpoint::spectator(), sim::HandOutcome::Playing, true));
}
