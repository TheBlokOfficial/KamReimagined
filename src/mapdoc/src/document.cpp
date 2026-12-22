#include "teams.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <array>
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
        return {.height = terrain.heightAt(x, y),
                .kind = static_cast<std::uint8_t>(terrain.kindAt(x, y)),
                .ground = static_cast<std::uint8_t>(terrain.groundAt(x, y)),
                .target = terrain.targetAt(x, y)};
    }

    void Stroke::recordTile(std::int32_t x, std::int32_t y) {
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.tileIndex(x, y));
        if (m_tileIndex.try_emplace(index, m_edit.tiles.size()).second) {
            m_edit.tiles.push_back({.tile = index, .before = tile(x, y), .after = {}});
        }
    }

    void Stroke::recordVertex(std::int32_t x, std::int32_t y) {
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.vertexIndex(x, y));
        if (m_vertexIndex.try_emplace(index, m_edit.vertices.size()).second) {
            m_edit.vertices.push_back({.vertex = index, .before = vertex(x, y), .after = {}});
        }
    }

    void Stroke::setTile(std::int32_t x, std::int32_t y, const TileState& state) {
        if (tile(x, y) == state) {
            return;
        }
        recordTile(x, y);
        write(x, y, state);
    }

    void Stroke::setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) {
        VertexState state = vertex(x, y);
        if (state.height == height) {
            return;
        }
        recordVertex(x, y);
        state.height = height;
        if (!isMountainKind(static_cast<sim::TerrainKind>(state.kind))) {
            state.target = height;
        }
        writeVertex(x, y, state);
    }

    void Stroke::setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind) {
        // Only a saved look can draw a Custom vertex, so a map without one could not be saved.
        if (kind == sim::TerrainKind::Custom && m_data->map.look.looks.empty()) {
            return;
        }
        const VertexState before = vertex(x, y);
        VertexState after = before;
        after.kind = static_cast<std::uint8_t>(kind);
        const auto old = static_cast<sim::TerrainKind>(before.kind);
        if (!keepsGroundKind(kind)) {
            after.ground = after.kind;
        } else if (!keepsGroundKind(old)) {
            after.ground = before.kind;
        }
        if (!isMountainKind(kind) || !isMountainKind(old)) {
            after.target = before.height;
        }
        if (after == before) {
            return;
        }
        recordVertex(x, y);
        if (after.kind == before.kind) {
            writeVertex(x, y, after);
            return;
        }

        const sim::Terrain& terrain = m_data->map.terrain;
        // A kind write clears the base override and mine sites around it, so they are recorded first.
        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                if (terrain.containsTile(tx, ty)) {
                    recordTile(tx, ty);
                }
            }
        }
        writeVertex(x, y, after);
        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                if (!terrain.containsTile(tx, ty)) {
                    continue;
                }
                TileState state = tile(tx, ty);
                state.mineSite =
                    content::mineSiteFromCorners({terrain.kindAt(tx, ty), terrain.kindAt(tx + 1, ty),
                                                  terrain.kindAt(tx + 1, ty + 1), terrain.kindAt(tx, ty + 1)},
                                                 m_rules->sim.terrainKinds, m_rules->import.tileDefinitions);
                write(tx, ty, state);
            }
        }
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
        // The ground is not drawn; it is marked so that a display world copies it.
        if (before.ground != state.ground) {
            terrain.setVertexGround(x, y, static_cast<sim::TerrainKind>(state.ground));
            mask |= sim::TerrainDirtyMask::Kind;
        }
        if (before.target != state.target) {
            terrain.setVertexTarget(x, y, state.target);
            mask |= sim::TerrainDirtyMask::Height;
        }
        if (mask != sim::TerrainDirtyMask::None) {
            m_change.terrain.include(x, y, mask);
        }
    }

    bool Stroke::touchesNewKind(std::uint32_t tile) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        const auto width = static_cast<std::uint32_t>(terrain.width());
        const auto x = static_cast<std::int32_t>(tile % width);
        const auto y = static_cast<std::int32_t>(tile / width);
        for (std::int32_t vy = y; vy <= y + 1; ++vy) {
            for (std::int32_t vx = x; vx <= x + 1; ++vx) {
                const auto found =
                    m_vertexIndex.find(static_cast<std::uint32_t>(terrain.vertexIndex(vx, vy)));
                if (found != m_vertexIndex.end() &&
                    m_edit.vertices[found->second].before.kind != m_edit.vertices[found->second].after.kind) {
                    return true;
                }
            }
        }
        return false;
    }

    void Stroke::apply(const Edit& edit, bool redo) {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        const auto vertexWidth = width + 1;
        if (const auto& entities = redo ? edit.after : edit.before) {
            writeEntities(*entities);
            *m_snapshot = entities;
            m_change.players = true;
            m_change.rebuild = m_change.rebuild || edit.rebuild;
        }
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
        // Before the vertices are erased, which moves the entries m_vertexIndex points at. A tile that
        // ended as it began stays if undo or redo writes a kind beside it, which would clear its base
        // override and mine sites.
        std::erase_if(m_edit.tiles, [this](const TileChange& change) {
            const bool cleared = change.before.tileBase != sim::kTileBaseNone || change.before.mineSite != 0;
            return change.before == change.after && !(cleared && touchesNewKind(change.tile));
        });
        std::erase_if(m_edit.vertices,
                      [](const VertexChange& change) { return change.before == change.after; });
        m_tileIndex.clear();
        m_vertexIndex.clear();
        if (m_edit.before) {
            m_edit.after = std::make_shared<const Entities>(entities());
            *m_snapshot = m_edit.after;
        }
        return std::exchange(m_edit, {});
    }

    Entities Stroke::entities() const {
        const content::OriginalMap& map = m_data->map;
        return {.houses = map.houses,
                .units = map.units,
                .groups = map.groups,
                .groupOrders = map.groupOrders,
                .fields = map.fields,
                .alliances = map.alliances,
                .houseLocks = map.houseLocks,
                .unlockRules = map.unlockRules,
                .unitLocks = map.unitLocks,
                .tradeLocks = map.tradeLocks,
                .goals = map.goals,
                .clearUps = map.clearUps,
                .playerColors = map.playerColors,
                .centerScreens = map.centerScreens,
                .aiSetups = map.aiSetups,
                .locations = m_data->meta.locations,
                .defaultHuman = m_data->meta.defaultHuman,
                .teams = *m_teams};
    }

    void Stroke::recordEntities() {
        if (!m_edit.before) {
            m_edit.before = *m_snapshot ? *m_snapshot : std::make_shared<const Entities>(entities());
        }
    }

    void Stroke::writeEntities(const Entities& entities) {
        content::OriginalMap& map = m_data->map;
        map.houses = entities.houses;
        map.units = entities.units;
        map.groups = entities.groups;
        map.groupOrders = entities.groupOrders;
        map.fields = entities.fields;
        map.alliances = entities.alliances;
        map.houseLocks = entities.houseLocks;
        map.unlockRules = entities.unlockRules;
        map.unitLocks = entities.unitLocks;
        map.tradeLocks = entities.tradeLocks;
        map.goals = entities.goals;
        map.clearUps = entities.clearUps;
        map.playerColors = entities.playerColors;
        map.centerScreens = entities.centerScreens;
        map.aiSetups = entities.aiSetups;
        m_data->meta.locations = entities.locations;
        m_data->meta.defaultHuman = entities.defaultHuman;
        *m_teams = entities.teams;
    }

    Change Stroke::takeChange() {
        m_data->map.terrain.clearTileWrites();
        m_data->map.terrain.clearVertexWrites();
        return std::exchange(m_change, {});
    }

    EditorDocument::EditorDocument(content::MapDocument data, const EditRules& rules)
        : m_data(std::move(data)), m_rules(rules), m_teams(teamsOfAlliances(m_data)) {
        if (m_data.meta.locations.empty()) {
            // The stroke is dropped, not ended, so the player is where the document starts: no step to
            // undo and nothing unsaved.
            Stroke stroke(m_data, m_rules, m_teams, m_entities);
            static_cast<void>(stroke.addPlayer());
            static_cast<void>(stroke.takeChange());
        }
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
        m_stroke.emplace(Stroke(m_data, m_rules, m_teams, m_entities));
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
