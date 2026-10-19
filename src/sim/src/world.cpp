#include <kr/core/state_hasher.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <utility>

namespace kr::sim {

    World::World(Terrain terrain) : m_terrain(std::move(terrain)) {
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

    void World::hashState(core::StateHasher& hasher) const noexcept {
        hasher.add(m_tick);
        m_terrain.hashState(hasher);
    }

}
