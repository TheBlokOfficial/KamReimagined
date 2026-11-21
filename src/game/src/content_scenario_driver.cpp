#include "content_scenario_driver.hpp"

#include <cstdio>
#include <utility>

namespace kr::game {

    ContentScenarioDriver::ContentScenarioDriver(std::vector<content::ScenarioOrder> orders,
                                                 content::ScenarioIds ids,
                                                 std::vector<content::ScenarioExpect> expect,
                                                 std::string knownBug, std::uint32_t firstTick)
        : m_orders(std::move(orders)), m_ids(std::make_unique<content::ScenarioIds>(std::move(ids))),
          m_cursor(content::firstDueOrder(m_orders, firstTick)), m_expect(std::move(expect)),
          m_knownBug(std::move(knownBug)) {
        if (!m_expect.empty()) {
            m_evaluator = std::make_unique<content::ScenarioEvaluator>(m_expect, *m_ids);
        }
    }

    void ContentScenarioDriver::start(const sim::World& world) {
        observe(world);
    }

    void ContentScenarioDriver::beforeTick(sim::World& world) {
        content::issueDueOrders(world, m_orders, *m_ids, m_cursor);
    }

    void ContentScenarioDriver::afterTick(const sim::World& world) {
        observe(world);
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
                    m_knownBug.empty() ? "" : ", known bug: ", m_knownBug.c_str());
        for (const content::ScenarioFailure& failure : failures) {
            std::printf("scenario: %s\n", failure.message.c_str());
        }
        std::fflush(stdout);
    }

}
