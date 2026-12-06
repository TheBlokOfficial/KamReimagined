#pragma once

#include <kr/content/scenario.hpp>
#include <kr/content/scenario_file.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace kr::content {

    // Evaluates a scenario's `expect` entries (ADR-0017, docs/design/scenario-tests.md E7) against a world
    // that is run tick by tick. Read-only on the world and integer-only, so a test and the game can both use
    // it.

    // One entry that did not hold, e.g. "expect[1] at 120: group west alive = 7, expected 9".
    struct ScenarioFailure {
        std::size_t entryIndex = 0;
        std::uint32_t tick = 0; // the world tick at which the entry was decided
        std::string message;
    };

    // What the evaluator remembers of one entry between ticks: its group's (movedSince, projectilesMin) and
    // its hand's (troopHungryCount).
    struct ScenarioTrack {
        struct Mover {
            sim::EntityId<sim::Unit> unit;
            sim::TilePos start; // the tile at the first observation from `movedSince` on
            bool moved = false;
        };
        std::vector<Mover> movers; // living members seen from `movedSince` on
        // Every member ever seen: a dead member leaves the group's list but its shots still count.
        std::vector<sim::EntityId<sim::Unit>> shooters;
        // The hand's TroopHungry events in World::lastEvents() of every observation so far.
        std::uint32_t troopHungry = 0;
    };

    // Timing: `at` is checked only at its tick; `by` passes at the first tick it holds and fails at its tick
    // when it never did; `during` fails at the first tick of its interval where it does not hold and passes
    // at its last tick. An entry whose ticks went by without an observation fails as missed.
    class ScenarioEvaluator {
    public:
        // `expect` and `ids` must outlive the evaluator (both live in the Scenario).
        ScenarioEvaluator(std::span<const ScenarioExpect> expect, const ScenarioIds& ids);

        // Call at tick 0 before the first tick and after every World::tick(); the tick is world.tickCount().
        void observe(const sim::World& world);

        // Every entry has passed or failed.
        [[nodiscard]] bool decided() const noexcept { return m_undecided == 0; }
        [[nodiscard]] std::size_t undecided() const noexcept { return m_undecided; }
        // Decided and nothing failed.
        [[nodiscard]] bool passed() const noexcept { return m_undecided == 0 && m_failures.empty(); }
        [[nodiscard]] const std::vector<ScenarioFailure>& failures() const noexcept { return m_failures; }

        // The last tick at which an entry can still be decided: the largest `at`, `by` or `during` end;
        // 0 without entries. A run to this tick (observed on it) decides every entry.
        [[nodiscard]] std::uint32_t lastTick() const noexcept { return m_lastTick; }

    private:
        enum class State : std::uint8_t { Pending, Satisfied, Failed };

        std::span<const ScenarioExpect> m_expect;
        const ScenarioIds& m_ids;
        std::vector<State> m_state;
        std::vector<ScenarioTrack> m_track; // per entry
        std::vector<ScenarioFailure> m_failures;
        std::size_t m_undecided = 0;
        std::uint32_t m_lastTick = 0;
    };

}
