#pragma once

#include <kr/content/scenario.hpp>
#include <kr/content/scenario_expect.hpp>
#include <kr/sim/world.hpp>

#include <memory>
#include <string>

namespace kr::game {

    // Drives a loaded content::Scenario beside the session's world: its orders due at each tick and, with
    // `expect` entries, the evaluator, reporting once all are decided (the verdict goes to stdout;
    // `knownBug` is named there). The scenario must outlive the driver; build it before the world is moved
    // out of it, because the run reads the starting tick from there.
    class ContentScenarioDriver {
    public:
        explicit ContentScenarioDriver(content::Scenario& scenario);

        // Once, before the first tick (tick 0 observation).
        void start(const sim::World& world) { observe(world); }
        // Before each tick: issues the orders due at the world's current tick.
        void beforeTick(sim::World& world) { m_run.issueDue(world); }
        // After each World::tick().
        void afterTick(const sim::World& world) { observe(world); }
        // Short verdict, e.g. "expectations passed"; empty until all expectations are decided.
        [[nodiscard]] const std::string& verdict() const noexcept { return m_verdict; }

    private:
        void observe(const sim::World& world);

        content::Scenario& m_scenario;
        content::ScenarioRun m_run;
        std::unique_ptr<content::ScenarioEvaluator> m_evaluator; // empty: the scenario has no expectations
        std::string m_verdict;
    };

}