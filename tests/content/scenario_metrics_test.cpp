// Measures the movement of the groups in named scenario files, so a pin is set from one run instead of many
// bisects. Hidden ([.metrics], never run by ctest or the normal suite). Environment:
//   KR_METRICS        comma-separated scenario file names, with or without ".json" (required)
//   KR_METRICS_TICKS  run length in ticks for every file; none: the file's own end (last expect or order tick
//                     plus the stall threshold)
//   KR_METRICS_OUT    file the report is written to; none: standard output
#include "scenario_checks.hpp"
#include "scenario_metrics.hpp"
#include "scenario_support.hpp"

#include <kr/content/scenario_expect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

    namespace fs = std::filesystem;
    using kr::content::Scenario;
    using kr::content::ScenarioEvaluator;
    using kr::content::ScenarioRun;
    using kr::content::testing::GroupMetrics;
    using kr::content::testing::loadScenarioFile;
    using kr::content::testing::MovementMeter;
    using kr::content::testing::UnitWatch;

    std::vector<std::string> splitNames(const std::string& list) {
        std::vector<std::string> names;
        std::istringstream in(list);
        for (std::string name; std::getline(in, name, ',');) {
            if (!name.empty()) {
                names.push_back(name.ends_with(".json") ? name : name + ".json");
            }
        }
        return names;
    }

    // The end tick as scenario_files_test.cpp computes it.
    std::uint32_t endTick(const Scenario& scenario) {
        ScenarioEvaluator evaluator(scenario.expect, scenario.ids);
        UnitWatch watch(scenario.checks);
        std::uint32_t end = evaluator.lastTick();
        for (const auto& order : scenario.orders) {
            end = std::max(end, order.tick);
        }
        return watch.stallOn() ? end + watch.stallTicks() : end;
    }

    std::string report(const std::string& name, std::uint32_t end, const MovementMeter& meter) {
        std::ostringstream out;
        out << name << " (run to tick " << end << ")\n";
        for (const auto& [slot, m] : meter.groups()) {
            out << "  group #" << slot << ": clear " << m.clearTick << ", first order " << m.firstOrderTick
                << ", first step " << m.firstStepTick << ", every member moved by " << m.lastFirstStepTick
                << " (spread "
                << (m.lastFirstStepTick >= 0 && m.firstStepTick >= 0 ? m.lastFirstStepTick - m.firstStepTick
                                                                     : -1)
                << "), longest stand " << m.longestStand << ", stalls>=10 " << m.stalls10 << ", stalls>=30 "
                << m.stalls30 << ", pushbacks " << m.pushbacks << ", peak starts " << m.peakStarts
                << ", steps " << m.steps << ", reversals " << m.reversals << "\n";
        }
        return out.str();
    }

}

TEST_CASE("measure the movement of the scenarios named in KR_METRICS", "[.metrics]") {
    const char* list = std::getenv("KR_METRICS");
    REQUIRE(list != nullptr);
    if (kr::content::testing::scenarioData() == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const char* ticks = std::getenv("KR_METRICS_TICKS");

    std::string text;
    for (const std::string& name : splitNames(list)) {
        const fs::path path = fs::path(KR_TEST_SCENARIOS_DIR) / name;
        REQUIRE(fs::exists(path));
        Scenario scenario = loadScenarioFile(path);
        const std::uint32_t end =
            ticks != nullptr ? static_cast<std::uint32_t>(std::stoul(ticks)) : endTick(scenario);
        MovementMeter meter;
        ScenarioRun run(scenario);
        const auto observe = [&](kr::sim::World& world) { meter.observe(world); };
        observe(scenario.world);
        while (scenario.world.tickCount() < end) {
            run.advance(1, observe);
        }
        text += report(name, end, meter);
    }

    if (const char* target = std::getenv("KR_METRICS_OUT"); target != nullptr) {
        std::ofstream file(target, std::ios::binary | std::ios::trunc);
        REQUIRE(file.is_open());
        file << text;
        REQUIRE(file.good());
    } else {
        std::cout << text << std::flush;
    }
}
