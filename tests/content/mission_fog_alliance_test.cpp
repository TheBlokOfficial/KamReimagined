// Fog sharing on the shipped campaign missions (ADR-0029, Remake RevealForTeam): hand Y receives hand X's
// reveals iff alliance(X, Y) is Ally, directed and not transitive. Some missions hold one-sided or chained
// alliances (OFL05, TCK05, VAS03), which a symmetric grouping would get wrong. Needs KR_KAM_REMAKE_DIR.
#include "scenario_support.hpp"
#include "test_logger.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace {

    struct FogMasks {
        std::vector<std::uint32_t> visible; // per tile, a bit per hand
        std::vector<std::uint32_t> explored;
    };

    FogMasks readFog(const kr::sim::World& world, std::uint8_t hands) {
        const std::int32_t width = world.terrain().width();
        const std::int32_t height = world.terrain().height();
        FogMasks masks;
        masks.visible.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
        masks.explored.assign(masks.visible.size(), 0);
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                          static_cast<std::size_t>(x);
                for (std::uint8_t hand = 0; hand < hands; ++hand) {
                    const std::uint32_t bit = 1U << hand;
                    masks.visible[index] = static_cast<std::uint32_t>(
                        masks.visible[index] | (world.fog().isVisible(hand, {x, y}) ? bit : 0U));
                    masks.explored[index] = static_cast<std::uint32_t>(
                        masks.explored[index] | (world.fog().isExplored(hand, {x, y}) ? bit : 0U));
                }
            }
        }
        return masks;
    }

}

TEST_CASE("Campaign missions: each hand's fog adds the reveals of the hands that see it as Ally",
          "[content][mission][fog][kam-remake][slow]") {
    namespace fs = std::filesystem;
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    std::size_t missions = 0;
    std::size_t receivedPairs = 0; // ordered pairs X -> Y Ally where X reveals something Y does not by itself
    std::size_t oneSided = 0;      // ordered pairs X -> Y Ally with Y -> X Enemy
    for (const auto& entry :
         fs::recursive_directory_iterator(fs::path(std::getenv("KR_KAM_REMAKE_DIR")) / "Campaigns")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".map") {
            continue;
        }
        INFO(entry.path().string());
        std::string note;
        auto result = kr::content::loadMapFile(entry.path(), data->import.transitions, &rules, note);
        INFO(result.error);
        REQUIRE(result.ok());
        ++missions;
        // Each hand's own reveals come from the same mission with every alliance Enemy, built in full so the
        // start reveals after the initial stamps (`!CLEAR_UP`) are in it too. buildWorld() takes the terrain,
        // so the copy is made first.
        kr::content::OriginalMap alone = *result.map;
        for (kr::content::MissionAlliance& alliance : alone.alliances) {
            alliance.alliance = kr::sim::Alliance::Enemy;
        }
        kr::sim::World world =
            kr::content::buildWorld(*result.map, data->sim, 1, kr::content::testing::testLogger(), nullptr,
                                    kr::sim::FogMode::Dynamic);
        // Hands past the last one that owns a unit or takes part in an alliance neither see nor receive.
        std::uint8_t hands = 0;
        world.units().forEachAlive([&hands](kr::sim::EntityId<kr::sim::Unit>, const kr::sim::Unit& unit) {
            if (unit.owner < kr::sim::kMaxPlayers && unit.owner >= hands) {
                hands = static_cast<std::uint8_t>(unit.owner + 1);
            }
        });
        for (std::uint8_t x = 0; x < kr::sim::kMaxPlayers; ++x) {
            for (std::uint8_t y = 0; y < kr::sim::kMaxPlayers; ++y) {
                if (x != y && world.alliance(x, y) == kr::sim::Alliance::Ally) {
                    hands =
                        std::max({hands, static_cast<std::uint8_t>(x + 1), static_cast<std::uint8_t>(y + 1)});
                }
            }
        }
        const FogMasks shared = readFog(world, hands);

        std::array<std::uint32_t, kr::sim::kMaxPlayers>
            feeders{}; // per Y, itself and every X with X -> Y Ally
        for (std::uint8_t x = 0; x < kr::sim::kMaxPlayers; ++x) {
            for (std::uint8_t y = 0; y < kr::sim::kMaxPlayers; ++y) {
                if (x == y || world.alliance(x, y) == kr::sim::Alliance::Ally) {
                    feeders[y] = static_cast<std::uint32_t>(feeders[y] | (1U << x));
                }
                oneSided += x != y && world.alliance(x, y) == kr::sim::Alliance::Ally &&
                                    world.alliance(y, x) == kr::sim::Alliance::Enemy
                                ? 1
                                : 0;
            }
        }
        const kr::sim::World unallied = kr::content::buildWorld(
            alone, data->sim, 1, kr::content::testing::testLogger(), nullptr, kr::sim::FogMode::Dynamic);
        const FogMasks own = readFog(unallied, hands);

        for (std::uint8_t y = 0; y < hands; ++y) {
            std::size_t wrong = 0;
            std::uint32_t received = 0;
            for (std::size_t index = 0; index < own.visible.size(); ++index) {
                const bool visible = (own.visible[index] & feeders[y]) != 0;
                const bool explored = (own.explored[index] & feeders[y]) != 0;
                wrong += visible != (((shared.visible[index] >> y) & 1U) != 0) ? 1 : 0;
                wrong += explored != (((shared.explored[index] >> y) & 1U) != 0) ? 1 : 0;
                if (((own.visible[index] >> y) & 1U) == 0) {
                    received = static_cast<std::uint32_t>(received | (own.visible[index] & feeders[y]));
                }
            }
            INFO("hand " << int{y});
            CHECK(wrong == 0);
            for (; received != 0; received = static_cast<std::uint32_t>(received & (received - 1U))) {
                ++receivedPairs;
            }
        }
    }
    CHECK(missions > 0);
    CHECK(receivedPairs > 0);
    CHECK(oneSided > 0);
}
