#include <kr/content/match_assembly.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <cassert>
#include <utility>

namespace kr::mapdoc {

    TileState Stroke::tile(std::int32_t x, std::int32_t y) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        return {.object = terrain.objectAt(x, y),
                .overlay = static_cast<std::uint8_t>(terrain.overlayAt(x, y)),
                .lock = static_cast<std::uint8_t>(terrain.lockAt(x, y)),
                .tileBase = terrain.tileBaseAt(x, y),
                .mineSite = terrain.mineSiteAt(x, y),
                .deposit = terrain.depositAt(x, y)};
    }

    void Stroke::setTile(std::int32_t x, std::int32_t y, const TileState& state) {
        const TileState before = tile(x, y);
        if (before == state) {
            return;
        }
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.tileIndex(x, y));
        const auto [entry, added] = m_index.try_emplace(index, m_tiles.size());
        if (added) {
            m_tiles.push_back({.tile = index, .before = before, .after = state});
        } else {
            m_tiles[entry->second].after = state;
        }
        write(x, y, state);
    }

    void Stroke::write(std::int32_t x, std::int32_t y, const TileState& state) {
        sim::Terrain& terrain = m_data->map.terrain;
        const TileState before = tile(x, y);
        sim::TerrainDirtyMask mask = sim::TerrainDirtyMask::None;
        if (before.object != state.object) {
            terrain.setTileObject(x, y, state.object);
            mask |= sim::TerrainDirtyMask::Object;
        }
        if (before.overlay != state.overlay) {
            terrain.setTileOverlay(x, y, static_cast<sim::TileOverlay>(state.overlay));
            mask |= sim::TerrainDirtyMask::Overlay;
        }
        if (before.lock != state.lock || before.tileBase != state.tileBase ||
            before.mineSite != state.mineSite) {
            terrain.setTileLock(x, y, static_cast<sim::TileLock>(state.lock));
            terrain.setTileBase(x, y, state.tileBase);
            terrain.setMineSite(x, y, state.mineSite);
            mask |= sim::TerrainDirtyMask::Lock;
        }
        if (before.deposit != state.deposit) {
            terrain.setDeposit(x, y, state.deposit);
            mask |= sim::TerrainDirtyMask::Deposit;
        }
        if (mask != sim::TerrainDirtyMask::None) {
            m_change.terrain.include(x, y, mask);
        }
    }

    void Stroke::revert() {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        for (const TileChange& change : m_tiles) {
            write(static_cast<std::int32_t>(change.tile % width),
                  static_cast<std::int32_t>(change.tile / width), change.before);
        }
    }

    Change Stroke::takeChange() {
        m_data->map.terrain.clearTileWrites();
        m_data->map.terrain.clearVertexWrites();
        return std::exchange(m_change, {});
    }

    EditorDocument::EditorDocument(content::MapDocument data, const EditRules& rules)
        : m_data(std::move(data)), m_rules(rules) {
    }

    EditorDocument EditorDocument::flat(std::int32_t width, std::int32_t height, const EditRules& rules) {
        content::OriginalMap map{.terrain = sim::Terrain(width, height),
                                 .look = {},
                                 .houses = {},
                                 .playerColors = content::defaultPlayerColors(rules.import),
                                 .units = {},
                                 .groups = {},
                                 .groupOrders = {},
                                 .alliances = {},
                                 .houseLocks = {},
                                 .fields = {}};
        return EditorDocument(content::MapDocument{.map = std::move(map)}, rules);
    }

    Stroke& EditorDocument::beginStroke() {
        assert(!m_stroke && "EditorDocument: a stroke is already open");
        m_stroke.emplace(Stroke(m_data, m_rules));
        return *m_stroke;
    }

    void EditorDocument::endStroke() {
        m_stroke.reset();
    }

    Change EditorDocument::cancelStroke() {
        if (!m_stroke) {
            return {};
        }
        m_stroke->revert();
        const Change change = m_stroke->takeChange();
        m_stroke.reset();
        return change;
    }

}
