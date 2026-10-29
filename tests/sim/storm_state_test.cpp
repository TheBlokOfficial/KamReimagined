#include "archive_helpers.hpp"

#include <kr/core/state_hasher.hpp>
#include <kr/sim/combat_policy.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/unit.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <variant>

using kr::core::ReadError;
using kr::sim::Direction;
using kr::sim::MemberOrderTask;
using kr::sim::StormAction;
using kr::sim::Unit;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

// ADR-0011 pkt 14: a member's storm run, its pending Storm with the row's delay, its faceAny (S9) and the
// group's Storm order are saved and hashed.
TEST_CASE("Storm state survives a save and is hashed", "[sim][combat][save]") {
    Unit saved;
    saved.action = StormAction{.delayLeft = 5, .stamina = 13, .tilesRun = 4};
    MemberOrderTask order;
    order.pending = kr::sim::PendingOrder::Storm;
    order.stormDelay = 10;
    order.faceAny = true;
    saved.task = order;
    Unit loaded;
    REQUIRE(loadState(saveState(saved), loaded) == ReadError::None);
    CHECK(loaded == saved);
    CHECK(hashOfState(loaded) == hashOfState(saved));
    CHECK(loaded.isBusy());

    Unit other = saved;
    std::get<MemberOrderTask>(other.task).faceAny = false;
    CHECK(hashOfState(other) != hashOfState(saved));

    kr::sim::Group group;
    group.order = kr::sim::GroupOrder::Storm;
    group.orderTileSet = false;
    group.orderFacing = false;
    kr::sim::Group loadedGroup;
    REQUIRE(loadState(saveState(group), loadedGroup) == ReadError::None);
    CHECK(loadedGroup == group);
}

// storm-issues.md pkt 1 (KaM Remake): the row's wait in Walk, the run in Special, the last tile walked.
TEST_CASE("A storm run draws from Special on its running tiles only", "[sim][combat]") {
    using kr::data::UnitAction;
    CHECK(kr::sim::animationOf(StormAction{.delayLeft = 5, .stamina = 12, .tilesRun = 0}) ==
          UnitAction::Walk);
    CHECK(kr::sim::animationOf(StormAction{.delayLeft = 0, .stamina = 12, .tilesRun = 0}) ==
          UnitAction::Special);
    CHECK(kr::sim::animationOf(StormAction{.delayLeft = 0, .stamina = 12, .tilesRun = 11}) ==
          UnitAction::Special);
    CHECK(kr::sim::animationOf(StormAction{.delayLeft = 0, .stamina = 12, .tilesRun = 12}) ==
          UnitAction::Walk);
}

// A load rejects a run without stamina and a pending order past Storm.
TEST_CASE("Storm state load rejects a run without stamina and an unknown pending order",
          "[sim][combat][save]") {
    StormAction run;
    CHECK(loadState(saveState(StormAction{.delayLeft = 0, .stamina = 1, .tilesRun = 0}), run) ==
          ReadError::None);
    CHECK(loadState(saveState(StormAction{.delayLeft = 0, .stamina = 0, .tilesRun = 0}), run) ==
          ReadError::InvalidValue);

    MemberOrderTask task;
    task.pending = kr::sim::PendingOrder::Storm;
    auto unknown = saveState(task);
    REQUIRE(loadState(unknown, task) == ReadError::None);
    unknown.front() = std::byte{5}; // pending, the record's first byte, past Storm
    CHECK(loadState(unknown, task) == ReadError::InvalidValue);
}

// combat.md E15 C10a, S9: a member's archer whose order names no facing (faceAny, after an attack or a
// storm) searches while it faces away from faceDir; with a facing it searches only along it.
TEST_CASE("An archer with faceAny searches whichever way it faces", "[sim][combat]") {
    Unit archer;
    archer.direction = Direction::E;
    archer.action = kr::sim::StayAction{.ticksLeft = 0, .locked = false};
    MemberOrderTask order;
    order.faceDir = Direction::N;
    order.faceAny = true;
    archer.task = order;
    CHECK(kr::sim::rangedMaySearch(archer));

    std::get<MemberOrderTask>(archer.task).faceAny = false;
    CHECK_FALSE(kr::sim::rangedMaySearch(archer));
    archer.direction = Direction::N;
    CHECK(kr::sim::rangedMaySearch(archer));
}
