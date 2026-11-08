#pragma once

#include <kr/data/map_elements.hpp>
#include <kr/data/map_object_rules.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::core {
    class RandomStream;
}

namespace kr::sim {

    // A KaM Remake tree type (grass, yellow grass, dirt): 1 + the index of its data::SaplingSet.
    using TreeType = std::uint8_t;
    inline constexpr TreeType kNoTreeType = 0;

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

    // Tree stages and the ages that reach them (economy-g1-production.md T6-T8), and the objects a builder's
    // road removes (economy-g2-construction.md F2). Definitions, not state. Default: no species, so no
    // object is a tree and nothing grows, and no road removes an object.
    class TreeRules {
    public:
        // What felling a full tree leaves: `stump` and `fall` are 255 for an object that is no full stage.
        struct Felling {
            std::uint8_t stump = 255;
            std::uint8_t fall = 255;    // the falling animation object, drawn over the stump
            std::uint8_t fallTicks = 0; // the fall object's mapelem.dat frame count - 1
        };

        TreeRules() = default;
        // `elements` (mapelem.dat) give the fall objects' frame counts, the planting flags and WineOrCorn;
        // `objectRules` (map_objects.json, by object id) the KillByRoad rules.
        TreeRules(std::span<const data::TreeSpecies> species, const data::TreeAges& ages,
                  std::span<const data::SaplingSet> saplings,
                  std::span<const data::MapElement, data::kMapElementCount> elements,
                  const std::array<data::MapObjectRules, 256>& objectRules = {});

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

        // The tree type of four corner kinds (KaM Remake FindBestTreeType, economy-trees §1.5): that of the
        // first pair, in the order (0,1) (0,2) (0,3) (1,2) (1,3) (2,3), whose kinds give the same type.
        [[nodiscard]] TreeType treeTypeOf(const std::array<std::uint8_t, 4>& cornerKinds) const noexcept;
        // The sapling (age1 object) of a species of `type`, drawn with one below(). Precondition: `type` is
        // a type treeTypeOf returns, not kNoTreeType.
        [[nodiscard]] std::uint8_t pickSapling(TreeType type, core::RandomStream& random) const noexcept;
        // Trees and stumps: no sapling goes next to one (mapelem.dat DontPlantNear).
        [[nodiscard]] bool dontPlantNear(std::uint8_t object) const noexcept {
            return m_dontPlantNear[object];
        }
        [[nodiscard]] bool canBeRemoved(std::uint8_t object) const noexcept { return m_canBeRemoved[object]; }
        // A felled tree's stump: a woodcutter plants on these first (T5).
        [[nodiscard]] bool isStump(std::uint8_t object) const noexcept { return m_isStump[object]; }
        // A road laid on the tile removes a crop object (mapelem.dat WineOrCorn) at once, other objects
        // by their rule.
        [[nodiscard]] bool isWineOrCorn(std::uint8_t object) const noexcept { return m_wineOrCorn[object]; }
        [[nodiscard]] data::KillByRoad killByRoad(std::uint8_t object) const noexcept {
            return m_killByRoad[object];
        }

    private:
        std::array<std::uint8_t, 256> m_startAge{};
        std::array<std::uint8_t, 256> m_nextStage{}; // the next stage's object, where m_startAge != 0
        std::array<Felling, 256> m_felling{};        // by full-stage object
        data::TreeAges m_ages;
        std::array<TreeType, 256> m_treeType{};            // by terrain kind
        std::vector<std::vector<std::uint8_t>> m_saplings; // age1 objects, by tree type - 1
        std::array<bool, 256> m_dontPlantNear{};
        std::array<bool, 256> m_canBeRemoved{};
        std::array<bool, 256> m_isStump{};
        std::array<bool, 256> m_wineOrCorn{};
        std::array<data::KillByRoad, 256> m_killByRoad{};
    };

}
