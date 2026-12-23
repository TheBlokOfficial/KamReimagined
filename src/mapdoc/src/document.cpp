#include "teams.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <tuple>
#include <utility>

namespace kr::mapdoc {

    namespace {

        bool sameEntity(const content::MissionGroup& a, const content::MissionGroup& b) {
            return a.command == b.command && a.owner == b.owner && a.direction == b.direction &&
                   a.unitsPerRow == b.unitsPerRow &&
                   std::ranges::equal(a.members, b.members, [](const auto& left, const auto& right) {
                       return left.type == right.type && left.tile == right.tile &&
                              left.condition == right.condition;
                   });
        }

        template <typename T> bool sameEntity(const T& a, const T& b) {
            return a == b;
        }

        bool sameEntity(const Entity& a, const Entity& b) {
            return a.index() == b.index() && std::visit(
                                                 [&b](const auto& value) {
                                                     using T = std::decay_t<decltype(value)>;
                                                     return sameEntity(value, std::get<T>(b));
                                                 },
                                                 a);
        }

        // The place in `change` of an entity equal to `entity`, or its end.
        auto findEntity(std::vector<Entity>& change, const Entity& entity) {
            return std::ranges::find_if(change,
                                        [&entity](const Entity& other) { return sameEntity(other, entity); });
        }

        std::vector<content::MissionField>::iterator fieldPlace(std::vector<content::MissionField>& fields,
                                                                sim::TilePos tile) {
            return std::ranges::lower_bound(
                fields, std::tuple{tile.y, tile.x}, {},
                [](const content::MissionField& field) { return std::tuple{field.tile.y, field.tile.x}; });
        }

    }

    TileState Stroke::tile(std::int32_t x, std::int32_t y) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        const std::vector<data::TileLook>& looks = m_data->map.look.looks;
        const std::vector<std::uint8_t>& styles = m_data->map.look.styles;
        return {.object = terrain.objectAt(x, y),
                .overlay = static_cast<std::uint8_t>(terrain.overlayAt(x, y)),
                .roadOwner = terrain.roadOwnerAt(x, y),
                .lock = static_cast<std::uint8_t>(terrain.lockAt(x, y)),
                .tileBase = terrain.tileBaseAt(x, y),
                .mineSite = terrain.mineSiteAt(x, y),
                .deposit = terrain.depositAt(x, y),
                .style = styles.empty() ? std::uint8_t{0} : styles[terrain.tileIndex(x, y)],
                .look = looks.empty() ? data::TileLook{} : looks[terrain.tileIndex(x, y)]};
    }

    VertexState Stroke::vertex(std::int32_t x, std::int32_t y) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        return {.height = terrain.heightAt(x, y),
                .kind = static_cast<std::uint8_t>(terrain.kindAt(x, y)),
                .ground = static_cast<std::uint8_t>(terrain.groundAt(x, y)),
                .target = terrain.targetAt(x, y)};
    }

    sim::TerrainKind Stroke::kindBefore(std::int32_t x, std::int32_t y) const noexcept {
        const sim::Terrain& terrain = m_data->map.terrain;
        const auto written = m_vertexIndex.find(static_cast<std::uint32_t>(terrain.vertexIndex(x, y)));
        return written == m_vertexIndex.end()
                   ? terrain.kindAt(x, y)
                   : static_cast<sim::TerrainKind>(m_edit.vertices[written->second].before.kind);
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
        } else {
            // A mountain may be stored with its own rock as its ground, which digging would uncover as
            // unwalkable rock.
            after.ground = static_cast<std::uint8_t>(plainGround(
                static_cast<sim::TerrainKind>(keepsGroundKind(old) ? before.ground : before.kind)));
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
                state.mineSite = content::mineSiteOfTile(terrain, tx, ty, m_rules->sim.terrainKinds,
                                                         m_rules->import.tileDefinitions);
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
        if (before.roadOwner != state.roadOwner) {
            terrain.setRoadOwner(x, y, state.roadOwner);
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
        if (before.style != state.style) {
            std::vector<std::uint8_t>& styles = m_data->map.look.styles;
            styles.resize(static_cast<std::size_t>(terrain.width()) *
                          static_cast<std::size_t>(terrain.height()));
            styles[terrain.tileIndex(x, y)] = state.style;
            // As for a look: a deposit change is what makes the renderer work the tile's look out again.
            mask |= sim::TerrainDirtyMask::Deposit;
        }
        std::vector<data::TileLook>& looks = m_data->map.look.looks;
        if (!looks.empty() && before.look != state.look) {
            looks[terrain.tileIndex(x, y)] = state.look;
            // A deposit change is what makes the renderer work the tile's look out again.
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
            noteDifference(*entities);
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
                .fog = m_data->meta.fog,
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
        m_data->meta.fog = entities.fog;
        *m_teams = entities.teams;
    }

    void Stroke::setMapFog(content::MapFog fog) {
        if (m_data->meta.fog != fog) {
            recordEntities();
            m_data->meta.fog = fog;
        }
    }

    // An entity added and removed again before the change is handed out reaches no consumer, so the two
    // entries cancel instead of asking for the erase of something never shown.
    void Stroke::noteRemoved(Entity entity) {
        if (const auto* field = std::get_if<content::MissionField>(&entity)) {
            m_change.terrain.include(field->tile.x, field->tile.y, sim::TerrainDirtyMask::Field);
        }
        const auto added = findEntity(m_change.added, entity);
        if (added != m_change.added.end()) {
            m_change.added.erase(added);
        } else {
            m_change.removed.push_back(std::move(entity));
        }
    }

    void Stroke::noteAdded(Entity entity) {
        if (const auto* field = std::get_if<content::MissionField>(&entity)) {
            m_change.terrain.include(field->tile.x, field->tile.y, sim::TerrainDirtyMask::Field);
        }
        m_change.added.push_back(std::move(entity));
    }

    void Stroke::noteDifference(const Entities& target) {
        const content::OriginalMap& map = m_data->map;
        const auto diff = [this](const auto& from, const auto& to) {
            const auto same = [](const auto& a, const auto& b) { return sameEntity(a, b); };
            // Most of a list stays as it is, so its equal ends are cut off before the search.
            std::size_t head = 0;
            while (head < from.size() && head < to.size() && same(from[head], to[head])) {
                ++head;
            }
            std::size_t tail = 0;
            while (head + tail < from.size() && head + tail < to.size() &&
                   same(from[from.size() - 1 - tail], to[to.size() - 1 - tail])) {
                ++tail;
            }
            std::vector<bool> kept(to.size() - head - tail, false);
            for (std::size_t i = head; i < from.size() - tail; ++i) {
                std::size_t j = 0;
                while (j < kept.size() && (kept[j] || !same(from[i], to[head + j]))) {
                    ++j;
                }
                if (j < kept.size()) {
                    kept[j] = true;
                } else {
                    noteRemoved(from[i]);
                }
            }
            for (std::size_t j = 0; j < kept.size(); ++j) {
                if (!kept[j]) {
                    noteAdded(to[head + j]);
                }
            }
        };
        diff(map.houses, target.houses);
        diff(map.units, target.units);
        diff(map.groups, target.groups);
        diff(map.fields, target.fields);
    }

    void Stroke::add(Entity entity) {
        recordEntities();
        content::OriginalMap& map = m_data->map;
        if (const auto* house = std::get_if<content::MissionHouse>(&entity)) {
            map.houses.push_back(*house);
        } else if (const auto* unit = std::get_if<content::MissionUnit>(&entity)) {
            map.units.push_back(*unit);
        } else if (const auto* group = std::get_if<content::MissionGroup>(&entity)) {
            map.groups.push_back(*group);
        } else {
            const auto& field = std::get<content::MissionField>(entity);
            map.fields.insert(fieldPlace(map.fields, field.tile), field);
        }
        noteAdded(std::move(entity));
    }

    void Stroke::remove(EntityKind kind, std::size_t index) {
        recordEntities();
        content::OriginalMap& map = m_data->map;
        const auto take = [this, index](auto& list) {
            assert(index < list.size());
            const auto at = list.begin() + static_cast<std::ptrdiff_t>(index);
            noteRemoved(*at);
            list.erase(at);
        };
        switch (kind) {
        case EntityKind::House:
            take(map.houses);
            break;
        case EntityKind::Unit:
            take(map.units);
            break;
        case EntityKind::Group:
            take(map.groups);
            std::erase_if(map.groupOrders,
                          [index](const content::MissionGroupOrder& order) { return order.group == index; });
            for (content::MissionGroupOrder& order : map.groupOrders) {
                if (order.group > index) {
                    --order.group;
                }
            }
            break;
        case EntityKind::Field:
            take(map.fields);
            break;
        }
    }

    void Stroke::replace(EntityKind kind, std::size_t index, Entity entity) {
        assert(entity.index() == static_cast<std::size_t>(kind));
        content::OriginalMap& map = m_data->map;
        const auto put = [this, index, &entity](auto& list) {
            assert(index < list.size());
            using T = typename std::decay_t<decltype(list)>::value_type;
            const T& value = std::get<T>(entity);
            if (sameEntity(list[index], value)) {
                return;
            }
            recordEntities();
            noteRemoved(list[index]);
            list[index] = value;
            noteAdded(value);
        };
        switch (kind) {
        case EntityKind::House:
            put(map.houses);
            break;
        case EntityKind::Unit:
            put(map.units);
            break;
        case EntityKind::Group:
            put(map.groups);
            break;
        case EntityKind::Field:
            put(map.fields);
            break;
        }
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
