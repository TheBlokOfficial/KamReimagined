#include <kr/sim/world.hpp>

#include <algorithm>

namespace kr::sim {

    namespace {

        // F2: a field ages while 1 <= age <= 254; age 0 (unsown corn, stubble) and 255 (ripe) wait.
        bool growing(const FieldEntry& entry) noexcept {
            return !entry.stubble && entry.age >= 1 && entry.age <= 254;
        }

    }

    void World::rebuildFieldWheel() {
        for (auto& bucket : m_fieldWheel) {
            bucket.clear();
        }
        // m_fields ascends by tile, so every bucket does too.
        for (const FieldEntry& field : m_fields) {
            if (growing(field)) {
                m_fieldWheel[field.tile % kFieldGrowthPeriod].push_back(field.tile);
            }
        }
    }

    void World::queueFieldGrowth(const FieldEntry& entry) {
        if (!growing(entry)) {
            return;
        }
        auto& bucket = m_fieldWheel[entry.tile % kFieldGrowthPeriod];
        if (const auto at = std::ranges::lower_bound(bucket, entry.tile);
            at == bucket.end() || *at != entry.tile) {
            bucket.insert(at, entry.tile);
        }
    }

    void World::growFields(TerrainDirty& dirty) {
        std::erase_if(m_fieldWheel[m_tick % kFieldGrowthPeriod], [this, &dirty](std::uint32_t tile) {
            // Road and dig erase registry entries without touching the wheel.
            const auto field = std::ranges::lower_bound(m_fields, tile, {}, &FieldEntry::tile);
            if (field == m_fields.end() || field->tile != tile || !growing(*field)) {
                return true;
            }
            const bool corn = field->kind == FieldKind::Corn;
            const std::vector<data::FieldStage>& stages = corn ? m_fieldStages.corn : m_fieldStages.wine;
            const std::optional<std::size_t> before =
                data::fieldStageIndex(stages, field->age, field->stubble);
            const FieldEntry old = *field;
            ++field->age;
            if (field->age >= (corn ? m_fieldStages.cornRipenAt : m_fieldStages.wineRipenAt)) {
                field->age = 255;
            }
            if (const std::optional<std::size_t> after =
                    data::fieldStageIndex(stages, field->age, field->stubble);
                after && after != before) {
                // Journalled like setField, so a hand that does not see the tile remembers the old stage.
                m_fieldWrites.emplace_back(tile, old);
                if (!stages[*after].keepObject) {
                    setTreeObject(tile, stages[*after].object, dirty);
                }
                // The renderer draws a field's ground from the registry.
                const auto width = static_cast<std::uint32_t>(m_terrain.width());
                dirty.include(static_cast<std::int32_t>(tile % width),
                              static_cast<std::int32_t>(tile / width), TerrainDirtyMask::Field);
            }
            return field->age == 255;
        });
    }

}
