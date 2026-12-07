// Audit AU 1a/1b: fog memories and the group hunger timer across a save and load, on real scenarios.
#include "scenario_support.hpp"

#include <kr/content/scenario.hpp>
#include <kr/core/archive.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world_event.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace {

    using kr::content::Scenario;
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::loadTestScenario;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;

    enum class Memory { House, Tile, Vertex };

    bool hasMemory(const kr::sim::World& world, Memory kind) {
        for (std::uint8_t hand = 0; hand < kr::sim::kMaxPlayers; ++hand) {
            const auto& fog = world.fog();
            const bool found = kind == Memory::House    ? !fog.seenHouses(hand).empty()
                               : kind == Memory::Tile   ? !fog.seenTiles(hand).empty()
                                                        : !fog.seenVertices(hand).empty();
            if (found) {
                return true;
            }
        }
        return false;
    }

    // Runs `name` until a hand holds a `kind` memory, saves there, loads into a fresh scenario and runs both
    // on past the last order: equal state hash at every tick and equal bytes at the end.
    void checkMemorySurvivesSave(const std::string& name, Memory kind) {
        Scenario a = loadTestScenario(name);
        REQUIRE(a.world.fog().mode() == kr::sim::FogMode::Dynamic);
        std::uint32_t lastOrder = 0;
        for (const auto& order : a.orders) {
            lastOrder = std::max(lastOrder, order.tick);
        }
        const std::uint32_t end = lastOrder + 1500;
        ScenarioRun runA(a);
        runA.start();
        while (!hasMemory(a.world, kind) && a.world.tickCount() < end) {
            runA.advance(1);
        }
        REQUIRE(hasMemory(a.world, kind));
        REQUIRE(a.world.tickCount() < lastOrder); // the changes that matter are still to come
        const std::uint32_t savedAt = a.world.tickCount();
        const auto bytes = saveToMemory(a.world);
        const std::uint64_t savedHash = stateHash(a.world);

        Scenario b = loadTestScenario(name);
        loadFromMemory(bytes, b);
        REQUIRE(b.world.tickCount() == savedAt);
        CHECK(stateHash(b.world) == savedHash);
        CHECK(b.world.fog().viewersMatchSources(b.world.houseTypes()));
        CHECK(hasMemory(b.world, kind));
        ScenarioRun runB(b); // no start(): the save holds the state of the tick
        for (std::uint32_t tick = savedAt; tick < end; ++tick) {
            runA.advance(1);
            runB.advance(1);
            INFO(name << " tick " << a.world.tickCount());
            REQUIRE(stateHash(b.world) == stateHash(a.world));
        }
        CHECK(stateHash(a.world) != savedHash);
        CHECK(saveToMemory(b.world) == saveToMemory(a.world));
    }

}

TEST_CASE("A remembered house survives a save and load and is erased alike", "[game][scenario][fog][save]") {
    checkMemorySurvivesSave("fog_dynamic_seen_house", Memory::House);
}

TEST_CASE("A remembered tile survives a save and load and is dropped alike", "[game][scenario][fog][save]") {
    checkMemorySurvivesSave("fog_dynamic_seen_tile", Memory::Tile);
}

TEST_CASE("A remembered field stage survives a save and load", "[game][scenario][fog][save]") {
    checkMemorySurvivesSave("fog_dynamic_seen_field", Memory::Tile);
}

TEST_CASE("A remembered vertex height survives a save and load", "[game][scenario][fog][save]") {
    checkMemorySurvivesSave("fog_dynamic_seen_height", Memory::Vertex);
}

// The plan placed on remembered ground is removed on the tick the road comes into view, also after a load.
TEST_CASE("The plan recheck after a load removes the plan on the same tick", "[game][scenario][fog][save]") {
    checkMemorySurvivesSave("fog_dynamic_plan_recheck", Memory::Tile);
}

namespace {

    std::vector<std::byte> saveGroup(const kr::sim::Group& group) {
        kr::core::BinaryWriter writer;
        kr::core::SaveArchive archive(writer);
        kr::sim::Group::visit(archive, group);
        return writer.takeBuffer();
    }

    const kr::sim::Group* hungryGroup(const kr::sim::World& world) {
        const kr::sim::Group* found = nullptr;
        world.groups().forEach([&](auto, const kr::sim::Group& group) {
            if (group.owner == 0) {
                found = &group;
            }
        });
        return found;
    }

    std::vector<std::uint32_t> hungryTicks(kr::sim::World& world, ScenarioRun& run, std::uint32_t end) {
        std::vector<std::uint32_t> ticks;
        while (world.tickCount() < end) {
            run.advance(1);
            for (const auto& event : world.lastEvents()) {
                if (std::holds_alternative<kr::sim::TroopHungry>(event)) {
                    ticks.push_back(world.tickCount());
                }
            }
        }
        return ticks;
    }

}

// Audit AU 1b, missing tests 3 and 4 (finding 2): checkHunger's timer is saved, hashed and range-checked.
TEST_CASE("A group's hunger timer survives a save mid-countdown and a load rejects one past the repeat",
          "[game][scenario][save]") {
    Scenario a = loadTestScenario("troop_hungry_repeats");
    ScenarioRun runA(a);
    runA.start();
    runA.advance(11); // the first message went at tick 10: the timer holds the repeat
    const kr::sim::Group* group = hungryGroup(a.world);
    REQUIRE(group != nullptr);
    const std::uint16_t repeat = group->hungerTimer;
    REQUIRE(repeat > 0);

    SECTION("the save at the repeat itself loads") {
        Scenario b = loadTestScenario("troop_hungry_repeats");
        loadFromMemory(saveToMemory(a.world), b);
        REQUIRE(hungryGroup(b.world) != nullptr);
        CHECK(hungryGroup(b.world)->hungerTimer == repeat);
    }
    SECTION("past the repeat is rejected") {
        auto bytes = saveToMemory(a.world);
        const auto record = saveGroup(*group);
        kr::sim::Group broken = *group;
        broken.hungerTimer = static_cast<std::uint16_t>(repeat + 1);
        const auto patch = saveGroup(broken);
        REQUIRE(patch.size() == record.size());
        const auto at = std::ranges::search(bytes, record);
        REQUIRE(at.begin() != bytes.end());
        std::ranges::copy(patch, at.begin());
        Scenario b = loadTestScenario("troop_hungry_repeats");
        CHECK(kr::sim::loadWorld(bytes, b.world) == kr::core::ReadError::InvalidValue);
    }
    SECTION("a save mid-countdown fires the next message on the same tick") {
        runA.advance(1100);
        const std::uint16_t timer = hungryGroup(a.world)->hungerTimer;
        REQUIRE(timer > 0);
        REQUIRE(timer < repeat);
        Scenario b = loadTestScenario("troop_hungry_repeats");
        loadFromMemory(saveToMemory(a.world), b);
        CHECK(hungryGroup(b.world)->hungerTimer == timer);
        CHECK(stateHash(b.world) == stateHash(a.world));
        ScenarioRun runB(b);
        const auto fromA = hungryTicks(a.world, runA, 2600);
        const auto fromB = hungryTicks(b.world, runB, 2600);
        CHECK(fromA == fromB);
        CHECK(fromA.size() == 1);
        CHECK(stateHash(b.world) == stateHash(a.world));
    }
}
