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

    VertexState Stroke::vertex(std::int32_t x, std::int32_t y) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        return {.height = terrain.heightAt(x, y), .kind = static_cast<std::uint8_t>(terrain.kindAt(x, y))};
    }

    void Stroke::setTile(std::int32_t x, std::int32_t y, const TileState& state) {
        const TileState before = tile(x, y);
        if (before == state) {
            return;
        }
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.tileIndex(x, y));
        if (m_tileIndex.try_emplace(index, m_edit.tiles.size()).second) {
            m_edit.tiles.push_back({.tile = index, .before = before, .after = {}});
        }
        write(x, y, state);
    }

    void Stroke::setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) {
        const VertexState before = vertex(x, y);
        if (before.height == height) {
            return;
        }
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.vertexIndex(x, y));
        if (m_vertexIndex.try_emplace(index, m_edit.vertices.size()).second) {
            m_edit.vertices.push_back({.vertex = index, .before = before, .after = {}});
        }
        writeVertex(x, y, {.height = height, .kind = before.kind});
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

    void Stroke::writeVertex(std::int32_t x, std::int32_t y, const VertexState& state) {
        sim::Terrain& terrain = m_data->map.terrain;
        const VertexState before = vertex(x, y);
        sim::TerrainDirtyMask mask = sim::TerrainDirtyMask::None;
        if (before.height != state.height) {
            terrain.setVertexHeight(x, y, state.height);
            mask |= sim::TerrainDirtyMask::Height;
        }
        if (before.kind != state.kind) {
            terrain.setVertexKind(x, y, static_cast<sim::TerrainKind>(state.kind));
            mask |= sim::TerrainDirtyMask::Kind;
        }
        if (mask != sim::TerrainDirtyMask::None) {
            m_change.terrain.include(x, y, mask);
        }
    }

    void Stroke::apply(const Edit& edit, bool redo) {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        const auto vertexWidth = width + 1;
        // Vertices first: a kind write clears the base override and mine sites of the tiles around it.
        for (const VertexChange& change : edit.vertices) {
            writeVertex(static_cast<std::int32_t>(change.vertex % vertexWidth),
                        static_cast<std::int32_t>(change.vertex / vertexWidth),
                        redo ? change.after : change.before);
        }
        for (const TileChange& change : edit.tiles) {
            write(static_cast<std::int32_t>(change.tile % width),
                  static_cast<std::int32_t>(change.tile / width), redo ? change.after : change.before);
        }
    }

    Edit Stroke::takeEdit() {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        const auto vertexWidth = width + 1;
        // Read from the terrain, so that what a later write cleared as a side effect is included.
        for (VertexChange& change : m_edit.vertices) {
            change.after = vertex(static_cast<std::int32_t>(change.vertex % vertexWidth),
                                  static_cast<std::int32_t>(change.vertex / vertexWidth));
        }
        for (TileChange& change : m_edit.tiles) {
            change.after = tile(static_cast<std::int32_t>(change.tile % width),
                                static_cast<std::int32_t>(change.tile / width));
        }
        std::erase_if(m_edit.vertices,
                      [](const VertexChange& change) { return change.before == change.after; });
        std::erase_if(m_edit.tiles, [](const TileChange& change) { return change.before == change.after; });
        m_tileIndex.clear();
        m_vertexIndex.clear();
        return std::exchange(m_edit, {});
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
        // Playable alone, so a test match on it has the goals of a single map.
        content::MapDocument document{.map = std::move(map)};
        document.meta.playableAsSp = true;
        return EditorDocument(std::move(document), rules);
    }

    Stroke& EditorDocument::beginStroke() {
        assert(!m_stroke && "EditorDocument: a stroke is already open");
        m_stroke.emplace(Stroke(m_data, m_rules));
        return *m_stroke;
    }

    Change EditorDocument::cancelStroke() {
        if (!m_stroke) {
            return {};
        }
        m_stroke->apply(m_stroke->m_edit, false);
        const Change change = m_stroke->takeChange();
        m_stroke.reset();
        return change;
    }

}
