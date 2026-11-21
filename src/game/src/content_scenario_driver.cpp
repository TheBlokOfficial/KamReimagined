#include "content_scenario_driver.hpp"

#include <cstdio>
#include <utility>

namespace kr::game {

    ContentScenarioDriver::ContentScenarioDriver(content::Scenario& scenario)
        : m_scenario(scenario), m_run(scenario) {
        if (!scenario.expect.empty()) {
            m_evaluator = std::make_unique<content::ScenarioEvaluator>(scenario.expect, scenario.ids);
        }
    }

    void ContentScenarioDriver::observe(const sim::World& world) {
        if (!m_evaluator || !m_verdict.empty()) {
            return;
        }
        m_evaluator->observe(world);
        if (!m_evaluator->decided()) {
            return;
        }
        const std::vector<content::ScenarioFailure>& failures = m_evaluator->failures();
        m_verdict = failures.empty() ? "expectations passed"
                                     : "expectations failed: " + std::to_string(failures.size());
        std::printf("scenario: %s%s%s\n", m_verdict.c_str(),
                    m_scenario.knownBug.empty() ? "" : ", known bug: ", m_scenario.knownBug.c_str());
        for (const content::ScenarioFailure& failure : failures) {
            std::printf("scenario: %s\n", failure.message.c_str());
        }
        std::fflush(stdout);
    }

}
