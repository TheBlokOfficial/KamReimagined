#include <kr/data/unit_types.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

// economy-g4-people.md T1: the shown thought is a read of the task thought and the condition.

using kr::sim::Unit;
using kr::sim::UnitThought;

namespace {

    kr::data::UnitRules rules() {
        kr::data::UnitRules out;
        out.maxCondition = 2700;
        out.hungryBelow = 360;
        out.deathThoughtAtMost = 120;
        return out;
    }

    UnitThought shown(std::int32_t condition, UnitThought thought = UnitThought::None) {
        Unit unit;
        unit.owner = 0;
        unit.condition = condition;
        unit.thought = thought;
        return kr::sim::shownThought(unit, rules());
    }

}

TEST_CASE("shownThought shows hunger below 360 and death at 120 or less", "[sim][thought]") {
    CHECK(shown(360) == UnitThought::None);
    CHECK(shown(359) == UnitThought::Eat);
    CHECK(shown(360, UnitThought::Quest) == UnitThought::Quest);
    CHECK(shown(359, UnitThought::Quest) == UnitThought::Eat);
    CHECK(shown(121) == UnitThought::Eat);
    CHECK(shown(120) == UnitThought::Death);
    CHECK(shown(0, UnitThought::Home) == UnitThought::Death);
}

TEST_CASE("shownThought keeps the walk home over hunger", "[sim][thought]") {
    CHECK(shown(359, UnitThought::Home) == UnitThought::Home);
    CHECK(shown(2700, UnitThought::Home) == UnitThought::Home);
}

TEST_CASE("shownThought shows nothing while dying or for an animal", "[sim][thought]") {
    Unit dying;
    dying.owner = 0;
    dying.condition = 100;
    dying.thought = UnitThought::Home;
    dying.task = kr::sim::DieTask{};
    CHECK(kr::sim::shownThought(dying, rules()) == UnitThought::None);

    Unit animal;
    animal.owner = kr::sim::kNatureOwner;
    CHECK(kr::sim::shownThought(animal, rules()) == UnitThought::None);
}
