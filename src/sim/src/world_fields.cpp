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

    bool World::fieldAllowed(const FieldEntry& entry) const noexcept {
        if (entry.tile >= m_terrain.objects().size() || entry.kind > FieldKind::Wine) {
            return false;
        }
        const auto x = static_cast<std::int32_t>(entry.tile % static_cast<std::uint32_t>(m_terrain.width()));
        const auto y = static_cast<std::int32_t>(entry.tile / static_cast<std::uint32_t>(m_terrain.width()));
        const std::vector<data::FieldStage>& stages =
            entry.kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!data::fieldStageIndex(stages, entry.age, entry.stubble) ||
            (lockBit(m_terrain.lockAt(x, y)) & kFootprintLocks) != 0) {
            return false;
        }
        // Corn stages mostly have no object, so a corn tile lives in the saved look only (F7).
        const std::uint8_t object = m_terrain.objectAt(x, y);
        return entry.kind == FieldKind::Corn ||
               (object != Terrain::kNoObject &&
                std::ranges::any_of(stages, [object](const data::FieldStage& s) {
                    return !s.keepObject && s.object == object;
                }));
    }

    std::optional<FieldEntry> World::fieldAt(TilePos tile) const noexcept {
        if (!m_terrain.containsTile(tile.x, tile.y)) {
            return std::nullopt;
        }
        const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y));
        const auto found = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
        if (found == m_fields.end() || found->tile != index) {
            return std::nullopt;
        }
        return *found;
    }

    bool World::insertMissionField(TilePos tile, FieldKind kind, std::uint8_t stage) {
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        if (!m_terrain.containsTile(tile.x, tile.y) || stage >= stages.size()) {
            return false;
        }
        const FieldEntry entry = missionFieldEntry(
            m_seed, static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)), kind, stages[stage]);
        // Checked against the object the mission left: a wine field needs its crop object already, which
        // placeField would write.
        if (!fieldAllowed(entry)) {
            return false;
        }
        return placeField(tile, kind, entry.age, entry.stubble);
    }

    bool World::placeField(TilePos tile, FieldKind kind, std::uint8_t age, bool stubble) {
        if (!m_terrain.containsTile(tile.x, tile.y) || kind > FieldKind::Wine) {
            return false;
        }
        const std::vector<data::FieldStage>& stages =
            kind == FieldKind::Corn ? m_fieldStages.corn : m_fieldStages.wine;
        const std::optional<std::size_t> stage = data::fieldStageIndex(stages, age, stubble);
        if (!stage) {
            return false;
        }
        const FieldEntry entry{.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                               .kind = kind,
                               .age = age,
                               .stubble = stubble};
        // The rules see the stage's object, since a wine field needs one; the tile keeps its own until then.
        const std::uint8_t before = m_terrain.objectAt(tile.x, tile.y);
        const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
        m_terrain.setTileObject(tile.x, tile.y, object);
        const bool allowed = fieldAllowed(entry);
        m_terrain.setTileObject(tile.x, tile.y, before);
        if (!allowed) {
            return false;
        }
        setTreeObject(entry.tile, object, m_tickDirty);
        setField(entry);
        return true;
    }

    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) {
            *found = entry;
        } else {
            m_fields.insert(found, entry);
        }
        queueFieldGrowth(entry);
        // The renderer draws a field's ground from the registry; the tile's top-left corner covers the tile.
        const auto width = static_cast<std::uint32_t>(m_terrain.width());
        m_tickDirty.include(static_cast<std::int32_t>(entry.tile % width),
                            static_cast<std::int32_t>(entry.tile / width), TerrainDirtyMask::Field);
    }

}
