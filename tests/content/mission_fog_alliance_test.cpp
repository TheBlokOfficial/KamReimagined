// Fog groups on the shipped campaign missions (ADR-0029): hands share one fog exactly when they are mutual
// Allies, so every mission must hold a mutual-Ally relation that is transitive (no one-sided or chained
// alliances), or a shared fog would not be a clean partition. fogShare is empty: no data defines it yet.
// Needs KR_KAM_REMAKE_DIR.
#include "scenario_support.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

TEST_CASE("Campaign missions: fog groups are the mutual-Ally cliques",
          "[content][mission][fog][kam-remake][slow]") {
    namespace fs = std::filesystem;
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const kr::content::MissionTerrainRules rules = kr::content::makeMissionRules(data->sim, data->import);
    std::size_t missions = 0;
    std::size_t sharedPairs = 0;
    std::size_t nonClique = 0; // per hand: its mutual-Ally component is not a clique (ADR-0029 flags these)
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
        const kr::sim::World world =
            kr::content::buildWorld(*result.map, data->sim, 1, nullptr, kr::sim::FogMode::Dynamic);
        // Mutual Ally is the sharing relation; a component of it that is not a clique (a chain, or an
        // alliance one side never returned) is split into one group per hand by FogState::start.
        std::array<std::uint32_t, kr::sim::kMaxPlayers> mutual{};
        for (std::uint8_t a = 0; a < kr::sim::kMaxPlayers; ++a) {
            for (std::uint8_t b = 0; b < kr::sim::kMaxPlayers; ++b) {
                if (a != b && world.alliance(a, b) == kr::sim::Alliance::Ally &&
                    world.alliance(b, a) == kr::sim::Alliance::Ally) {
                    mutual[a] |= 1U << b;
                }
            }
        }
        for (std::uint8_t a = 0; a < kr::sim::kMaxPlayers; ++a) {
            std::uint32_t component = 1U << a;
            for (std::uint32_t grown = 0; grown != component;) {
                grown = component;
                for (std::uint8_t h = 0; h < kr::sim::kMaxPlayers; ++h) {
                    component |= ((grown >> h) & 1U) != 0 ? mutual[h] : 0U;
                }
            }
            bool clique = true;
            for (std::uint8_t h = 0; h < kr::sim::kMaxPlayers; ++h) {
                clique = clique &&
                         (((component >> h) & 1U) == 0 || ((mutual[h] | (1U << h)) & component) == component);
            }
            nonClique += clique ? 0 : 1;
            for (std::uint8_t b = static_cast<std::uint8_t>(a + 1); b < kr::sim::kMaxPlayers; ++b) {
                INFO("hands " << int{a} << " and " << int{b});
                const bool together = clique && ((component >> b) & 1U) != 0;
                CHECK((world.fog().groupOf(a) == world.fog().groupOf(b)) == together);
                sharedPairs += together && ((mutual[a] >> b) & 1U) != 0 ? 1 : 0;
            }
        }
    }
    CHECK(missions > 0);
    CHECK(sharedPairs > 0);
    INFO("hands in a non-clique alliance component: " << nonClique);
}
