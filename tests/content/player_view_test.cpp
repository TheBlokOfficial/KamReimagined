#include "scenario_support.hpp"

#include <kr/sim/group.hpp>
#include <kr/sim/player_view.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <variant>
#include <vector>

using namespace kr;
using namespace kr::content::testing;

namespace {

    sim::EntityId<sim::Unit> leaderOf(const content::Scenario& scenario, const char* id) {
        const auto group = std::get<sim::EntityId<sim::Group>>(scenario.ids.find(id)->second);
        return scenario.world.groups().get(group)->members[0];
    }

}

// ADR-0030 "Fog": PlayerView's knowledge is the fog gate of the attack-unit order, and its enemy enumeration
// leaves out what the hand does not know and the hands it sees as allies.
TEST_CASE("PlayerView knows only enemy units in sight and lists no ally as an enemy", "[ai][fog]") {
    content::Scenario scenario = loadTestScenario("player_view_fog");
    content::ScenarioRun run(scenario);
    runToTick(run, scenario, 1);

    const sim::PlayerView view(scenario.world, 0);
    const auto own = leaderOf(scenario, "own");
    const auto near = leaderOf(scenario, "near");
    const auto far = leaderOf(scenario, "far");
    const auto ally = leaderOf(scenario, "ally");

    CHECK(view.knowsUnit(near));
    CHECK_FALSE(view.knowsUnit(far));
    CHECK(view.isEnemy(1));
    CHECK(view.isEnemy(2));
    CHECK(view.isAlly(3));
    CHECK_FALSE(view.isEnemy(3));
    CHECK(view.isAlly(0));
    CHECK_FALSE(view.isAlly(sim::kNatureOwner));

    std::vector<sim::EntityId<sim::Unit>> enemies;
    view.forEachKnownEnemyUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit&) { enemies.push_back(id); });
    CHECK(enemies == std::vector{near});

    std::vector<sim::EntityId<sim::Unit>> mine;
    view.forEachOwnUnit([&](sim::EntityId<sim::Unit> id, const sim::Unit&) { mine.push_back(id); });
    CHECK(mine == std::vector{own});
    CHECK(view.knowsUnit(ally)); // known, yet not listed above
}
