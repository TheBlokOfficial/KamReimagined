#pragma once

#include <kr/data/map_object_rules.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace kr::sim {

    // A tree on tile index `tile` (row-major) grows once every kTreeGrowthPeriod ticks, in the tick whose
    // number mod the period equals `tile` mod the period (KaM Remake's terrain pace, terrain-pace §5).
    inline constexpr std::uint32_t kTreeGrowthPeriod = 200;

    // One tree of the world: its tile index and its age in growth steps (economy-g1-production.md T9).
    struct TreeAge {
        std::uint32_t tile = 0;
        std::uint8_t age = 0;

        friend bool operator==(const TreeAge&, const TreeAge&) = default;
    };

    // Tree stages and the ages that reach them (economy-g1-production.md T7, T8). Definitions, not state.
    // Default: no species, so no object is a tree and nothing grows.
    class TreeRules {
    public:
        TreeRules() = default;
        TreeRules(std::span<const data::TreeSpecies> species, const data::TreeAges& ages);

        // The age a tree placed by the map as `object` starts at, 0 when `object` is no growing or full
        // stage. An object of two stages (age3 == full) takes the later, as does one shared by two species.
        [[nodiscard]] std::uint8_t startAge(std::uint8_t object) const noexcept { return m_startAge[object]; }
        // The object of a tree of `object` that has just reached `age`.
        [[nodiscard]] std::uint8_t grownObject(std::uint8_t object, std::uint8_t age) const noexcept;
        // Trees younger than this grow.
        [[nodiscard]] std::uint8_t fullAge() const noexcept { return m_ages.full; }

    private:
        std::array<std::uint8_t, 256> m_startAge{};
        std::array<std::uint8_t, 256> m_nextStage{}; // the next stage's object, where m_startAge != 0
        data::TreeAges m_ages;
    };

}
