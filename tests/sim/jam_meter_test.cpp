#include <kr/core/random.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/sim/jam_meter.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

    // T10 (movement review §12, terrain-pace.md §1-2): the lazy JamMeter against KaM Remake's scan, which
    // takes `decay` off tile idx in every tick t with t mod period == idx mod period, before the units, and
    // clamps every change to 0..max. Random pushes land between the scans; every tile is read every tick.
    void compareWithScan(std::size_t tileCount, const kr::data::JamRules& rules, std::uint32_t ticks) {
        kr::sim::JamMeter lazy(tileCount);
        std::vector<std::int32_t> eager(tileCount, 0);
        kr::core::RandomStream random(
            kr::core::RngKey{.seed = 7, .domain = 0, .salt = 0, .subject = 0, .nonce = 0});
        for (std::uint32_t tick = 1; tick <= ticks; ++tick) {
            for (std::size_t index = tick % rules.period; index < tileCount; index += rules.period) {
                eager[index] = std::max(0, eager[index] - rules.decay);
            }
            for (int push = random.below(4); push > 0; --push) {
                const auto index =
                    static_cast<std::size_t>(random.below(static_cast<std::int32_t>(tileCount)));
                // Mostly the +1 of a push, now and then the +50 of a bad exchange.
                const std::int32_t amount = random.chance(1, 20) ? 50 : 1;
                eager[index] = std::min<std::int32_t>(eager[index] + amount, rules.max);
                lazy.add(index, tick, static_cast<std::uint32_t>(amount), rules);
            }
            for (std::size_t index = 0; index < tileCount; ++index) {
                REQUIRE(lazy.valueAt(index, tick, rules) == eager[index]);
            }
        }
    }

}

TEST_CASE("The lazy JamMeter matches the eager terrain scan", "[sim][jam]") {
    SECTION("the shipped period, a map not divisible by it") {
        compareWithScan(13 * 17, {.perPush = 1, .decay = 3, .period = 200, .max = 255}, 3000);
    }
    SECTION("a short period, so most writes see decay and the clamps at 0 and max are hit") {
        compareWithScan(9, {.perPush = 1, .decay = 3, .period = 4, .max = 60}, 4000);
    }
}
