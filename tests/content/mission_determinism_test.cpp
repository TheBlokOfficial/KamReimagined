// A long determinism run on a real campaign mission: the mission's economy and units do real work for
// several in-game minutes, and a mid-run save and load must change nothing. Needs KR_KAM_REMAKE_DIR.
//
// Mission: The Shattered Kingdom, TSK04, hand 0: a storehouse, farms, a mill, a bakery, stables, workers
// and serfs placed by the script, with fields and roads (hand 1 and 2 hold their own towns and groups).
// Without commands the player's hand would mostly idle, so a fixed script of plans and orders is issued at
// fixed ticks through World::enqueue, the path a click takes.
#include "scenario_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::sim::TilePos;

    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint32_t kTicks = 9000;   // 15 in-game minutes at 10 ticks per second
    constexpr std::uint32_t kHashEvery = 50; // a hash every 5 in-game seconds
    constexpr std::uint32_t kSaveAt = kTicks / 2;
    constexpr std::uint32_t kSplitAt = 1500;
    constexpr std::uint32_t kLinkAt = 6000;
    constexpr std::uint8_t kStoreType = 11; // houses.json ids
    constexpr std::uint8_t kFarmType = 8;
    constexpr std::uint8_t kWoodcutterType = 9;
    constexpr std::uint8_t kQuarryType = 14;
    constexpr std::uint8_t kSchoolType = 13;
    constexpr std::uint8_t kPlayerHand = 0;

    struct ScheduledCommand {
        std::uint32_t tick = 0;
        std::uint8_t hand = 0;
        kr::sim::Command command;
    };

    using Hashes = std::map<std::uint32_t, std::uint64_t>;

    fs::path missionPath() {
        return fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" / "TSK04" /
               "TSK04.map";
    }

    kr::sim::World loadMission() {
        const auto* data = kr::content::testing::scenarioData();
        REQUIRE(data != nullptr);
        const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
        std::string note;
        auto result = kr::content::loadMapFile(missionPath(), data->import.transitions, &rules, note);
        INFO(result.error);
        INFO(note);
        REQUIRE(result.ok());
        REQUIRE(note.empty());
        return kr::content::buildWorld(*result.map, data->sim, kSeed);
    }

    // Plans and orders from the initial world only, so every run issues the same script.
    std::vector<ScheduledCommand> makeScript(const kr::sim::World& world) {
        std::vector<ScheduledCommand> script;
        std::vector<TilePos> stores;
        world.houses().forEach([&](auto, const kr::sim::House& house) {
            if (house.owner == kPlayerHand && house.type == kStoreType) {
                stores.push_back(TilePos{house.x, house.y});
            }
        });
        REQUIRE_FALSE(stores.empty());
        const TilePos store = stores.front();
        const auto at = [&](std::int32_t dx, std::int32_t dy) { return TilePos{store.x + dx, store.y + dy}; };
        // Candidate places around the storehouse: a refused plan changes nothing, which is as deterministic
        // as an accepted one; the test reports how many were placed.
        struct Candidate {
            std::uint8_t type;
            std::int32_t dx;
            std::int32_t dy;
        };
        const std::vector<Candidate> candidates{
            {kWoodcutterType, 5, -3}, {kQuarryType, -6, -4}, {kSchoolType, 6, 3},
            {kWoodcutterType, -5, 4}, {kQuarryType, 0, 6},   {kSchoolType, -9, 0},
        };
        std::uint32_t tick = 20;
        for (const Candidate& c : candidates) {
            const TilePos where = at(c.dx, c.dy);
            script.push_back({tick, kPlayerHand, kr::sim::PlaceHousePlan{c.type, where.x, where.y}});
            // A road from the store's door toward the plan, one tile per step along both axes.
            const std::int32_t stepX = c.dx > 0 ? 1 : -1;
            const std::int32_t stepY = c.dy > 0 ? 1 : -1;
            for (std::int32_t x = 0; x != c.dx; x += stepX) {
                script.push_back(
                    {tick + 1, kPlayerHand, kr::sim::AddFieldPlan{kr::sim::PlanKind::Road, at(x, 1)}});
            }
            for (std::int32_t y = 1; y != c.dy + 1; y += stepY) {
                script.push_back(
                    {tick + 2, kPlayerHand, kr::sim::AddFieldPlan{kr::sim::PlanKind::Road, at(c.dx, y)}});
            }
            tick += 400;
        }
        // Every group walks a few tiles and back, on its owner's order.
        std::uint32_t orderTick = 100;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (group.members.empty()) {
                return;
            }
            const kr::sim::Unit& leader = *world.units().get(group.members.front());
            const TilePos out{leader.tile.x + 4, leader.tile.y};
            script.push_back({orderTick, group.owner, kr::sim::OrderGroupWalk{id, out, std::nullopt}});
            script.push_back(
                {orderTick + 600, group.owner, kr::sim::OrderGroupWalk{id, leader.tile, std::nullopt}});
            orderTick += 37;
        });

        // A split and a link between groups of one owner: the split is early (before the save), the link late
        // (after it), so the save holds the split's group and the run after the load makes the link.
        struct GroupInfo {
            kr::sim::EntityId<kr::sim::Group> id;
            std::uint8_t owner;
            std::size_t members;
            kr::sim::UnitType type;
        };
        std::vector<GroupInfo> groups;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (group.members.empty()) {
                return;
            }
            groups.push_back(
                {id, group.owner, group.members.size(), world.units().get(group.members.front())->type});
        });
        for (const GroupInfo& a : groups) {
            if (a.members < 2) {
                continue;
            }
            const auto partner = std::find_if(groups.begin(), groups.end(), [&](const GroupInfo& b) {
                return b.owner == a.owner && b.type == a.type && b.id != a.id;
            });
            if (partner == groups.end()) {
                continue;
            }
            script.push_back({kSplitAt, a.owner, kr::sim::OrderGroupSplit{a.id, false}});
            script.push_back({kSplitAt + 300, a.owner, kr::sim::OrderGroupSplit{a.id, true}});
            script.push_back({kLinkAt, a.owner, kr::sim::OrderGroupLink{partner->id, a.id}});
            break;
        }

        // House and distribution commands on what the hand owns from the start.
        kr::sim::EntityId<kr::sim::House> farmId;
        bool haveFarm = false;
        kr::sim::EntityId<kr::sim::House> storeId;
        world.houses().forEach([&](auto id, const kr::sim::House& house) {
            if (house.owner != kPlayerHand) {
                return;
            }
            if (house.type == kStoreType && storeId.empty()) {
                storeId = id;
            }
            if (house.type == kFarmType && !haveFarm) {
                farmId = id;
                haveFarm = true;
            }
        });
        REQUIRE_FALSE(storeId.empty());
        const auto issue = [&](std::uint32_t when, kr::sim::Command command) {
            script.push_back({when, kPlayerHand, std::move(command)});
        };
        issue(2000, kr::sim::SetHouseAccept{storeId, 1, false, false});
        issue(3000, kr::sim::SetDeliveryMode{storeId, kr::sim::DeliveryMode::Closed});
        issue(3500, kr::sim::SetWareDistribution{0, 0, 1});
        issue(5000, kr::sim::SetHouseAccept{storeId, 1, true, false});
        issue(5500, kr::sim::SetDeliveryMode{storeId, kr::sim::DeliveryMode::Delivery});
        issue(6500, kr::sim::SetWareDistribution{1, 0, 2});
        if (haveFarm) {
            issue(2500, kr::sim::SetClosedForWorker{farmId});
            issue(6200, kr::sim::SetClosedForWorker{farmId});
        }
        // Issued at the save tick itself, so they are still in the queue when the world is saved.
        issue(kSaveAt, kr::sim::SetWareDistribution{0, 1, 3});
        issue(kSaveAt, kr::sim::SetHouseAccept{storeId, 2, false, false});
        issue(kSaveAt, kr::sim::SetDeliveryMode{storeId, kr::sim::DeliveryMode::TakeOut});
        issue(kSaveAt + 600, kr::sim::SetDeliveryMode{storeId, kr::sim::DeliveryMode::Delivery});
        if (!groups.empty()) {
            script.push_back({kSaveAt, groups.front().owner, kr::sim::OrderGroupHalt{groups.front().id}});
        }
        return script;
    }

    // Issues the script's commands due at `tick` (the save tick's go through issueAtSave instead).
    void issueDue(kr::sim::World& world, const std::vector<ScheduledCommand>& script, std::uint32_t tick) {
        for (const ScheduledCommand& item : script) {
            if (item.tick == tick) {
                world.enqueue(item.hand, item.command);
            }
        }
    }

    // Ticks the world to `until`, issuing the script's commands due at each tick and recording the hash after
    // every kHashEvery-th tick. The schedule is by tick, so a run resumed after a load issues the same.
    void runTo(kr::sim::World& world, const std::vector<ScheduledCommand>& script, std::uint32_t until,
               Hashes& hashes) {
        while (world.tickCount() < until) {
            // The save tick's commands are issued by the caller, before the save, so they are still queued.
            if (world.tickCount() != kSaveAt) {
                issueDue(world, script, world.tickCount());
            }
            world.tick();
            if (world.tickCount() % kHashEvery == 0) {
                hashes[world.tickCount()] = kr::content::testing::stateHash(world);
            }
        }
    }

    // First recorded tick at which the two runs differ, or 0.
    std::uint32_t firstDifference(const Hashes& a, const Hashes& b, std::uint32_t from = 0) {
        for (const auto& [tick, hash] : a) {
            if (tick < from) {
                continue;
            }
            const auto other = b.find(tick);
            if (other == b.end() || other->second != hash) {
                return tick;
            }
        }
        return 0;
    }

}

TEST_CASE("a real mission runs alike twice and across a mid-run save and load",
          "[game][determinism][mission][kam][slow]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }

    // Run A.
    kr::sim::World worldA = loadMission();
    const std::vector<ScheduledCommand> script = makeScript(worldA);
    const std::size_t housesAtStart = worldA.houses().size();
    const std::size_t groupsAtStart = worldA.groups().size();
    Hashes hashesA;
    runTo(worldA, script, kSaveAt, hashesA);
    const std::size_t groupsAtSave = worldA.groups().size();
    issueDue(worldA, script, kSaveAt);
    hashesA[kSaveAt] = kr::content::testing::stateHash(worldA); // the queue is part of the hash
    const std::size_t pendingAtSave = worldA.pendingCommands().size();
    REQUIRE(pendingAtSave >= 4);
    const std::vector<std::byte> savedA = kr::content::testing::saveToMemory(worldA);
    runTo(worldA, script, kTicks, hashesA);
    REQUIRE(hashesA.size() == kTicks / kHashEvery);
    // The run did real work: the script's plans became sites or houses and the world did not sit still.
    CHECK(worldA.houses().size() > housesAtStart);
    CHECK(hashesA.at(kSaveAt) != hashesA.at(kHashEvery));
    CHECK(hashesA.at(kTicks) != hashesA.at(kSaveAt));
    // The split made a group before the save and the link took one away after it (ui-gaps.md section 1).
    CHECK(groupsAtSave > groupsAtStart);
    CHECK(worldA.groups().size() < groupsAtSave);
    // A distribution value set by a command stays (economy-g5-market-panel.md R2).
    CHECK(worldA.wareDistribution(kPlayerHand, 1, 0) == 2);

    // Run B: the same mission, seed and commands from the start.
    kr::sim::World worldB = loadMission();
    Hashes hashesB;
    runTo(worldB, script, kSaveAt, hashesB);
    issueDue(worldB, script, kSaveAt);
    hashesB[kSaveAt] = kr::content::testing::stateHash(worldB);
    runTo(worldB, script, kTicks, hashesB);
    INFO("run B: first differing tick " << firstDifference(hashesA, hashesB));
    CHECK(hashesB == hashesA);

    // Run C: A's world at the half, saved, loaded into a fresh world, saved again, then run on.
    kr::sim::World worldC = loadMission();
    REQUIRE(kr::sim::loadWorld(savedA, worldC) == kr::core::ReadError::None);
    CHECK(worldC.tickCount() == kSaveAt);
    CHECK(worldC.pendingCommands().size() == pendingAtSave);
    CHECK(kr::content::testing::stateHash(worldC) == hashesA.at(kSaveAt));
    CHECK(kr::content::testing::saveToMemory(worldC) == savedA);
    Hashes hashesC;
    runTo(worldC, script, kTicks, hashesC);
    INFO("run C: first differing tick " << firstDifference(hashesC, hashesA, kSaveAt));
    CHECK(firstDifference(hashesC, hashesA, kSaveAt) == 0);
    CHECK(hashesC.size() == (kTicks - kSaveAt) / kHashEvery);
    CHECK(kr::content::testing::saveToMemory(worldC) == kr::content::testing::saveToMemory(worldA));
}