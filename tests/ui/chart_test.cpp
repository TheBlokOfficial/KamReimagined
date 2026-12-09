#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

namespace {

    kr::ui::ChartLine lineWithFirstChangeAt(std::size_t change, std::size_t length) {
        kr::ui::ChartLine line;
        line.values.assign(length, 0);
        for (std::size_t i = change; i < length; ++i) {
            line.values[i] = 5;
        }
        return line;
    }

} // namespace

TEST_CASE("The chart trim keeps Remake's comparison of a later line against the stored sample",
          "[ui][chart]") {
    kr::ui::ChartState chart;
    chart.maxSeconds = 200;
    // A line stores K - 1 of its first variation; a later line replaces it only when its own K is below the
    // stored value, which for K = stored is not the minimum of K - 1.
    chart.lines.push_back(lineWithFirstChangeAt(9, 20)); // K = 9, stored 8
    chart.lines.push_back(lineWithFirstChangeAt(8, 20)); // K = 8, not below 8: stored stays 8
    kr::ui::trimChartToFirstVariation(chart);
    // start = 8 - max(1, round(0.05 * (20 - 8))) = 7
    CHECK(chart.lines[0].values.size() == 13);
    CHECK(chart.lines[1].values.size() == 13);
    CHECK(chart.minSeconds == 70);
}

TEST_CASE("The chart trim leaves lines without variation alone", "[ui][chart]") {
    kr::ui::ChartState chart;
    chart.maxSeconds = 100;
    chart.lines.push_back(lineWithFirstChangeAt(20, 20));
    kr::ui::trimChartToFirstVariation(chart);
    CHECK(chart.lines[0].values.size() == 20);
    CHECK(chart.minSeconds == 0);
}
