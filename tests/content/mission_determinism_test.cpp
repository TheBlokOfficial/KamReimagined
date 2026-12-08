// A long determinism run on a real campaign mission: the mission's economy and units do real work for
// several in-game minutes, and a mid-run save and load must change nothing. Needs KR_KAM_REMAKE_DIR.
//
// Mission: The Shattered Kingdom, TSK04, hand 0: a storehouse, farms, a mill, a bakery, stables, workers
// and serfs placed by the script, with fields and roads (hand 1 and 2 hold their own towns and groups).
// Without commands the player's hand would mostly idle, so a fixed script of plans and orders is issued at
// fixed ticks through World::enqueue, the path a click takes.
#include "scenario_support.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/content/command_loop.hpp>
#include <kr/content/controller_set.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/original_map.hpp>
#include <kr/content/save_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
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
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr || kr::content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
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

// The game's own path (AU risk 4): a campaign mission assembled by assembleMatch with the mission events and
// unlock rules generated into the game's data dir, the classic AI controllers driven by the game's command
// loop, and a save written and read as a .krsave file whose world loads into makeRulesWorld and whose
// controllers are restored. TSK08: three AI hands that launch attacks, an events file (a message at tick 10,
// two groups attacking a house at 4290) and an unlock file.
namespace {

    using kr::content::CommandLogEntry;
    using kr::content::ControllerSet;

    constexpr std::uint32_t kLongTicks = 12000;   // 20 in-game minutes
    constexpr std::uint32_t kLongSaveAt = 6000;   // the fixed save, with the player's commands queued
    constexpr std::uint32_t kCombatFrom = 1000;   // the combat save: the first AI-attacked tick from here
    constexpr std::uint32_t kAttackOrderAt = 500; // the player's groups go for the nearest AI group
    constexpr std::uint32_t kNoTick = std::numeric_limits<std::uint32_t>::max();
    constexpr const char* kLongMission = "TSK08";

    struct GameData {
        kr::content::SimData sim;
        kr::content::ImportData import;
        std::uint64_t fingerprint = 0;
    };

    // The data the game loads, from the game's data dir; read once per process.
    const GameData& gameData() {
        static const GameData loaded = [] {
            const std::filesystem::path packDir = kr::content::testing::gamePackDir();
            auto sim = kr::content::loadSimData(KR_GAME_DATA_DIR, packDir);
            INFO(sim.error);
            REQUIRE(sim.ok());
            auto imported = kr::content::loadImportData(KR_GAME_DATA_DIR, packDir, *sim.data);
            INFO(imported.error);
            REQUIRE(imported.ok());
            // The rules fingerprint still hashes the install's .dat until it moves to the pack.
            const char* kam = std::getenv("KR_KAM_REMAKE_DIR");
            const auto fingerprint = kr::content::rulesFingerprint(KR_GAME_DATA_DIR, kam);
            REQUIRE(fingerprint.has_value());
            return GameData{std::move(*sim.data), std::move(*imported.data), *fingerprint};
        }();
        return loaded;
    }

    kr::content::MatchSetup assembleLongMission(bool dynamicFog) {
        kr::content::MatchRequest request;
        request.mapPath = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" / "The Shattered Kingdom" /
                          kLongMission / (std::string(kLongMission) + ".map");
        request.seed = kSeed;
        request.dynamicFog = dynamicFog;
        auto assembled = kr::content::assembleMatch(request, gameData().sim, gameData().import);
        INFO(assembled.error);
        REQUIRE(assembled.ok());
        return std::move(*assembled.setup);
    }

    bool isAiHand(const kr::content::MatchSetup& setup, std::uint8_t hand) {
        return hand < kr::content::kMaxPlayers && setup.aiSetups[hand].has_value();
    }

    // The player's orders from the initial world: every group of the local hand attacks the leader of the
    // nearest AI group (staggered), and a few commands are queued at the fixed save tick.
    std::vector<ScheduledCommand> makeLongScript(const kr::content::MatchSetup& setup) {
        const kr::sim::World& world = setup.world;
        std::vector<ScheduledCommand> script;
        std::uint32_t tick = kAttackOrderAt;
        std::optional<kr::sim::EntityId<kr::sim::Group>> firstOwn;
        world.groups().forEach([&](auto id, const kr::sim::Group& group) {
            if (group.owner != setup.localHand || group.members.empty()) {
                return;
            }
            if (!firstOwn) {
                firstOwn = id;
            }
            const kr::sim::Unit& leader = *world.units().get(group.members.front());
            std::optional<kr::sim::EntityId<kr::sim::Unit>> target;
            std::int64_t best = std::numeric_limits<std::int64_t>::max();
            world.groups().forEach([&](auto, const kr::sim::Group& enemy) {
                if (!isAiHand(setup, enemy.owner) || enemy.members.empty()) {
                    return;
                }
                const kr::sim::Unit& unit = *world.units().get(enemy.members.front());
                const std::int64_t dx = unit.tile.x - leader.tile.x;
                const std::int64_t dy = unit.tile.y - leader.tile.y;
                if (dx * dx + dy * dy < best) {
                    best = dx * dx + dy * dy;
                    target = enemy.members.front();
                }
            });
            if (target) {
                script.push_back({tick, setup.localHand, kr::sim::OrderGroupAttackUnit{id, *target}});
                tick += 50;
            }
        });
        script.push_back({kLongSaveAt, setup.localHand, kr::sim::SetWareDistribution{0, 1, 3}});
        script.push_back({kLongSaveAt, setup.localHand, kr::sim::SetWareDistribution{1, 0, 2}});
        if (firstOwn) {
            script.push_back({kLongSaveAt, setup.localHand, kr::sim::OrderGroupHalt{*firstOwn}});
        }
        return script;
    }

    struct LongRun {
        explicit LongRun(kr::sim::World start) : world(std::move(start)) {}

        kr::sim::World world;
        ControllerSet controllers;
        std::vector<std::byte> startSnapshot;
        std::vector<CommandLogEntry> log;
        Hashes hashes;
        // Liveness, counted after each tick.
        std::uint32_t missionMessages = 0;
        std::uint32_t attacksOnAi = 0;
        std::uint32_t deaths = 0;
    };

    // A new match the way the game starts one: assembled, the start snapshot, then the controllers' start
    // pass.
    LongRun startLongRun(bool dynamicFog) {
        kr::content::MatchSetup setup = assembleLongMission(dynamicFog);
        LongRun run{std::move(setup.world)};
        run.controllers = std::make_shared<std::vector<kr::ai::Assignment>>(
            kr::content::makeControllers(setup.aiSetups, gameData().sim.aiTactics));
        REQUIRE_FALSE(run.controllers->empty());
        run.startSnapshot = kr::sim::saveWorld(run.world);
        kr::content::startCommandLoop(run.world, kr::content::controllerSource(run.controllers));
        return run;
    }

    // Runs the game's loop to `until`. The player's commands of the fixed save tick are issued right after
    // that tick, so they are queued at the save, and `atTick` sees the world between two ticks, after the
    // controllers ran: where the game saves.
    template <typename AtTick>
    void runLongTo(LongRun& run, const kr::content::MatchSetup& setup,
                   const std::vector<ScheduledCommand>& script, std::uint32_t until, AtTick&& atTick) {
        const kr::content::CommandTick sources{.preTick =
                                                   [&](kr::sim::World& world) {
                                                       if (world.tickCount() != kLongSaveAt) {
                                                           issueDue(world, script, world.tickCount());
                                                       }
                                                   },
                                               .log = &run.log,
                                               .observe = {},
                                               .controllers = kr::content::controllerSource(run.controllers)};
        while (run.world.tickCount() < until) {
            kr::content::runCommandTick(run.world, sources);
            bool aiAttacked = false;
            for (const kr::sim::WorldEvent& event : run.world.lastEvents()) {
                if (std::holds_alternative<kr::sim::MissionMessage>(event)) {
                    ++run.missionMessages;
                } else if (std::holds_alternative<kr::sim::UnitDied>(event)) {
                    ++run.deaths;
                } else if (const auto* attacked = std::get_if<kr::sim::UnitAttacked>(&event);
                           attacked != nullptr && isAiHand(setup, attacked->victimHand)) {
                    ++run.attacksOnAi;
                    aiAttacked = true;
                }
            }
            const std::uint32_t tick = run.world.tickCount();
            if (tick % kHashEvery == 0) {
                run.hashes[tick] = kr::content::testing::stateHash(run.world);
            }
            if (tick == kLongSaveAt) {
                issueDue(run.world, script, kLongSaveAt);
            }
            atTick(run, aiAttacked);
        }
    }

    // The save the game writes (Shell::currentSave), through the .krsave file.
    kr::content::SaveFile makeLongSave(const LongRun& run, const kr::content::MatchSetup& setup) {
        kr::content::SaveFile save;
        save.header.rulesFingerprint = gameData().fingerprint;
        save.header.mapName = setup.mapName;
        save.header.mapPath = setup.mapPath;
        save.header.mode = setup.mode;
        save.header.localHand = setup.localHand;
        save.header.gameTicks = run.world.tickCount();
        save.session.playerColors = setup.playerColors;
        save.session.look = setup.look;
        save.session.seed = kSeed;
        save.session.localHand = setup.localHand;
        save.session.mode = setup.mode;
        save.startSnapshot = run.startSnapshot;
        save.commandLog = run.log;
        save.world = kr::sim::saveWorld(run.world);
        save.controllers = kr::content::saveControllers(*run.controllers);
        return save;
    }

    // Shell::loadMatch: the file read back, its world in makeRulesWorld, its controllers restored, the
    // history taken over; no start pass.
    LongRun loadLongSave(const kr::content::SaveFile& save, const std::string& name) {
        const fs::path path = fs::temp_directory_path() / ("kr_long_run_" + name + ".krsave");
        REQUIRE(kr::content::writeSave(path, save));
        kr::content::LoadSaveResult loaded =
            kr::content::loadSave(path, gameData().sim, gameData().fingerprint);
        fs::remove(path);
        REQUIRE(loaded.status == kr::content::SaveStatus::Ok);
        CHECK(loaded.save->controllers == save.controllers);
        CHECK(loaded.save->commandLog == save.commandLog);
        LongRun run{std::move(*loaded.world)};
        auto restored = kr::content::restoreControllers(
            loaded.save->controllers, kr::ai::classicControllerFactory(gameData().sim.aiTactics), run.world);
        REQUIRE(restored.has_value());
        run.controllers = std::make_shared<std::vector<kr::ai::Assignment>>(std::move(*restored));
        run.startSnapshot = std::move(loaded.save->startSnapshot);
        run.log = std::move(loaded.save->commandLog);
        REQUIRE(run.controllers->size() == save.controllers.size());
        CHECK(kr::sim::saveWorld(run.world) == save.world);
        CHECK(kr::content::saveControllers(*run.controllers) == save.controllers);
        return run;
    }

    std::vector<CommandLogEntry> logFrom(const std::vector<CommandLogEntry>& log, std::uint32_t tick) {
        std::vector<CommandLogEntry> tail;
        std::ranges::copy_if(log, std::back_inserter(tail),
                             [&](const CommandLogEntry& entry) { return entry.tick >= tick; });
        return tail;
    }

    std::size_t aiCommandsFrom(const std::vector<CommandLogEntry>& log, const kr::content::MatchSetup& setup,
                               std::uint32_t tick) {
        std::size_t count = 0;
        for (const CommandLogEntry& entry : logFrom(log, tick)) {
            const auto commands = kr::sim::decodeCommands(entry.commands);
            REQUIRE(commands.has_value());
            count += static_cast<std::size_t>(
                std::ranges::count_if(*commands, [&](const kr::sim::IssuedCommand& issued) {
                    return isAiHand(setup, issued.hand);
                }));
        }
        return count;
    }

    // The first logged tick at which the two logs differ from `from` on, or kNoTick.
    std::uint64_t firstLogDifference(const std::vector<CommandLogEntry>& a,
                                     const std::vector<CommandLogEntry>& b, std::uint32_t from) {
        const auto tailA = logFrom(a, from);
        const auto tailB = logFrom(b, from);
        for (std::size_t i = 0; i < std::min(tailA.size(), tailB.size()); ++i) {
            if (!(tailA[i] == tailB[i])) {
                return std::min(tailA[i].tick, tailB[i].tick);
            }
        }
        if (tailA.size() != tailB.size()) {
            return tailA.size() < tailB.size() ? tailB[tailA.size()].tick : tailA[tailB.size()].tick;
        }
        return kNoTick;
    }

    // ADR-0030: the start snapshot and the command log alone, with no controller, give the recorded world.
    std::uint64_t replayHash(const std::vector<std::byte>& startSnapshot,
                             const std::vector<CommandLogEntry>& log, std::uint32_t end) {
        kr::sim::World world = kr::content::makeRulesWorld(gameData().sim, 0);
        REQUIRE(kr::sim::loadWorld(startSnapshot, world) == kr::core::ReadError::None);
        std::size_t cursor = 0;
        bool decoded = true;
        const kr::content::CommandTick sources{
            .preTick =
                [&](kr::sim::World& w) {
                    decoded = kr::content::enqueueLoggedCommands(w, log, cursor) && decoded;
                },
            .log = nullptr,
            .observe = {},
            .controllers = {}};
        while (world.tickCount() < end) {
            kr::content::runCommandTick(world, sources);
        }
        CHECK(decoded);
        CHECK(cursor == log.size());
        return kr::content::testing::stateHash(world);
    }

}

TEST_CASE("a campaign mission with AI, events and unlocks runs alike across the game's save and load",
          "[game][determinism][mission][ai][save][kam][slow]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr || kr::content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    // Dynamic fog, the menu's default (ADR-0029); classic is the case above. Both modes double the ~45 s.
    constexpr bool dynamicFog = true;
    const kr::content::MatchSetup setup = assembleLongMission(dynamicFog);
    const std::vector<ScheduledCommand> script = makeLongScript(setup);
    REQUIRE(
        std::ranges::any_of(script, [](const ScheduledCommand& item) { return item.tick < kLongSaveAt; }));

    // Run A, uninterrupted; its saves are taken on the way, as the game takes them.
    LongRun a = startLongRun(dynamicFog);
    const std::size_t housesAtStart = a.world.houses().size();
    std::optional<kr::content::SaveFile> fixedSave;
    std::optional<kr::content::SaveFile> combatSave;
    std::map<std::uint32_t, std::uint64_t> hashAtSave; // with the commands queued at the save
    std::size_t pendingAtSave = 0;
    runLongTo(a, setup, script, kLongTicks, [&](const LongRun& run, bool aiAttacked) {
        const std::uint32_t tick = run.world.tickCount();
        if (tick == kLongSaveAt) {
            pendingAtSave = run.world.pendingCommands().size();
            fixedSave = makeLongSave(run, setup);
            hashAtSave[tick] = kr::content::testing::stateHash(run.world);
        } else if (aiAttacked && !combatSave && tick >= kCombatFrom) {
            combatSave = makeLongSave(run, setup);
            hashAtSave[tick] = kr::content::testing::stateHash(run.world);
        }
    });
    INFO("houses " << housesAtStart << " -> " << a.world.houses().size() << ", AI attacked " << a.attacksOnAi
                   << " times, " << a.deaths << " deaths, " << a.missionMessages
                   << " mission messages, combat save at "
                   << (combatSave ? combatSave->header.gameTicks : 0));
    REQUIRE(a.hashes.size() == kLongTicks / kHashEvery);
    REQUIRE(fixedSave.has_value());
    CHECK(pendingAtSave >= 2);
    // The run is not quiet: the events loaded and fired, the AI fought and kept issuing after the save.
    CHECK(a.missionMessages > 0);
    CHECK(a.attacksOnAi > 0);
    CHECK(a.deaths > 0);
    CHECK(aiCommandsFrom(a.log, setup, kLongSaveAt) > 0);
    CHECK(a.hashes.at(kLongTicks) != a.hashes.at(kLongSaveAt));
    REQUIRE(combatSave.has_value());

    // Run B: the same match from scratch.
    LongRun b = startLongRun(dynamicFog);
    runLongTo(b, setup, script, kLongTicks, [](const LongRun&, bool) {});
    INFO("run B: first differing tick " << firstDifference(a.hashes, b.hashes)
                                        << ", first differing log tick "
                                        << firstLogDifference(a.log, b.log, 0));
    CHECK(b.hashes == a.hashes);
    CHECK(b.log == a.log);

    // Runs C: each save written, read back and resumed to the end.
    for (const kr::content::SaveFile* save : {&*fixedSave, &*combatSave}) {
        const std::uint32_t from = save->header.gameTicks;
        LongRun c = loadLongSave(*save, std::to_string(from));
        CHECK(c.world.tickCount() == from);
        CHECK(kr::content::testing::stateHash(c.world) == hashAtSave.at(from));
        runLongTo(c, setup, script, kLongTicks, [](const LongRun&, bool) {});
        INFO("resumed at " << from << ": first differing tick " << firstDifference(c.hashes, a.hashes, from)
                           << ", first differing log tick " << firstLogDifference(c.log, a.log, from));
        CHECK(firstDifference(c.hashes, a.hashes, from) == 0);
        CHECK(aiCommandsFrom(c.log, setup, from) > 0);
        CHECK(logFrom(c.log, from) == logFrom(a.log, from)); // the controllers' state is outside the hash
        CHECK(c.log == a.log);
        CHECK(kr::sim::saveWorld(c.world) == kr::sim::saveWorld(a.world));
        CHECK(kr::content::saveControllers(*c.controllers) == kr::content::saveControllers(*a.controllers));
    }

    // The start snapshot and the log replay to the same world with no controller running.
    CHECK(replayHash(a.startSnapshot, a.log, kLongTicks) == a.hashes.at(kLongTicks));
}