#include "teams.hpp"

#include <kr/content/match_assembly.hpp>
#include <kr/content/mine_sites.hpp>
#include <kr/mapdoc/compose.hpp>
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

        // Whether the row-major list holds a field on `tile`.
        bool hasField(const std::vector<content::MissionField>& fields, sim::TilePos tile) {
            return std::ranges::binary_search(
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
        const auto written = m_vertices.find(static_cast<std::uint32_t>(terrain.vertexIndex(x, y)));
        return written == m_vertices.end() ? terrain.kindAt(x, y)
                                           : static_cast<sim::TerrainKind>(written->second.kind);
    }

    void Stroke::recordTile(std::int32_t x, std::int32_t y) {
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.tileIndex(x, y));
        if (m_tileIndex.try_emplace(index, m_edit.tiles.size()).second) {
            m_edit.tiles.push_back({.tile = index, .before = tile(x, y), .after = {}});
        }
    }

    void Stroke::recordVertex(std::int32_t x, std::int32_t y) {
        const auto index = static_cast<std::uint32_t>(m_data->map.terrain.vertexIndex(x, y));
        m_vertices.try_emplace(index, vertex(x, y));
    }

    bool Stroke::isSown(std::int32_t x, std::int32_t y) const noexcept {
        return hasField(m_data->map.fields, {x, y});
    }

    void Stroke::note(std::int32_t x, std::int32_t y, sim::TerrainDirtyMask mask) {
        if (mask != sim::TerrainDirtyMask::None) {
            m_change.terrain.include(x, y, mask);
            m_written.include(x, y, mask);
        }
    }

    void Stroke::composeVertexAt(std::int32_t x, std::int32_t y) {
        note(x, y, composeVertex(*m_layers, *m_data, x, y));
    }

    void Stroke::composeTileAt(std::int32_t x, std::int32_t y) {
        note(x, y, composeTile(*m_layers, *m_data, *m_rules, x, y));
    }

    std::optional<std::uint8_t> Stroke::layerByte(std::int32_t x, std::int32_t y, std::uint8_t value,
                                                  std::uint8_t empty, LayerByte channel) const noexcept {
        if (value != empty) {
            return value;
        }
        std::uint8_t below = empty;
        for (std::size_t i = 0; i < layerIndex(); ++i) {
            const Layer& under = *m_layers->layers[i];
            if (!under.hidden) {
                below = (under.content.*channel)(x, y).value_or(below);
            }
        }
        return below == empty ? std::nullopt : std::optional(empty);
    }

    void Stroke::writeObject(std::int32_t x, std::int32_t y, std::uint8_t object) {
        if (isSown(x, y)) {
            // The crop is the field's; the layer holds nothing that would outlast it.
            TileState state = tile(x, y);
            state.object = object;
            write(x, y, state);
            object = sim::Terrain::kNoObject;
        }
        const auto value = layerByte(x, y, object, sim::Terrain::kNoObject, &LayerContent::object);
        layer().setObject(x, y, value);
    }

    void Stroke::writePicture(std::int32_t x, std::int32_t y, const TileState& state) {
        const sim::Terrain& terrain = m_data->map.terrain;
        const bool sown = isSown(x, y);
        const data::TileLook none{.baseTile = data::kNoSavedLook};
        const std::array corners{terrain.kindAt(x, y), terrain.kindAt(x + 1, y), terrain.kindAt(x + 1, y + 1),
                                 terrain.kindAt(x, y + 1)};
        TilePicture picture{.tileBase = sown ? sim::kTileBaseNone : state.tileBase,
                            .mineSite = state.mineSite,
                            .look = sown || m_data->map.look.looks.empty() ? none : state.look};
        std::ranges::transform(corners, picture.corners.begin(),
                               [](sim::TerrainKind kind) { return static_cast<std::uint8_t>(kind); });
        bool needed = picture.tileBase != sim::kTileBaseNone || picture.look != none ||
                      picture.mineSite != content::mineSiteFromCorners(corners, m_rules->sim.terrainKinds,
                                                                       m_rules->import.tileDefinitions);
        for (std::size_t i = 0; !needed && i < layerIndex(); ++i) {
            needed = !m_layers->layers[i]->hidden && m_layers->layers[i]->content.picture(x, y) != nullptr;
        }
        layer().setPicture(x, y, needed ? std::optional(picture) : std::nullopt);
    }

    void Stroke::setTile(std::int32_t x, std::int32_t y, const TileState& state) {
        const TileState before = tile(x, y);
        if (before == state) {
            return;
        }
        recordTile(x, y);
        const bool sown = isSown(x, y);
        TileState direct = before;
        direct.overlay = state.overlay;
        direct.roadOwner = state.roadOwner;
        direct.lock = state.lock;
        if (sown) {
            direct.tileBase = state.tileBase;
            direct.look = state.look;
        }
        write(x, y, direct);
        if (state.object != before.object) {
            writeObject(x, y, state.object);
        }
        if (state.style != before.style) {
            layer().setStyle(x, y, state.style);
        }
        if (state.deposit != before.deposit) {
            const auto value = layerByte(x, y, state.deposit, sim::kDepositNone, &LayerContent::deposit);
            layer().setDeposit(x, y, value);
        }
        if (state.mineSite != before.mineSite ||
            (!sown && (state.tileBase != before.tileBase || state.look != before.look))) {
            writePicture(x, y, state);
        }
        composeTileAt(x, y);
    }

    void Stroke::setObject(std::int32_t x, std::int32_t y, std::uint8_t object) {
        recordTile(x, y);
        writeObject(x, y, object);
        composeTileAt(x, y);
    }

    void Stroke::setStyle(std::int32_t x, std::int32_t y, std::uint8_t style) {
        recordTile(x, y);
        layer().setStyle(x, y, style);
        composeTileAt(x, y);
    }

    void Stroke::foldSurface(std::int32_t x, std::int32_t y) {
        LayerContent& content = layer();
        const auto surface = content.surfaceHeight(x, y);
        if (!surface) {
            return;
        }
        const auto ground = content.groundHeight(x, y);
        const int visible = composedHeights(*m_layers, x, y, layerIndex() + 1).surface;
        const bool constant = surface->constant || (ground && ground->constant);
        const int value =
            constant ? visible : visible - composedHeights(*m_layers, x, y, layerIndex()).surface;
        content.setGroundHeight(x, y,
                                LayerHeight{.value = static_cast<std::int16_t>(value), .constant = constant});
        content.setSurfaceHeight(x, y, std::nullopt);
    }

    void Stroke::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height, bool constant) {
        const sim::Terrain& terrain = m_data->map.terrain;
        const bool mountain = isMountainKind(terrain.kindAt(x, y));
        const int visible = terrain.heightAt(x, y);
        if (!mountain && !constant) {
            foldSurface(x, y);
        }
        HeightSums below = composedHeights(*m_layers, x, y, layerIndex());
        LayerContent& content = layer();
        const auto own = mountain ? content.surfaceHeight(x, y) : content.groundHeight(x, y);
        LayerHeight value{.value = height, .constant = true};
        if (!constant && own && own->constant) {
            value.value = static_cast<std::int16_t>(std::clamp(own->value + height - visible, 0, 255));
        } else if (!constant) {
            // A mountain's difference is counted from what the layer's own ground height makes of it.
            if (const auto ground = content.groundHeight(x, y); mountain && ground) {
                below.surface =
                    ground->constant ? ground->value : std::clamp(below.surface + ground->value, 0, 255);
            }
            value = {.value = static_cast<std::int16_t>(height - below.surface)};
        }
        if (mountain) {
            content.setSurfaceHeight(x, y, value);
        } else {
            content.setGroundHeight(x, y, value);
            content.setSurfaceHeight(x, y, std::nullopt);
        }
        composeVertexAt(x, y);
    }

    void Stroke::setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) {
        if (m_data->map.terrain.heightAt(x, y) == height) {
            return;
        }
        recordVertex(x, y);
        writeHeight(x, y, height, false);
    }

    void Stroke::setConstantHeight(std::int32_t x, std::int32_t y, std::uint8_t height) {
        recordVertex(x, y);
        writeHeight(x, y, height, true);
    }

    void Stroke::setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind) {
        // Only a saved look can draw a Custom vertex, so a map without one could not be saved.
        if (kind == sim::TerrainKind::Custom && m_data->map.look.looks.empty()) {
            return;
        }
        const sim::Terrain& terrain = m_data->map.terrain;
        const VertexState before = vertex(x, y);
        const auto old = static_cast<sim::TerrainKind>(before.kind);
        recordVertex(x, y);
        // Composing a changed kind rewrites the tiles around it.
        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                if (kind != old && terrain.containsTile(tx, ty)) {
                    recordTile(tx, ty);
                }
            }
        }
        // A mountain over a mountain keeps its own height; anything else starts from the height it finds.
        if (!isMountainKind(kind) || !isMountainKind(old)) {
            foldSurface(x, y);
        }
        LayerContent& content = layer();
        if (keepsGroundKind(kind)) {
            content.setCover(x, y, kind);
        } else {
            content.setGround(x, y, kind);
            content.setCover(x, y, kNoCover);
        }
        composeVertexAt(x, y);
        if (keepsGroundKind(kind)) {
            // A mountain may be stored with its own rock as its ground, which digging would uncover as
            // unwalkable rock.
            const sim::TerrainKind ground = plainGround(
                static_cast<sim::TerrainKind>(keepsGroundKind(old) ? before.ground : before.kind));
            if (terrain.groundAt(x, y) != ground) {
                layer().setGround(x, y, ground);
                composeVertexAt(x, y);
            }
        }
        if (kind == old) {
            return;
        }
        for (std::int32_t ty = y - 1; ty <= y; ++ty) {
            for (std::int32_t tx = x - 1; tx <= x; ++tx) {
                if (terrain.containsTile(tx, ty)) {
                    composeTileAt(tx, ty);
                }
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
        note(x, y, mask);
    }

    void Stroke::apply(const Edit& edit, bool redo) {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        if (const auto& entities = redo ? edit.after : edit.before) {
            noteDifference(*entities);
            writeEntities(*entities);
            *m_snapshot = entities;
            m_change.players = true;
            m_change.rebuild = m_change.rebuild || edit.rebuild;
        }
        if (const auto& layers = redo ? edit.layersAfter : edit.layersBefore) {
            *m_layers = *layers;
        }
        // After the entities, which say what is a field, and before composing, which leaves a field's bytes.
        for (const TileChange& change : edit.tiles) {
            const auto x = static_cast<std::int32_t>(change.tile % width);
            const auto y = static_cast<std::int32_t>(change.tile / width);
            const TileState& from = redo ? change.after : change.before;
            TileState state = tile(x, y);
            state.overlay = from.overlay;
            state.roadOwner = from.roadOwner;
            state.lock = from.lock;
            if (isSown(x, y)) {
                state.object = from.object;
                state.tileBase = from.tileBase;
                state.look = from.look;
            }
            write(x, y, state);
        }
        m_change.terrain.include(composeRect(*m_layers, *m_data, *m_rules, edit.composed).terrain);
    }

    std::optional<Edit> Stroke::takeEdit() {
        const auto width = static_cast<std::uint32_t>(m_data->map.terrain.width());
        const auto vertexWidth = width + 1;
        bool changed = m_edit.before != nullptr;
        for (const auto& [index, before] : m_vertices) {
            changed = changed || vertex(static_cast<std::int32_t>(index % vertexWidth),
                                        static_cast<std::int32_t>(index / vertexWidth)) != before;
        }
        // Read from the terrain, so that what a later write cleared as a side effect is included.
        for (TileChange& change : m_edit.tiles) {
            change.after = tile(static_cast<std::int32_t>(change.tile % width),
                                static_cast<std::int32_t>(change.tile / width));
            changed = changed || change.before != change.after;
        }
        if (!changed) {
            *m_layers = m_layersBefore;
            return std::nullopt;
        }
        if (m_edit.before) {
            m_edit.after = std::make_shared<const Entities>(entities());
            *m_snapshot = m_edit.after;
        }
        std::erase_if(m_edit.tiles, [&](const TileChange& change) {
            const TileState& a = change.before;
            const TileState& b = change.after;
            if (a.overlay != b.overlay || a.roadOwner != b.roadOwner || a.lock != b.lock) {
                return false;
            }
            const sim::TilePos at{static_cast<std::int32_t>(change.tile % width),
                                  static_cast<std::int32_t>(change.tile / width)};
            const bool sown = isSown(at.x, at.y) || (m_edit.before && hasField(m_edit.before->fields, at));
            return !sown || (a.object == b.object && a.tileBase == b.tileBase && a.look == b.look);
        });
        if (m_layers->layers != m_layersBefore.layers) {
            m_edit.layersBefore = std::make_shared<const LayerStack>(m_layersBefore);
            m_edit.layersAfter = std::make_shared<const LayerStack>(*m_layers);
            m_edit.composed = m_written.rect;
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
        : EditorDocument(std::move(data), rules, std::nullopt) {
    }

    EditorDocument::EditorDocument(content::MapDocument data, const EditRules& rules,
                                   std::optional<LayerStack> layers)
        : m_data(std::move(data)), m_rules(rules), m_teams(teamsOfAlliances(m_data)),
          m_layers(layers ? std::move(*layers) : splitFlatMap(m_data, m_rules)) {
        if (m_data.meta.locations.empty()) {
            // The stroke is dropped, not ended, so the player is where the document starts: no step to
            // undo and nothing unsaved.
            Stroke stroke(m_data, m_layers, m_rules, m_teams, m_entities);
            static_cast<void>(stroke.addPlayer());
            static_cast<void>(stroke.takeChange());
        }
    }

    EditorDocument EditorDocument::onBase(content::MapDocument data, const EditRules& rules) {
        const sim::Terrain& terrain = data.map.terrain;
        LayerStack stack{.width = terrain.width(),
                         .height = terrain.height(),
                         .base = std::make_shared<const LayerBase>(
                             LayerBase{.kinds = {terrain.kinds().begin(), terrain.kinds().end()},
                                       .heights = {terrain.heights().begin(), terrain.heights().end()}}),
                         .layers = {}};
        stack.layers.push_back(std::make_shared<Layer>(
            Layer{.name = {}, .content = LayerContent(terrain.width(), terrain.height())}));
        return EditorDocument(std::move(data), rules, std::move(stack));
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
        return onBase(std::move(document), rules);
    }

    Stroke& EditorDocument::beginStroke() {
        assert(!m_stroke && "EditorDocument: a stroke is already open");
        m_stroke.emplace(Stroke(m_data, m_layers, m_rules, m_teams, m_entities));
        return *m_stroke;
    }

    Change EditorDocument::cancelStroke() {
        if (!m_stroke) {
            return {};
        }
        m_stroke->m_edit.layersBefore = std::make_shared<const LayerStack>(m_stroke->m_layersBefore);
        m_stroke->m_edit.composed = m_stroke->m_written.rect;
        m_stroke->apply(m_stroke->m_edit, false);
        const Change change = m_stroke->takeChange();
        m_stroke.reset();
        return change;
    }

}
