#include "world_internal.hpp"

#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::sim {

    namespace {

        // A mission field's age and stubble from its mission stage (F5, F7): the stage's first age plus a
        // draw below its missionDraw, so the fields of one stage ripen scattered. The draw is keyed by the
        // tile alone, so it needs no stored stream; map_objects.json keeps each draw inside its stage.
        FieldEntry missionFieldEntry(std::uint64_t seed, std::uint32_t tile, FieldKind kind,
                                     const data::FieldStage& stage) noexcept {
            std::uint8_t age = stage.fromAge;
            if (stage.missionDraw > 0) {
                core::RandomStream random(
                    core::RngKey{.seed = seed,
                                 .domain = static_cast<std::uint16_t>(RngDomain::Terrain),
                                 .salt = 0,
                                 .subject = tile,
                                 .nonce = 0});
                age = static_cast<std::uint8_t>(age + random.below(stage.missionDraw));
            }
            return {.tile = tile, .kind = kind, .age = age, .stubble = stage.stubble};
        }

    }

    bool World::fieldAllowed(const FieldEntry& entry, std::optional<std::uint8_t> object) const noexcept {
        if (entry.tile >= terrain().objects().size() || entry.kind > FieldKind::Wine) {
            return false;
        }
        const auto x = static_cast<std::int32_t>(entry.tile % static_cast<std::uint32_t>(terrain().width()));
        const auto y = static_cast<std::int32_t>(entry.tile / static_cast<std::uint32_t>(terrain().width()));
        const std::vector<data::FieldStage>& stages =
            entry.kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!data::fieldStageIndex(stages, entry.age, entry.stubble) ||
            (lockBit(terrain().lockAt(x, y)) & kFootprintLocks) != 0) {
            return false;
        }
        // Corn stages mostly have no object, so only a wine field can be told by its tile's object.
        const std::uint8_t seen = object.value_or(terrain().objectAt(x, y));
        return entry.kind == FieldKind::Corn ||
               (seen != Terrain::kNoObject && std::ranges::any_of(stages, [seen](const data::FieldStage& s) {
                    return !s.keepObject && s.object == seen;
                }));
    }

    std::optional<FieldEntry> World::fieldAt(TilePos tile) const noexcept {
        if (!terrain().containsTile(tile.x, tile.y)) {
            return std::nullopt;
        }
        const auto index = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y));
        const auto found = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
        if (found == m_fields.end() || found->tile != index) {
            return std::nullopt;
        }
        return *found;
    }

    bool World::insertMissionField(TilePos tile, FieldKind kind, std::uint8_t stage) {
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!terrain().containsTile(tile.x, tile.y) || stage >= stages.size()) {
            return false;
        }
        const FieldEntry entry = missionFieldEntry(
            m_seed, static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y)), kind, stages[stage]);
        // Checked against the object the mission left: a wine field needs its crop object already, which
        // placeField would write.
        if (!fieldAllowed(entry)) {
            return false;
        }
        return placeField(tile, kind, entry.age, entry.stubble);
    }

    bool World::placeField(TilePos tile, FieldKind kind, std::uint8_t age, bool stubble) {
        if (!terrain().containsTile(tile.x, tile.y) || kind > FieldKind::Wine) {
            return false;
        }
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        const std::optional<std::size_t> stage = data::fieldStageIndex(stages, age, stubble);
        if (!stage) {
            return false;
        }
        const FieldEntry entry{.tile = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y)),
                               .kind = kind,
                               .age = age,
                               .stubble = stubble};
        // The rules see the stage's object, since a wine field needs one; the tile keeps its own until they
        // pass.
        const std::uint8_t before = terrain().objectAt(tile.x, tile.y);
        const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
        if (!fieldAllowed(entry, object)) {
            return false;
        }
        setTreeObject(entry.tile, object);
        setField(entry);
        return true;
    }

    bool World::eraseField(TilePos tile, std::uint8_t object) {
        if (!terrain().containsTile(tile.x, tile.y)) {
            return false;
        }
        const auto index = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y));
        const auto found = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
        if (found == m_fields.end() || found->tile != index) {
            return false;
        }
        m_fields.erase(found);
        std::erase(m_fieldWheel[index % kFieldGrowthPeriod], index);
        setTreeObject(index, object);
        m_terrainState.setCropField(index, false);
        // Required with an unchanged object too, or the passability cache keeps the crop flag.
        m_terrainState.markField(tile.x, tile.y);
        return true;
    }

    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) {
            if (*found != entry) {
                m_fieldWrites.emplace_back(entry.tile, *found);
            }
            *found = entry;
        } else {
            m_fieldWrites.emplace_back(entry.tile, std::nullopt);
            m_fields.insert(found, entry);
        }
        queueFieldGrowth(entry);
        // Wolves and crabs avoid every field tile; the Field dirty mark below gets the passability updated.
        m_terrainState.setCropField(entry.tile, true);
        // The renderer draws a field's ground from the registry; the tile's top-left corner covers the tile.
        const auto width = static_cast<std::uint32_t>(terrain().width());
        m_terrainState.markField(static_cast<std::int32_t>(entry.tile % width),
                                 static_cast<std::int32_t>(entry.tile / width));
    }

    SeenTile World::liveTile(std::uint32_t tile) const noexcept {
        SeenTile look{.tile = tile,
                      .object = terrain().objects()[tile],
                      .overlay = static_cast<TileOverlay>(terrain().overlays()[tile]),
                      .lock = static_cast<TileLock>(terrain().locks()[tile]),
                      .deposit = terrain().deposits()[tile]};
        const auto found = std::ranges::lower_bound(m_fields, tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == tile) {
            look.fieldKind = static_cast<std::uint8_t>(found->kind);
            look.fieldAge = found->age;
            look.fieldStubble = found->stubble;
        }
        return look;
    }

    SeenTile World::seenTile(std::uint8_t hand, TilePos tile) const noexcept {
        const auto index = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y));
        const SeenTile* remembered = m_fog.seenTileAt(hand, index);
        return remembered != nullptr ? *remembered : liveTile(index);
    }

    SeenVertex World::seenVertex(std::uint8_t hand, TilePos vertex) const noexcept {
        const auto index = static_cast<std::uint32_t>(terrain().vertexIndex(vertex.x, vertex.y));
        const SeenVertex* remembered = m_fog.seenVertexAt(hand, index);
        return remembered != nullptr ? *remembered
                                     : SeenVertex{index, terrain().heights()[index],
                                                  static_cast<TerrainKind>(terrain().kinds()[index])};
    }

    SeenTile World::playerTile(std::uint8_t hand, TilePos tile) const noexcept {
        if (!m_fog.isExplored(hand, tile)) {
            return SeenTile{.tile = static_cast<std::uint32_t>(terrain().tileIndex(tile.x, tile.y))};
        }
        return seenTile(hand, tile);
    }

    // Each journal's first row of a tile holds its state before the tick; a tile back to that state is no
    // change.
    void World::rememberChangedTiles() {
        if (m_fog.mode() == FogMode::Dynamic && (!terrain().tileWrites().empty() || !m_fieldWrites.empty())) {
            std::vector<Terrain::TileWrite> terrainWrites(terrain().tileWrites().begin(),
                                                          terrain().tileWrites().end());
            std::ranges::stable_sort(terrainWrites, {}, &Terrain::TileWrite::tile);
            std::ranges::stable_sort(m_fieldWrites, {}, [](const auto& row) { return row.first; });
            std::vector<SeenTile> before;
            for (std::size_t i = 0; i < terrainWrites.size(); ++i) {
                const Terrain::TileWrite& row = terrainWrites[i];
                if (i == 0 || terrainWrites[i - 1].tile != row.tile) {
                    SeenTile look = liveTile(row.tile);
                    look.object = row.object;
                    look.overlay = static_cast<TileOverlay>(row.overlay);
                    look.lock = static_cast<TileLock>(row.lock);
                    look.deposit = row.deposit;
                    before.push_back(look);
                }
            }
            for (std::size_t i = 0; i < m_fieldWrites.size(); ++i) {
                const auto& [tile, entry] = m_fieldWrites[i];
                if (i != 0 && m_fieldWrites[i - 1].first == tile) {
                    continue;
                }
                auto at = std::ranges::lower_bound(before, tile, {}, &SeenTile::tile);
                if (at == before.end() || at->tile != tile) {
                    at = before.insert(at, liveTile(tile));
                }
                at->fieldKind = entry ? static_cast<std::uint8_t>(entry->kind) : SeenTile::kNoField;
                at->fieldAge = entry ? entry->age : std::uint8_t{0};
                at->fieldStubble = entry && entry->stubble;
            }
            std::erase_if(before, [this](const SeenTile& look) { return look == liveTile(look.tile); });
            m_fog.rememberTiles(before, [this](std::uint32_t tile) { return liveTile(tile); });
        }
        if (m_fog.mode() == FogMode::Dynamic && !terrain().vertexWrites().empty()) {
            std::vector<Terrain::VertexWrite> writes(terrain().vertexWrites().begin(),
                                                     terrain().vertexWrites().end());
            std::ranges::stable_sort(writes, {}, &Terrain::VertexWrite::vertex);
            std::vector<SeenVertex> before;
            for (std::size_t i = 0; i < writes.size(); ++i) {
                const Terrain::VertexWrite& row = writes[i];
                if ((i == 0 || writes[i - 1].vertex != row.vertex) &&
                    (row.height != terrain().heights()[row.vertex] ||
                     row.kind != terrain().kinds()[row.vertex])) {
                    before.push_back({row.vertex, row.height, static_cast<TerrainKind>(row.kind)});
                }
            }
            m_fog.rememberVertices(before);
        }
        m_terrainState.clearJournals();
        m_fieldWrites.clear();
    }

}
