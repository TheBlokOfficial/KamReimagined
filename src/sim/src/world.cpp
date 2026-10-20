#include <kr/core/archive.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace kr::sim {

    namespace {

        // Calls `visit(x, y)` for every tile of `plan` at house position (x, y) that lies inside `terrain`.
        template <class Visit>
        void forEachPlanTile(const Terrain& terrain, const data::HousePlan& plan, std::int32_t x,
                             std::int32_t y, Visit&& visit) {
            for (std::size_t row = 0; row < data::kHousePlanSize; ++row) {
                for (std::size_t column = 0; column < data::kHousePlanSize; ++column) {
                    const std::int32_t tileX = x + static_cast<std::int32_t>(column) -
                                               static_cast<std::int32_t>(data::kHousePlanPositionColumn);
                    const std::int32_t tileY = y + static_cast<std::int32_t>(row) -
                                               static_cast<std::int32_t>(data::kHousePlanPositionRow);
                    if (plan[row][column] != data::HousePlanTile::None &&
                        terrain.containsTile(tileX, tileY)) {
                        visit(tileX, tileY);
                    }
                }
            }
        }

        // The invariants insertBuiltHouse keeps, for a loaded world: known types, owners below kMaxPlayers,
        // and House locks on exactly the plan tiles of the houses.
        bool housesMatchTerrain(const Terrain& terrain, const Pool<House>& houses,
                                const data::HouseTypeTable& types) {
            bool valid = true;
            std::vector<std::uint8_t> planned(terrain.locks().size(), 0);
            houses.forEach([&](EntityId<House>, const House& house) {
                if (house.type >= types.types.size() || house.owner >= kMaxPlayers) {
                    valid = false;
                    return;
                }
                forEachPlanTile(
                    terrain, types.types[house.type].plan, house.x, house.y,
                    [&](std::int32_t x, std::int32_t y) { planned[terrain.tileIndex(x, y)] = 1; });
            });
            const std::span<const std::uint8_t> locks = terrain.locks();
            for (std::size_t i = 0; valid && i < locks.size(); ++i) {
                valid = (locks[i] == static_cast<std::uint8_t>(TileLock::House)) == (planned[i] != 0);
            }
            return valid;
        }

    }

    World::World(Terrain terrain, data::HouseTypeTable houseTypes)
        : m_terrain(std::move(terrain)), m_houseTypes(std::move(houseTypes)) {
    }

    EntityId<House> World::insertBuiltHouse(std::uint8_t type, std::uint8_t owner, std::int32_t x,
                                            std::int32_t y) {
        if (type >= m_houseTypes.types.size() || owner >= kMaxPlayers) {
            return {};
        }
        const EntityId<House> id = m_houses.create(House{.type = type, .owner = owner, .x = x, .y = y});
        if (id.empty()) {
            return id;
        }
        forEachPlanTile(m_terrain, m_houseTypes.types[type].plan, x, y,
                        [this](std::int32_t tileX, std::int32_t tileY) {
                            m_terrain.setTileLock(tileX, tileY, TileLock::House);
                        });
        return id;
    }

    void World::enqueue(const Command& command) {
        m_pending.push_back(command);
    }

    void World::tick() {
        ++m_tick;

        // Commands run last in the tick (ADR-0002, point 2, phase 8); there are no earlier phases yet.
        TerrainDirty dirty;
        for (const Command& command : m_pending) {
            std::visit([this, &dirty](const auto& c) { apply(c, dirty); }, command);
        }
        m_pending.clear();
        m_lastTerrainDirty = dirty;
    }

    void World::apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept {
        // Any uint8 height is in range (Terrain::kMaxHeight = 255), so only the position is checked.
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        writeHeight(command.x, command.y, command.height, dirty);
    }

    void World::apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        // int64 so that extreme deltas cannot overflow before the clamp.
        const std::int64_t target = std::int64_t{m_terrain.heightAt(command.x, command.y)} + command.delta;
        const auto clamped =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(target, 0, Terrain::kMaxHeight));
        writeHeight(command.x, command.y, clamped, dirty);
    }

    void World::apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y) ||
            !isValidTerrainKind(static_cast<std::uint8_t>(command.kind))) {
            return;
        }
        if (m_terrain.kindAt(command.x, command.y) == command.kind) {
            return;
        }
        m_terrain.setVertexKind(command.x, command.y, command.kind);
        dirty.include(command.x, command.y, TerrainDirtyMask::Kind);
    }

    // A write that leaves the value unchanged is not reported, so consumers never rebuild for no-op edits.
    void World::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height,
                            TerrainDirty& dirty) noexcept {
        if (m_terrain.heightAt(x, y) == height) {
            return;
        }
        m_terrain.setVertexHeight(x, y, height);
        dirty.include(x, y, TerrainDirtyMask::Height);
    }

    template <class Ar, class Self> void World::visitFields(Ar& ar, Self& self) {
        ar.marker("world");
        ar.value(self.m_tick);
        Terrain::visit(ar, self.m_terrain);
        if (!ar.ok()) {
            return;
        }
        Pool<House>::visit(ar, self.m_houses);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                ar.check(housesMatchTerrain(self.m_terrain, self.m_houses, self.m_houseTypes));
            }
        }
    }

    template <class Ar, class Self> void World::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            World loaded(Terrain(1, 1), self.m_houseTypes);
            visitFields(ar, loaded);
            if (ar.ok()) {
                // Every vertex may differ from what consumers built before the load.
                const Terrain& terrain = loaded.m_terrain;
                loaded.m_lastTerrainDirty =
                    TerrainDirty{.rect = {0, 0, terrain.vertexWidth(), terrain.vertexHeight()},
                                 .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind};
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void World::visit<core::SaveArchive, const World>(core::SaveArchive&, const World&);
    template void World::visit<core::LoadArchive, World>(core::LoadArchive&, World&);
    template void World::visit<core::HashArchive, const World>(core::HashArchive&, const World&);

    void World::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }

}
