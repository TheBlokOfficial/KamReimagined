#pragma once

#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Helpers for the scenario tests (docs/design/scenario-tests.md E3): load tests/data/scenarios/<name>.json
// with the real game data, run to a tick, hash the state, save and load the world in memory.
namespace kr::content::testing {

    struct ScenarioData {
        kr::content::SimData sim;
        kr::content::ImportData import;
        data::ScenarioPalette palette;
    };

    // The game data every scenario needs, read once per process; nullptr without the built packs.
    inline const ScenarioData* scenarioData() {
        static const std::optional<ScenarioData> loaded = []() -> std::optional<ScenarioData> {
            const std::filesystem::path packDir = gamePackDir();
            if (packDir.empty()) {
                return std::nullopt;
            }
            auto sim = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
            REQUIRE(sim.ok());
            auto imported = kr::content::loadImportData(KR_ASSETS_DIR, packDir, *sim.data);
            REQUIRE(imported.ok());
            auto palette =
                data::readScenarioPalette(std::filesystem::path(KR_SCENARIOS_ASSETS_DIR) / "palette.json");
            REQUIRE(palette.ok());
            return ScenarioData{std::move(*sim.data), std::move(*imported.data), std::move(palette.palette)};
        }();
        return loaded ? &*loaded : nullptr;
    }

    // A fresh scenario from a file; skips the test without the game data.
    inline Scenario loadScenarioFile(const std::filesystem::path& path) {
        const ScenarioData* loaded = scenarioData();
        if (loaded == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
        }
        auto result = loadScenario(path, loaded->sim, loaded->import, loaded->palette, testLogger());
        INFO(result.error);
        REQUIRE(result.ok());
        return std::move(*result.scenario);
    }

    // A fresh scenario from tests/data/scenarios/<name>.json.
    inline Scenario loadTestScenario(const std::string& name) {
        return loadScenarioFile(std::filesystem::path(KR_TEST_SCENARIOS_DIR) / (name + ".json"));
    }

    // Runs until the world's tickCount() is `tick`.
    inline void runToTick(ScenarioRun& run, const Scenario& scenario, std::uint32_t tick) {
        REQUIRE(scenario.world.tickCount() <= tick);
        run.advance(tick - scenario.world.tickCount());
    }

    inline std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    inline std::vector<std::byte> saveToMemory(const sim::World& world) {
        return sim::saveWorld(world);
    }

    // Loads into `scenario.world`; make a new ScenarioRun afterwards.
    inline void loadFromMemory(const std::vector<std::byte>& bytes, Scenario& scenario) {
        const core::ReadError error = sim::loadWorld(bytes, scenario.world);
        REQUIRE(error == core::ReadError::None);
    }

    // Replays a recorded run (ADR-0030): loads `startSnapshot` into `scenario` (fresh, of the same file),
    // then until tick `end` queues each tick's logged commands, ticks and calls `observe(world)`. No
    // controllers and no scripted orders run: the log alone has to give the recorded run, except that the
    // scenario's `kill` orders are applied again, since a kill is not a command and is not in the log.
    // False when an entry does not decode or one is left unreplayed.
    [[nodiscard]] inline bool replayLog(Scenario& scenario, const std::vector<std::byte>& startSnapshot,
                                        const std::vector<CommandLogEntry>& log, std::uint32_t end,
                                        const CommandSource& observe) {
        loadFromMemory(startSnapshot, scenario);
        std::size_t cursor = 0;
        bool decoded = true;
        const CommandTick sources{.preTick =
                                      [&](sim::World& world) {
                                          applyScriptedKills(world, scenario.orders, scenario.ids);
                                          decoded = enqueueLoggedCommands(world, log, cursor) && decoded;
                                      },
                                  .log = nullptr,
                                  .observe = observe,
                                  .controllers = {}};
        while (scenario.world.tickCount() < end) {
            runCommandTick(scenario.world, sources);
        }
        return decoded && cursor == log.size();
    }

}
