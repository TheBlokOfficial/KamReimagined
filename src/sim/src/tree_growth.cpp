#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/tree_growth.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>

namespace kr::sim {

    TreeRules::TreeRules(std::span<const data::TreeSpecies> species, const data::TreeAges& ages,
                         std::span<const data::SaplingSet> saplings,
                         std::span<const data::MapElement, data::kMapElementCount> elements,
                         const std::array<data::MapObjectRules, 256>& objectRules)
        : m_ages(ages) {
        for (std::size_t object = 0; object < m_killByRoad.size(); ++object) {
            m_killByRoad[object] = objectRules[object].killByRoad;
            m_wineOrCorn[object] = object < elements.size() && elements[object].wineOrCorn;
        }
        for (const data::SaplingSet& set : saplings) {
            std::vector<std::uint8_t>& objects = m_saplings.emplace_back();
            for (const std::uint8_t kind : set.kinds) {
                m_treeType[kind] = static_cast<TreeType>(m_saplings.size());
            }
            for (const std::uint8_t index : set.species) {
                objects.push_back(species[index].age1);
            }
        }
        for (std::size_t object = 0; object < elements.size(); ++object) {
            m_dontPlantNear[object] = elements[object].dontPlantNear;
            m_canBeRemoved[object] = elements[object].canBeRemoved;
        }
        // In stage order, so the later stage wins for a shared object (KM_Terrain.pas:535-538).
        for (const data::TreeSpecies& tree : species) {
            const std::uint8_t frames = elements[tree.fall].frameCount;
            m_felling[tree.full] = {.stump = tree.stump,
                                    .fall = tree.fall,
                                    .fallTicks = static_cast<std::uint8_t>(frames == 0 ? 0 : frames - 1)};
            if (tree.stump != 255) {
                m_isStump[tree.stump] = true;
            }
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

    TreeType TreeRules::treeTypeOf(const std::array<std::uint8_t, 4>& cornerKinds) const noexcept {
        for (std::size_t first = 0; first < cornerKinds.size(); ++first) {
            const TreeType type = m_treeType[cornerKinds[first]];
            for (std::size_t second = first + 1; second < cornerKinds.size(); ++second) {
                if (type != kNoTreeType && type == m_treeType[cornerKinds[second]]) {
                    return type;
                }
            }
        }
        return kNoTreeType;
    }

    std::uint8_t TreeRules::pickSapling(TreeType type, core::RandomStream& random) const noexcept {
        const std::vector<std::uint8_t>& objects = m_saplings[type - 1U];
        return objects[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(objects.size())))];
    }

    // Corners of a tile's planting vertex: the tile's own vertex kinds for now (KaM Remake reads them from
    // the tile id's corners), kept here alone so the source can change.
    TreeType World::treeTypeAt(TilePos tile) const noexcept {
        return m_treeRules.treeTypeOf({static_cast<std::uint8_t>(terrain().kindAt(tile.x, tile.y)),
                                       static_cast<std::uint8_t>(terrain().kindAt(tile.x + 1, tile.y)),
                                       static_cast<std::uint8_t>(terrain().kindAt(tile.x + 1, tile.y + 1)),
                                       static_cast<std::uint8_t>(terrain().kindAt(tile.x, tile.y + 1))});
    }

    // KaM Remake TileGoodToPlantTree (KM_Terrain.pas:1287-1355) and the walk reach of FindTree.
    bool World::canPlantAt(TilePos tile, AreaId area) const noexcept {
        // Not on the top or left edge; the bottom and right ones are fine.
        if (tile.x < 1 || tile.y < 1 || !terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        const auto roadLike = [this](std::int32_t x, std::int32_t y) {
            const TileOverlay overlay = terrain().overlayAt(x, y);
            return overlay == TileOverlay::Dig4 || overlay == TileOverlay::Road;
        };
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                const std::int32_t x = tile.x + dx;
                const std::int32_t y = tile.y + dy;
                if ((dx == 0 && dy == 0) || !terrain().containsTile(x, y)) {
                    continue;
                }
                if (m_treeRules.dontPlantNear(terrain().objectAt(x, y)) ||
                    (dx <= 0 && dy <= 0 && (terrain().lockAt(x, y) != TileLock::None || roadLike(x, y)))) {
                    return false;
                }
            }
        }
        // A tree on a vertex where only the NW-SE diagonal is walkable could trap the woodcutter or close a
        // narrow path.
        const auto walk = [this](std::int32_t x, std::int32_t y) {
            return m_terrainState.passability().passable(x, y, Passability::Walk);
        };
        if (walk(tile.x, tile.y) && walk(tile.x - 1, tile.y - 1) && !walk(tile.x, tile.y - 1) &&
            !walk(tile.x - 1, tile.y)) {
            return false;
        }
        // The Wolf passability is the Remake's TileIsSoil with CheckHeightPass(hpWalking).
        const std::uint8_t object = terrain().objectAt(tile.x, tile.y);
        return terrain().lockAt(tile.x, tile.y) == TileLock::None && !roadLike(tile.x, tile.y) &&
               (object == Terrain::kNoObject || m_treeRules.canBeRemoved(object)) &&
               m_terrainState.passability().passable(tile.x, tile.y, Passability::Wolf) &&
               treeTypeAt(tile) != kNoTreeType && walk(tile.x, tile.y) &&
               m_terrainState.passability().walkConnectAt(tile.x, tile.y, Passability::Walk) == area;
    }

    std::uint8_t World::pickSapling(EntityId<Unit> id, TreeType type) const noexcept {
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::SaplingSpecies),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        return m_treeRules.pickSapling(type, random);
    }

    void World::deriveTrees() {
        m_trees.clear();
        const auto tiles = static_cast<std::uint32_t>(terrain().objects().size());
        for (std::uint32_t tile = 0; tile < tiles; ++tile) {
            if (const std::uint8_t age = m_treeRules.startAge(terrain().objects()[tile]); age != 0) {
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

    void World::setTreeObject(std::uint32_t tile, std::uint8_t object, TerrainDirty& dirty) noexcept {
        const auto x = static_cast<std::int32_t>(tile % static_cast<std::uint32_t>(terrain().width()));
        const auto y = static_cast<std::int32_t>(tile / static_cast<std::uint32_t>(terrain().width()));
        const std::uint8_t before = terrain().objectAt(x, y);
        if (object == before) {
            return;
        }
        m_terrainState.legacyTerrain().setTileObject(x, y, object);
        // Only a passability change costs the cache an update (and a whole-map relabel).
        if (passabilityRules().allBlocked(before) != passabilityRules().allBlocked(object) ||
            passabilityRules().diagonalBlocked(before) != passabilityRules().diagonalBlocked(object)) {
            dirty.include(x, y, TerrainDirtyMask::Object);
        }
    }

    void World::growTrees(TerrainDirty& dirty) {
        std::erase_if(m_growthWheel[m_tick % kTreeGrowthPeriod], [this, &dirty](std::uint32_t tile) {
            const auto tree = std::ranges::lower_bound(m_trees, tile, {}, &TreeAge::tile);
            ++tree->age;
            setTreeObject(tile, m_treeRules.grownObject(terrain().objects()[tile], tree->age), dirty);
            return tree->age >= m_treeRules.fullAge();
        });
    }

    bool World::fellTree(TilePos tile) {
        if (!terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        const auto index = static_cast<std::uint32_t>(tile.y * terrain().width() + tile.x);
        const auto tree = std::ranges::lower_bound(m_trees, index, {}, &TreeAge::tile);
        const TreeRules::Felling& felling = m_treeRules.felling(terrain().objects()[index]);
        if (tree == m_trees.end() || tree->tile != index || tree->age < m_treeRules.fullAge() ||
            felling.stump == 255) {
            return false;
        }
        // A full tree is off the growth wheel already.
        m_trees.erase(tree);
        setTreeObject(index, felling.stump, m_terrainState.legacyPending());
        m_fallingTrees.push_back(
            {.tile = index, .dueTick = m_tick + felling.fallTicks, .stump = felling.stump});
        m_events.emplace_back(TreeFelled{.tile = tile, .fall = felling.fall});
        return true;
    }

    bool World::plantTree(TilePos tile, std::uint8_t sapling) {
        if (!terrain().containsTile(tile.x, tile.y) || !m_treeRules.isSapling(sapling)) {
            return false;
        }
        const auto index = static_cast<std::uint32_t>(tile.y * terrain().width() + tile.x);
        const auto tree = std::ranges::lower_bound(m_trees, index, {}, &TreeAge::tile);
        if (tree != m_trees.end() && tree->tile == index) {
            return false;
        }
        m_trees.insert(tree, {.tile = index, .age = m_treeRules.plantAge()});
        if (m_treeRules.plantAge() < m_treeRules.fullAge()) {
            auto& bucket = m_growthWheel[index % kTreeGrowthPeriod];
            bucket.insert(std::ranges::lower_bound(bucket, index), index);
        }
        setTreeObject(index, sapling, m_terrainState.legacyPending());
        return true;
    }

    // KaM Remake ChopTree (KM_Terrain.pas:3255-3292): the stump blocks no entrance, the tile directly under
    // one or SE of it, checked when the fall ends.
    void World::updateFallingTrees(TerrainDirty& dirty) {
        std::erase_if(m_fallingTrees, [this, &dirty](const FallingTree& falling) {
            if (falling.dueTick > m_tick) {
                return false;
            }
            const auto width = static_cast<std::uint32_t>(terrain().width());
            const auto x = static_cast<std::int32_t>(falling.tile % width);
            const auto y = static_cast<std::int32_t>(falling.tile / width);
            const auto entranceAt = [this](TilePos entrance) {
                const House* house = m_houses.get(houseAt(entrance));
                return house != nullptr && house->y == entrance.y &&
                       house->x + m_houseTypes.types[house->type].entranceOffsetX() == entrance.x;
            };
            if (terrain().objects()[falling.tile] == falling.stump &&
                (entranceAt({x - 1, y - 1}) || entranceAt({x, y - 1}))) {
                setTreeObject(falling.tile, Terrain::kNoObject, dirty);
            }
            return true;
        });
    }

}
