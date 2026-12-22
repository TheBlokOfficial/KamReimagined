#include <kr/sim/terrain_state.hpp>

#include <cassert>
#include <utility>

namespace kr::sim {

    TerrainState::TerrainState(Terrain terrain, PassabilityRules rules)
        : m_terrain(std::move(terrain)), m_rules(std::move(rules)) {
    }

    bool TerrainState::setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept {
        if (m_terrain.heightAt(x, y) == height) {
            return false;
        }
        m_terrain.setVertexHeight(x, y, height);
        m_pending.include(x, y, TerrainDirtyMask::Height);
        return true;
    }

    bool TerrainState::setKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept {
        if (m_terrain.kindAt(x, y) == kind) {
            return false;
        }
        m_terrain.setVertexKind(x, y, kind);
        m_pending.include(x, y, TerrainDirtyMask::Kind);
        return true;
    }

    bool TerrainState::setOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept {
        if (m_terrain.overlayAt(x, y) == overlay) {
            return false;
        }
        m_terrain.setTileOverlay(x, y, overlay);
        m_pending.include(x, y, TerrainDirtyMask::Overlay);
        return true;
    }

    bool TerrainState::setRoadOwner(std::int32_t x, std::int32_t y, std::uint8_t owner) noexcept {
        if (m_terrain.roadOwnerAt(x, y) == owner) {
            return false;
        }
        m_terrain.setRoadOwner(x, y, owner);
        return true;
    }

    bool TerrainState::setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept {
        if (m_terrain.depositAt(x, y) == deposit) {
            return false;
        }
        m_terrain.setDeposit(x, y, deposit);
        m_pending.include(x, y, TerrainDirtyMask::Deposit);
        return true;
    }

    bool TerrainState::setGround(std::int32_t x, std::int32_t y, TerrainKind ground) noexcept {
        if (m_terrain.groundAt(x, y) == ground) {
            return false;
        }
        m_terrain.setVertexGround(x, y, ground);
        return true;
    }

    bool TerrainState::setTarget(std::int32_t x, std::int32_t y, std::uint8_t target) noexcept {
        if (m_terrain.targetAt(x, y) == target) {
            return false;
        }
        m_terrain.setVertexTarget(x, y, target);
        return true;
    }

    void TerrainState::markField(std::int32_t x, std::int32_t y) noexcept {
        m_pending.include(x, y, TerrainDirtyMask::Field);
    }

    void TerrainState::setCropField(std::uint32_t tile, bool crop) noexcept {
        m_passability.setCropField(tile, crop);
    }

    bool TerrainState::setTreeObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept {
        const std::uint8_t before = m_terrain.objectAt(x, y);
        if (before == object) {
            return false;
        }
        m_terrain.setTileObject(x, y, object);
        // A growth stage that blocks the same way leaves passability and the logistics as they are.
        if (m_rules.allBlocked(before) != m_rules.allBlocked(object) ||
            m_rules.diagonalBlocked(before) != m_rules.diagonalBlocked(object)) {
            m_pending.include(x, y, TerrainDirtyMask::Object);
        }
        return true;
    }

    bool TerrainState::setObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept {
        if (m_terrain.objectAt(x, y) == object) {
            return false;
        }
        m_terrain.setTileObject(x, y, object);
        m_report.include(x, y, TerrainDirtyMask::Object);
        return true;
    }

    bool TerrainState::setLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept {
        if (m_terrain.lockAt(x, y) == lock) {
            return false;
        }
        m_terrain.setTileLock(x, y, lock);
        m_report.include(x, y, TerrainDirtyMask::Lock);
        return true;
    }

    bool TerrainState::setTileBase(std::int32_t x, std::int32_t y, std::uint8_t base) noexcept {
        if (m_terrain.tileBaseAt(x, y) == base) {
            return false;
        }
        m_terrain.setTileBase(x, y, base);
        m_report.include(x, y, TerrainDirtyMask::Lock);
        return true;
    }

    bool TerrainState::setMineSite(std::int32_t x, std::int32_t y, std::uint8_t site) noexcept {
        if (m_terrain.mineSiteAt(x, y) == site) {
            return false;
        }
        m_terrain.setMineSite(x, y, site);
        m_report.include(x, y, TerrainDirtyMask::Lock);
        return true;
    }

    bool TerrainState::settle() {
        if (m_pending.empty()) {
            return false;
        }
        // A vertex is a corner of the four tiles around it.
        const VertexRect& rect = m_pending.rect;
        settleNow(TileRect{rect.x0 - 1, rect.y0 - 1, rect.x1, rect.y1});
        m_report.include(m_pending);
        m_pending = {};
        return true;
    }

    void TerrainState::settleNow(TileRect rect) {
        m_passability.update(m_terrain, m_rules, rect);
    }

    void TerrainState::rebuild(std::span<const std::uint32_t> cropTiles) {
        m_passability.rebuild(m_terrain, m_rules, HeightScale::Terrain, cropTiles);
    }

    void TerrainState::clearJournals() noexcept {
        m_terrain.clearTileWrites();
        m_terrain.clearVertexWrites();
    }

    void TerrainState::publishReport() noexcept {
        assert(m_pending.empty() && "TerrainState: publishing with unsettled changes");
        m_reported = m_report;
        m_report = {};
    }

    void TerrainState::publishAll() noexcept {
        m_reported = TerrainDirty{.rect = {0, 0, m_terrain.vertexWidth(), m_terrain.vertexHeight()},
                                  .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind |
                                          TerrainDirtyMask::Overlay};
    }

    TerrainDirty TerrainState::commit() noexcept {
        publishReport();
        clearJournals();
        return m_reported;
    }

}
