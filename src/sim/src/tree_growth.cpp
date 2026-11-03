#include <kr/sim/tree_growth.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>

namespace kr::sim {

    TreeRules::TreeRules(std::span<const data::TreeSpecies> species, const data::TreeAges& ages)
        : m_ages(ages) {
        // In stage order, so the later stage wins for a shared object (KM_Terrain.pas:535-538).
        for (const data::TreeSpecies& tree : species) {
            const std::array<std::uint8_t, 4> objects{tree.age1, tree.age2, tree.age3, tree.full};
            const std::array<std::uint8_t, 4> starts{ages.age1, ages.age2, ages.age3, ages.full};
            for (std::size_t stage = 0; stage < objects.size(); ++stage) {
                m_startAge[objects[stage]] = starts[stage];
                m_nextStage[objects[stage]] = objects[std::min(stage + 1, objects.size() - 1)];
            }
        }
    }

    std::uint8_t TreeRules::grownObject(std::uint8_t object, std::uint8_t age) const noexcept {
        const bool newStage = age == m_ages.age2 || age == m_ages.age3 || age == m_ages.full;
        return newStage && m_startAge[object] != 0 ? m_nextStage[object] : object;
    }

    void World::deriveTrees() {
        m_trees.clear();
        const auto tiles = static_cast<std::uint32_t>(m_terrain.objects().size());
        for (std::uint32_t tile = 0; tile < tiles; ++tile) {
            if (const std::uint8_t age = m_treeRules.startAge(m_terrain.objects()[tile]); age != 0) {
                m_trees.push_back({tile, age});
            }
        }
    }

    void World::rebuildGrowthWheel() {
        for (auto& bucket : m_growthWheel) {
            bucket.clear();
        }
        for (const TreeAge& tree : m_trees) {
            if (tree.age < m_treeRules.fullAge()) {
                m_growthWheel[tree.tile % kTreeGrowthPeriod].push_back(tree.tile);
            }
        }
    }

    void World::growTrees(TerrainDirty& dirty) {
        std::erase_if(m_growthWheel[m_tick % kTreeGrowthPeriod], [this, &dirty](std::uint32_t tile) {
            const auto tree = std::ranges::lower_bound(m_trees, tile, {}, &TreeAge::tile);
            ++tree->age;
            const auto x = static_cast<std::int32_t>(tile % static_cast<std::uint32_t>(m_terrain.width()));
            const auto y = static_cast<std::int32_t>(tile / static_cast<std::uint32_t>(m_terrain.width()));
            const std::uint8_t before = m_terrain.objectAt(x, y);
            const std::uint8_t after = m_treeRules.grownObject(before, tree->age);
            if (after != before) {
                m_terrain.setTileObject(x, y, after);
                // Only a passability change costs the cache an update (and a whole-map relabel).
                if (m_passabilityRules.allBlocked(before) != m_passabilityRules.allBlocked(after) ||
                    m_passabilityRules.diagonalBlocked(before) != m_passabilityRules.diagonalBlocked(after)) {
                    dirty.include(x, y, TerrainDirtyMask::Object);
                }
            }
            return tree->age >= m_treeRules.fullAge();
        });
    }

}
