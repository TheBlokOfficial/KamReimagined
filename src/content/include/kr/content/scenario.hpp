#pragma once

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace kr::content {

    // A scenario test file turned into a World (docs/design/scenario-tests.md E2, E3): the file becomes a
    // .map and a mission script in memory, goes through the same importer as a map with its .dat, and is
    // assembled by buildWorld(). Orders are not run here; the scenario keeps them for the executor.

    // What a scenario `id` names. A group is the Group entity: that is what the OrderGroup* commands take,
    // and its leader (the unit that carries the flag, and the target of an attack on the group) is
    // World::groups().get(id).members[0].
    using ScenarioEntity =
        std::variant<sim::EntityId<sim::House>, sim::EntityId<sim::Unit>, sim::EntityId<sim::Group>>;

    using ScenarioIds = std::map<std::string, ScenarioEntity, std::less<>>;

    struct Scenario {
        std::string description;
        sim::World world;
        data::SavedTerrainLook look; // the terrain's saved look, for drawing
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
        std::vector<ScenarioOrder> orders; // in file order, ticks never decrease
        ScenarioIds ids;                   // every house, unit and group that has an id
        // Kept from the file so it is parsed once: the pass conditions (ScenarioEvaluator), the overrides
        // of the shared checks, and the scenario's test flags.
        std::vector<ScenarioExpect> expect;
        ScenarioChecks checks;
        bool slow = false;
        std::string knownBug;
        std::vector<std::uint32_t> saveAt; // ticks the file test saves and reloads at, besides its own
        // The computer hands (`players[].ai`), each HandController::Ai in `world`; host::makeControllers()
        // runs them. Scenario data, not world state: a load keeps the file's.
        MissionAiSetups aiSetups{};
    };

    struct ScenarioLoadResult {
        std::optional<Scenario> scenario;
        std::string error; // empty on success: the file, the JSON path or the grid position, the reason

        [[nodiscard]] bool ok() const noexcept { return scenario.has_value(); }
    };

    // Translates a parsed scenario; `source` names it in errors. A name the palette or the data files do
    // not know, a place outside the map and anything the import rejects or warns about is an error. The
    // world build's own warnings go to `log`.
    [[nodiscard]] ScenarioLoadResult buildScenario(const ScenarioFile& file, const std::string& source,
                                                   const content::SimData& sim,
                                                   const content::ImportData& importData,
                                                   const data::ScenarioPalette& palette, core::Logger& log);

    // Reads and parses `path`, then buildScenario(). `seed`, if given, replaces the file's seed (the game's
    // --seed); the seed is world state, so it has to be known when the world is built.
    [[nodiscard]] ScenarioLoadResult loadScenario(const std::filesystem::path& path,
                                                  const content::SimData& sim,
                                                  const content::ImportData& importData,
                                                  const data::ScenarioPalette& palette, core::Logger& log,
                                                  std::optional<std::uint64_t> seed = std::nullopt);

    // Queues every order from `cursor` on whose tick is the world's tickCount(), in file order, each as
    // World::enqueue(owner hand of its group, ...): the same source and gate as a player's click; a
    // `handLeft` or `handAbsent` order is queued with sim::kNoHand, as the match host issues it. `cursor` is
    // the index of the next order and moves past the queued ones. An order whose group is gone, or whose
    // target is gone or of the wrong kind, is skipped without an error, like a click on a target that no
    // longer exists. An order already past (tick < tickCount()) is skipped too; resuming with
    // firstDueOrder() keeps that from happening. A `kill` order is not queued: it is applied at once through
    // applyScriptedKills(), so it is not in the command log, and its UnitDied event is cleared by the
    // tick that follows (a scripted kill raises no death sound or message).
    void issueDueOrders(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids,
                        std::size_t& cursor);

    // The commands issueDueOrders() would queue, each with its hand, in the same order, without queuing
    // them or applying the kills; `cursor` moves the same way. For a route that sends the orders as a
    // player's intents (the host), which then calls applyScriptedKills() itself.
    [[nodiscard]] std::vector<sim::IssuedCommand> dueOrderCommands(const sim::World& world,
                                                                   std::span<const ScenarioOrder> orders,
                                                                   const ScenarioIds& ids,
                                                                   std::size_t& cursor);

    // Calls World::kill(unit, kNoHand) for each `kill` order whose tick is the world's tickCount(); a unit
    // already dead or dying is left alone. Not a sim::Command, so no player or peer can issue it.
    // issueDueOrders() calls it; a replay from a command log calls it too, because the log has no kill.
    void applyScriptedKills(sim::World& world, std::span<const ScenarioOrder> orders, const ScenarioIds& ids);

    // The cursor for a world that is already at `tickCount` (after loadWorld): the index of the first order
    // with tick >= tickCount. The schedule is scenario data, not world state, so it is not saved.
    [[nodiscard]] std::size_t firstDueOrder(std::span<const ScenarioOrder> orders,
                                            std::uint32_t tickCount) noexcept;

    // Runs a scenario tick by tick without a clock, through runCommandTick(). Holds the cursor; the scenario
    // (and `log`) must outlive it. After a loadWorld into scenario.world, make a new ScenarioRun.
    // `controllers` run after every tick; `log`, if set, records every tick's commands.
    class ScenarioRun {
    public:
        explicit ScenarioRun(Scenario& scenario, CommandSource controllers = {},
                             std::vector<CommandLogEntry>* log = nullptr);

        // The controllers' run before the first tick (startCommandLoop()): for a new run only, after its
        // start snapshot, never after a load.
        void start();

        // `ticks` times: issueDueOrders(), the log, World::tick(), `observe` (if set), the controllers.
        void advance(std::uint32_t ticks, const CommandSource& observe = {});

        // The orders due at world.tickCount(), for a world kept outside the scenario (the game's session
        // owns its world and ticks it itself); advance() is this and World::tick().
        void issueDue(sim::World& world);

        [[nodiscard]] std::size_t cursor() const noexcept { return m_cursor; }

    private:
        Scenario& m_scenario;
        std::size_t m_cursor = 0;
        CommandSource m_controllers;
        std::vector<CommandLogEntry>* m_log = nullptr;
    };

}
