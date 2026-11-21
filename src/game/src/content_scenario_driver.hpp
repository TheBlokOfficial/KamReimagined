#pragma once

#include "scenario_driver.hpp"

#include <kr/content/scenario.hpp>
#include <kr/content/scenario_expect.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace kr::game {

    // Drives a loaded content::Scenario: its orders due at each tick and, with `expect` entries, the
    // evaluator, reporting once all are decided (the verdict goes to stdout; `knownBug` is named there).
    class ContentScenarioDriver final : public ScenarioDriver {
    public:
        // `firstTick` is the world's tick count when the match starts; orders before it are skipped.
        ContentScenarioDriver(std::vector<content::ScenarioOrder> orders, content::ScenarioIds ids,
                              std::vector<content::ScenarioExpect> expect, std::string knownBug,
                              std::uint32_t firstTick);

        void start(const sim::World& world) override;
        void beforeTick(sim::World& world) override;
        void afterTick(const sim::World& world) override;
        [[nodiscard]] const std::string& verdict() const noexcept override { return m_verdict; }

    private:
        void observe(const sim::World& world);

        std::vector<content::ScenarioOrder> m_orders;
        // On the heap: the evaluator refers to the ids and to the expect entries.
        std::unique_ptr<content::ScenarioIds> m_ids;
        std::size_t m_cursor;
        std::vector<content::ScenarioExpect> m_expect;
        std::string m_knownBug;
        std::unique_ptr<content::ScenarioEvaluator> m_evaluator; // empty: the scenario has no expectations
        std::string m_verdict;
    };

}
