#include <kr/ai/classic_controller.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/player_view.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

using namespace kr;

// A save restores who plays an AI hand from the kind and setup bytes alone (ADR-0030 "State").
TEST_CASE("The AI factory makes a ClassicController again from its saved setup", "[ai][save]") {
    data::AiSetup setup;
    setup.startX = 12;
    setup.defence.push_back({.x = 5,
                             .y = 9,
                             .direction = 2,
                             .groupType = data::UnitGroupType::AntiHorse,
                             .radius = 1,
                             .backLine = true});
    const data::AiTactics tactics{.leashBeyondRadius = 8};
    const ai::ClassicController original(setup, tactics);
    const std::vector<std::byte> setupBytes = original.saveSetup();
    const std::vector<std::byte> stateBytes = original.saveState();

    const std::unique_ptr<ai::Controller> restored =
        ai::restoreController(ai::classicControllerFactory(tactics), original.kind(), original.setupVersion(),
                              setupBytes, original.kind(), original.stateVersion(), stateBytes);
    REQUIRE(restored);
    CHECK(restored->kind() == ai::kClassicControllerKind);
    CHECK(static_cast<const ai::ClassicController&>(*restored).setup() == setup);
    CHECK(static_cast<const ai::ClassicController&>(*restored).tactics() == tactics);

    CHECK_FALSE(
        ai::makeController(ai::kClassicControllerKind + 1, original.setupVersion(), setupBytes, tactics));
    CHECK_FALSE(
        ai::makeController(ai::kClassicControllerKind, original.setupVersion() + 1, setupBytes, tactics));
}

namespace {

    // Two melee positions and two attacks: a once-attack due at tick 0, a repeating one due much later.
    data::AiSetup twoPositionsTwoAttacks() {
        data::AiSetup setup;
        setup.defence.push_back({.x = 5, .y = 9, .groupType = data::UnitGroupType::Melee, .radius = 3});
        setup.defence.push_back({.x = 8, .y = 9, .groupType = data::UnitGroupType::Melee, .radius = 3});
        setup.attacks.push_back({.type = data::AiAttackType::Once, .counter = 0, .total = 1});
        setup.attacks.push_back({.type = data::AiAttackType::Repeating, .counter = 100000, .total = 1});
        return setup;
    }

    // The first position held by group slot 3, generation 1, the second one empty; the fired flags only
    // when given (version 4).
    std::vector<std::byte> stateBytes(std::uint8_t firstFlag, std::uint8_t secondFlag,
                                      std::vector<std::uint8_t> fired) {
        core::BinaryWriter writer;
        writer.writeU32(2);
        writer.writeU32(3);
        writer.writeU32(1);
        writer.writeU32(0);
        writer.writeU32(0);
        writer.writeU8(firstFlag);
        writer.writeU8(secondFlag);
        for (const std::uint8_t flag : fired) {
            writer.writeU8(flag);
        }
        return writer.takeBuffer();
    }

}

// ADR-0030 S2c, S3b: the reservation of a responding position and the fired attacks survive a save; a
// version 3 state is read with no attack fired, an older one is refused.
TEST_CASE("The classic controller state keeps each position's holder, responding and fired flag",
          "[ai][save]") {
    const data::AiSetup setup = twoPositionsTwoAttacks();
    const std::vector<std::byte> saved = stateBytes(1, 0, {0, 1});

    ai::ClassicController controller(setup, data::AiTactics{.leashBeyondRadius = 8});
    CHECK(controller.stateVersion() == 4);
    REQUIRE(controller.restoreState(4, saved));
    CHECK(controller.positionGroups()[0] == sim::EntityId<sim::Group>{.slot = 3, .generation = 1});
    CHECK(controller.attacksFired() == std::vector<bool>{false, true});
    CHECK(controller.saveState() == saved);

    ai::ClassicController older(setup, data::AiTactics{.leashBeyondRadius = 8});
    REQUIRE(older.restoreState(3, stateBytes(1, 0, {})));
    CHECK(older.positionGroups()[0] == sim::EntityId<sim::Group>{.slot = 3, .generation = 1});
    CHECK(older.attacksFired() == std::vector<bool>{false, false});
    CHECK(older.saveState() == stateBytes(1, 0, {0, 0}));

    ai::ClassicController fresh(setup, data::AiTactics{.leashBeyondRadius = 8});
    CHECK_FALSE(fresh.restoreState(2, stateBytes(1, 0, {})));
    CHECK_FALSE(fresh.restoreState(3, saved));                    // fired flags in a version 3 state
    CHECK_FALSE(fresh.restoreState(4, stateBytes(1, 0, {})));     // fired flags missing
    CHECK_FALSE(fresh.restoreState(4, stateBytes(2, 0, {0, 0}))); // not a flag
    CHECK_FALSE(fresh.restoreState(4, stateBytes(0, 0, {2, 0}))); // not a flag
    CHECK_FALSE(fresh.restoreState(4, stateBytes(1, 1, {0, 0}))); // an empty position responding
    CHECK(fresh.positionGroups()[0].empty());
}

// ADR-0030 "State": a controller that starts on a match already running (no state, or a version 3 one) takes
// the once-attacks already due as fired, so a loaded match does not launch them again at once; one started
// at tick 0 keeps them for the attack pass, and an attack not yet due stays open.
TEST_CASE("A classic controller started after tick 0 takes the due once-attacks as fired", "[ai][save]") {
    sim::World world(sim::Terrain(8, 8), 1);
    std::vector<sim::IssuedCommand> queued;
    ai::CommandSink sink(1, [&](const sim::IssuedCommand& issued) { queued.push_back(issued); });

    ai::ClassicController atStart(twoPositionsTwoAttacks(), data::AiTactics{});
    atStart.update(sim::PlayerView(world, 1), sink);
    CHECK(atStart.attacksFired() == std::vector<bool>{false, false}); // no group: nothing to launch

    world.tick();
    world.tick();
    REQUIRE(world.tickCount() == 2);
    ai::ClassicController fresh(twoPositionsTwoAttacks(), data::AiTactics{});
    fresh.update(sim::PlayerView(world, 1), sink);
    CHECK(fresh.attacksFired() == std::vector<bool>{true, false});

    ai::ClassicController older(twoPositionsTwoAttacks(), data::AiTactics{});
    REQUIRE(older.restoreState(3, stateBytes(0, 0, {})));
    older.update(sim::PlayerView(world, 1), sink);
    CHECK(older.attacksFired() == std::vector<bool>{true, false});

    ai::ClassicController loaded(twoPositionsTwoAttacks(), data::AiTactics{});
    REQUIRE(loaded.restoreState(4, stateBytes(0, 0, {0, 0})));
    loaded.update(sim::PlayerView(world, 1), sink);
    CHECK(loaded.attacksFired() == std::vector<bool>{false, false});
    CHECK(queued.empty());
}

// ADR-0030 "Distances": long axis plus 0.41 times the short one, against radius x 100.
TEST_CASE("A defence radius uses the diagonal metric with the boundary inside", "[ai]") {
    const data::AiDefencePosition position{.x = 10, .y = 10, .radius = 10};
    CHECK(ai::isWithinDefenceRadius(position, {20, 10}));       // 1000
    CHECK_FALSE(ai::isWithinDefenceRadius(position, {21, 10})); // 1100
    CHECK(ai::isWithinDefenceRadius(position, {17, 3}));        // 700 + 287
    CHECK_FALSE(ai::isWithinDefenceRadius(position, {18, 2}));  // 800 + 328, though Chebyshev 8
}

TEST_CASE("The classic AI cycle runs every 27 ticks, staggered by hand", "[ai]") {
    CHECK(ai::isClassicCycleTick(0, 0));
    CHECK(ai::isClassicCycleTick(27, 0));
    CHECK_FALSE(ai::isClassicCycleTick(1, 0));
    CHECK(ai::isClassicCycleTick(25, 2));
    CHECK_FALSE(ai::isClassicCycleTick(27, 2));
}
