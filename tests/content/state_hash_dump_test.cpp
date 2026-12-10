// A safety net for byte-identical refactors of `sim`. Determinism tests only compare runs against each
// other, so a change that alters behaviour the same way in both runs passes them. This hidden test
// ([.hash-dump], never run by ctest or the normal suite) writes one line `<name> <hex state hash>` per run
// to the file named by KR_HASH_DUMP: every scenario file run to its end, and one real mission with its
// hash at the end and after a save and load at its midpoint (needs KR_KAM_REMAKE_DIR).
//
// Use: run it once on the base commit and once on the change, with different output files, then
// `fc base.txt cut.txt`. Any difference is a behaviour change.
#include "scenario_checks.hpp"
#include "scenario_support.hpp"
#include "test_logger.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/scenario_expect.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/plan_kind.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::content::Scenario;
    using kr::content::ScenarioEvaluator;
    using kr::content::ScenarioRun;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::loadScenarioFile;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;
    using kr::content::testing::UnitWatch;

    std::string hex(std::uint64_t value) {
        static constexpr char kDigits[] = "0123456789abcdef";
        std::string text(16, '0');
        for (int i = 15; i >= 0; --i) {
            text[static_cast<std::size_t>(i)] = kDigits[value & 0xF];
            value >>= 4;
        }
        return text;
    }

    // The end tick as scenario_files_test.cpp computes it.
    std::uint32_t endTick(const Scenario& scenario) {
        ScenarioEvaluator evaluator(scenario.expect, scenario.ids);
        UnitWatch watch(scenario.checks);
        std::uint32_t end = evaluator.lastTick();
        for (const auto& order : scenario.orders) {
            end = std::max(end, order.tick);
        }
        if (watch.stallOn()) {
            end += watch.stallTicks();
        }
        return end;
    }

    // The mission run of mission_determinism_test.cpp: same mission, seed, script and length.
    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint32_t kTicks = 9000;
    constexpr std::uint32_t kSaveAt = kTicks / 2;
    constexpr std::uint8_t kStoreType = 11;
    constexpr std::uint8_t kWoodcutterType = 9;
    constexpr std::uint8_t kQuarryType = 14;
    constexpr std::uint8_t kSchoolType = 13;
    constexpr std::uint8_t kPlayerHand = 0;

    struct ScheduledCommand {
        std::uint32_t tick = 0;
        std::uint8_t hand = 0;
        kr::sim::Command command;
    };

    kr::sim::World loadMission() {
        const auto* data = kr::content::testing::scenarioData();
        REQUIRE(data != nullptr);
        const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
        std::string note;
        const fs::path path = fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns" /
                              "The Shattered Kingdom" / "TSK04" / "TSK04.map";
        auto result = kr::content::loadMapFile(path, data->import.transitions, &rules, note);
        INFO(result.error);
        REQUIRE(result.ok());
        return kr::content::buildWorld(*result.map, data->sim, kSeed, kr::content::testing::testLogger());
    }

    // Kept in step with makeScript in mission_determinism_test.cpp; the dump is only useful when both runs
    // use the same script, which they do because this one file is the same on both commits.
    std::vector<ScheduledCommand> makeScript(const kr::sim::World& world) {
        using kr::sim::TilePos;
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
        return script;
    }

    void runTo(kr::sim::World& world, const std::vector<ScheduledCommand>& script, std::uint32_t until) {
        while (world.tickCount() < until) {
            for (const ScheduledCommand& item : script) {
                if (item.tick == world.tickCount()) {
                    world.enqueue(item.hand, item.command);
                }
            }
            world.tick();
        }
    }

}

TEST_CASE("dump the final state hashes of every scenario and one mission", "[.hash-dump]") {
    const char* target = std::getenv("KR_HASH_DUMP");
    REQUIRE(target != nullptr);
    if (kr::content::testing::scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }

    std::vector<fs::path> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(fs::path(KR_TEST_SCENARIOS_DIR))) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);

    std::string out;
    for (const fs::path& path : files) {
        Scenario scenario = loadScenarioFile(path);
        const std::uint32_t end = endTick(scenario);
        ScenarioRun run(scenario);
        run.advance(end);
        out += path.filename().string() + " " + hex(stateHash(scenario.world)) + "\n";
    }

    // The mission line; the scenario lines above are already complete without it.
    kr::sim::World world = loadMission();
    const std::vector<ScheduledCommand> script = makeScript(world);
    runTo(world, script, kSaveAt);
    const std::vector<std::byte> saved = saveToMemory(world);
    runTo(world, script, kTicks);
    out += "mission:TSK04 " + hex(stateHash(world)) + "\n";

    kr::sim::World resumed = loadMission();
    REQUIRE(kr::sim::loadWorld(saved, resumed) == kr::core::ReadError::None);
    out += "mission:TSK04-after-load-at-" + std::to_string(kSaveAt) + " " + hex(stateHash(resumed)) + "\n";

    std::ofstream file(target, std::ios::binary | std::ios::trunc);
    REQUIRE(file.is_open());
    file << out;
    REQUIRE(file.good());
}
