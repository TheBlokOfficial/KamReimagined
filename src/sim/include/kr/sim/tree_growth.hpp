#pragma once

#include <kr/data/map_elements.hpp>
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

    // A pending stump of a felled tree (economy-g1-production.md T6): in tick `dueTick` its fall animation
    // ends and the stump vanishes if it lies under a house entrance or SE of one (economy-trees §2.2).
    struct FallingTree {
        std::uint32_t tile = 0;
        std::uint32_t dueTick = 0;
        std::uint8_t stump = 0; // the tile no longer holding it means the stump is gone already

        friend bool operator==(const FallingTree&, const FallingTree&) = default;
    };

    // Tree stages and the ages that reach them (economy-g1-production.md T6-T8). Definitions, not state.
    // Default: no species, so no object is a tree and nothing grows.
    class TreeRules {
    public:
        // What felling a full tree leaves: `stump` and `fall` are 255 for an object that is no full stage.
        struct Felling {
            std::uint8_t stump = 255;
            std::uint8_t fall = 255;    // the falling animation object, drawn over the stump
            std::uint8_t fallTicks = 0; // the fall object's mapelem.dat frame count - 1
        };

        TreeRules() = default;
        // `elements` (mapelem.dat) give the fall objects' frame counts.
        TreeRules(std::span<const data::TreeSpecies> species, const data::TreeAges& ages,
                  std::span<const data::MapElement, data::kMapElementCount> elements);

        // The age a tree placed by the map as `object` starts at, 0 when `object` is no growing or full
        // stage. An object of two stages (age3 == full) takes the later, as does one shared by two species.
        [[nodiscard]] std::uint8_t startAge(std::uint8_t object) const noexcept { return m_startAge[object]; }
        // The object of a tree of `object` that has just reached `age`.
        [[nodiscard]] std::uint8_t grownObject(std::uint8_t object, std::uint8_t age) const noexcept;
        // Trees younger than this grow.
        [[nodiscard]] std::uint8_t fullAge() const noexcept { return m_ages.full; }
        // A planted tree starts as an age1 object at this age.
        [[nodiscard]] std::uint8_t plantAge() const noexcept { return m_ages.age1; }
        [[nodiscard]] bool isSapling(std::uint8_t object) const noexcept {
            return m_startAge[object] != 0 && m_startAge[object] == m_ages.age1;
        }
        [[nodiscard]] const Felling& felling(std::uint8_t object) const noexcept { return m_felling[object]; }

    private:
        std::array<std::uint8_t, 256> m_startAge{};
        std::array<std::uint8_t, 256> m_nextStage{}; // the next stage's object, where m_startAge != 0
        std::array<Felling, 256> m_felling{};        // by full-stage object
        data::TreeAges m_ages;
    };

}
