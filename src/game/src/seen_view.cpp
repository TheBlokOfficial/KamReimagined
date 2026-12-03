#include "seen_view.hpp"

#include <algorithm>

namespace kr::game {

    void changedSeenTiles(std::span<const sim::SeenTile> before, std::span<const sim::SeenTile> after,
                          std::vector<std::uint32_t>& out) {
        std::size_t i = 0;
        std::size_t j = 0;
        while (i < before.size() || j < after.size()) {
            if (j == after.size() || (i < before.size() && before[i].tile < after[j].tile)) {
                out.push_back(before[i++].tile);
            } else if (i == before.size() || after[j].tile < before[i].tile) {
                out.push_back(after[j++].tile);
            } else {
                if (!(before[i] == after[j])) {
                    out.push_back(after[j].tile);
                }
                ++i;
                ++j;
            }
        }
    }

    namespace {
        const sim::SeenTile* entryAt(std::span<const sim::SeenTile> entries, std::uint32_t tile) {
            const auto found = std::ranges::lower_bound(entries, tile, {}, &sim::SeenTile::tile);
            return found != entries.end() && found->tile == tile ? &*found : nullptr;
        }
    }

    render::TileRect SeenTerrainView::update(const sim::World& world, std::uint8_t hand) {
        const std::span<const sim::SeenTile> entries = world.fog().seenTiles(hand);
        if (!m_active && entries.empty()) {
            return {};
        }
        const sim::TerrainView live = world.terrainView();
        if (!m_active) {
            m_objects.assign(live.objects.begin(), live.objects.end());
            m_overlays.assign(live.overlays.begin(), live.overlays.end());
            m_locks.assign(live.locks.begin(), live.locks.end());
            m_deposits.assign(live.deposits.begin(), live.deposits.end());
            m_active = true;
            m_entries.clear();
            rebuildFields(world);
        }
        if (std::ranges::equal(m_entries, entries)) {
            return {};
        }
        std::vector<std::uint32_t> changed;
        changedSeenTiles(m_entries, entries, changed);
        m_entries.assign(entries.begin(), entries.end());
        render::TileRect rect{live.width, live.height, 0, 0};
        const auto width = static_cast<std::uint32_t>(live.width);
        for (const std::uint32_t tile : changed) {
            if (tile >= m_objects.size()) {
                continue;
            }
            const sim::SeenTile* entry = entryAt(m_entries, tile);
            m_objects[tile] = entry ? entry->object : live.objects[tile];
            m_overlays[tile] = entry ? static_cast<std::uint8_t>(entry->overlay) : live.overlays[tile];
            m_locks[tile] = entry ? static_cast<std::uint8_t>(entry->lock) : live.locks[tile];
            m_deposits[tile] = entry ? entry->deposit : live.deposits[tile];
            const auto x = static_cast<std::int32_t>(tile % width);
            const auto y = static_cast<std::int32_t>(tile / width);
            rect = {std::min(rect.x0, x), std::min(rect.y0, y), std::max(rect.x1, x + 1),
                    std::max(rect.y1, y + 1)};
        }
        rebuildFields(world);
        if (m_entries.empty()) {
            // Every tile is live again, so the live planes serve and the copies go.
            *this = SeenTerrainView{};
        }
        return rect;
    }

    void SeenTerrainView::syncDirty(const sim::World& world, const sim::TerrainDirty& dirty) {
        if (!m_active || dirty.empty()) {
            return;
        }
        syncRect(world, {dirty.rect.x0 - 1, dirty.rect.y0 - 1, dirty.rect.x1 + 1, dirty.rect.y1 + 1});
        if (sim::hasAny(dirty.mask, sim::TerrainDirtyMask::Field)) {
            rebuildFields(world);
        }
    }

    void SeenTerrainView::syncRect(const sim::World& world, render::TileRect rect) {
        if (!m_active) {
            return;
        }
        const sim::TerrainView live = world.terrainView();
        const std::int32_t x0 = std::max(rect.x0, 0);
        const std::int32_t y0 = std::max(rect.y0, 0);
        const std::int32_t x1 = std::min(rect.x1, live.width);
        const std::int32_t y1 = std::min(rect.y1, live.height);
        if (x0 >= x1 || y0 >= y1) {
            return;
        }
        for (std::int32_t y = y0; y < y1; ++y) {
            const std::size_t first = live.tileIndex(x0, y);
            const std::size_t count = static_cast<std::size_t>(x1 - x0);
            std::copy_n(live.objects.begin() + static_cast<std::ptrdiff_t>(first), count,
                        m_objects.begin() + static_cast<std::ptrdiff_t>(first));
            std::copy_n(live.overlays.begin() + static_cast<std::ptrdiff_t>(first), count,
                        m_overlays.begin() + static_cast<std::ptrdiff_t>(first));
            std::copy_n(live.locks.begin() + static_cast<std::ptrdiff_t>(first), count,
                        m_locks.begin() + static_cast<std::ptrdiff_t>(first));
            std::copy_n(live.deposits.begin() + static_cast<std::ptrdiff_t>(first), count,
                        m_deposits.begin() + static_cast<std::ptrdiff_t>(first));
            // The entries of this row stay as remembered.
            const auto rowStart = static_cast<std::uint32_t>(first);
            const auto rowEnd = static_cast<std::uint32_t>(first + count);
            for (auto it = std::ranges::lower_bound(m_entries, rowStart, {}, &sim::SeenTile::tile);
                 it != m_entries.end() && it->tile < rowEnd; ++it) {
                m_objects[it->tile] = it->object;
                m_overlays[it->tile] = static_cast<std::uint8_t>(it->overlay);
                m_locks[it->tile] = static_cast<std::uint8_t>(it->lock);
                m_deposits[it->tile] = it->deposit;
            }
        }
    }

    sim::TerrainView SeenTerrainView::view(const sim::World& world) const {
        sim::TerrainView result = world.terrainView();
        if (m_active) {
            result.objects = m_objects;
            result.overlays = m_overlays;
            result.locks = m_locks;
            result.deposits = m_deposits;
        }
        return result;
    }

    std::span<const sim::FieldEntry> SeenTerrainView::fields(const sim::World& world) const {
        return m_active ? std::span<const sim::FieldEntry>(m_fields) : world.fields();
    }

    void SeenTerrainView::rebuildFields(const sim::World& world) {
        m_fields.clear();
        for (const sim::FieldEntry& field : world.fields()) {
            if (entryAt(m_entries, field.tile) == nullptr) {
                m_fields.push_back(field);
            }
        }
        for (const sim::SeenTile& entry : m_entries) {
            if (entry.fieldKind != sim::SeenTile::kNoField) {
                m_fields.push_back({.tile = entry.tile,
                                    .kind = static_cast<sim::FieldKind>(entry.fieldKind),
                                    .age = entry.fieldAge,
                                    .stubble = entry.fieldStubble});
            }
        }
        std::ranges::sort(m_fields, {}, &sim::FieldEntry::tile);
    }

}
