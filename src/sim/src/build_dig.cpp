#include <kr/data/house_footprint.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

// A builder digs its Fenced site tile by tile (economy-g2-construction.md S5-S7, ADR-0018 point 8).

namespace kr::sim {

    namespace {

        // S5: the footprint tiles bottom-right first, top-left last.
        struct DigOrder {
            std::array<TilePos, kMaxDigTiles> tiles{};
            std::uint8_t count = 0;
        };

        [[nodiscard]] DigOrder digOrder(const data::HouseTypeDefinition& type, const House& site) {
            DigOrder order;
            data::forEachFootprintTile(type, site.x, site.y,
                                       [&](data::FootprintTile at, data::HousePlanTile) {
                                           order.tiles[order.count++] = TilePos{.x = at.x, .y = at.y};
                                       });
            std::reverse(order.tiles.begin(), order.tiles.begin() + order.count);
            return order;
        }

        // The ticks left on a tile's work after which a flatten runs (S6): the ends of the 2nd and 3rd
        // segments; the 4th ends at 0 with two.
        constexpr std::uint8_t kFlattenAt[] = {kDigTicks / 2, kDigTicks / 4};

    }

    void World::updateDig(EntityId<Unit> id, Unit& unit, BuildTask& task) {
        House* site = m_houses.isAlive(task.site) ? m_houses.get(task.site) : nullptr;
        if (site == nullptr || site->buildState != BuildState::Fenced) {
            dropBuild(id);
            return;
        }
        if (task.phase == BuildPhase::WalkOut) {
            updateWalkOut(id, unit, task, *site);
            return;
        }
        const data::HouseTypeDefinition& type = m_houseTypes.types[site->type];
        const DigOrder order = digOrder(type, *site);
        const TilePos tile = order.tiles[task.tileIndex];
        if (task.ticksLeft == 0) {
            // S6: an unreachable tile, or a walk that ended away from it, ends the task; the site stays
            // Fenced (not dropBuild, which demolishes it, S11).
            if (unit.tile != tile) {
                if (task.walking || !walkUnitTo(id, RouteGoal{.target = tile})) {
                    unit.action = StayAction{};
                    unit.task = NoTask{};
                    return;
                }
                task.walking = true;
                return;
            }
            task.walking = false;
            task.ticksLeft = kDigTicks;
            // S6: the digging plays Work1 from its first frame for the tile's whole work.
            unit.action =
                StayAction{.ticksLeft = 0, .locked = true, .anim = data::UnitAction::Work1, .animate = true};
            unit.animStep = 0;
            return;
        }
        --task.ticksLeft;
        if (std::ranges::find(kFlattenAt, task.ticksLeft) != std::end(kFlattenAt)) {
            flattenSiteTile(tile);
        }
        if (task.ticksLeft > 0) {
            return;
        }
        flattenSiteTile(tile);
        flattenSiteTile(tile);
        // S7: the tile is dug.
        m_terrain.setTileLock(tile.x, tile.y, TileLock::Digged);
        m_terrain.setTileObject(tile.x, tile.y, Terrain::kNoObject);
        const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y));
        if (const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
            field != m_fields.end() && field->tile == index) {
            m_fields.erase(field);
            m_tickDirty.include(tile.x, tile.y, TerrainDirtyMask::Field);
        }
        TileRect changed{tile.x - 1, tile.y - 1, tile.x + 2, tile.y + 2};
        if (task.tileIndex == 0) {
            const data::FootprintTile entrance = data::entranceTile(type, site->x, site->y);
            site->entranceHadRoad = m_terrain.overlayAt(entrance.x, entrance.y) == TileOverlay::Road;
            setTileOverlay({.x = entrance.x, .y = entrance.y}, TileOverlay::Road);
            changed = TileRect{std::min(changed.x0, entrance.x - 1), std::min(changed.y0, entrance.y - 1),
                               std::max(changed.x1, entrance.x + 2), std::max(changed.y1, entrance.y + 2)};
        }
        m_passability.update(m_terrain, m_passabilityRules, changed);
        m_logisticsDirty = true;
        pushOffDugTile(tile, id);
        // The walk-out keeps the last index, so a save checks it against kMaxDigTiles.
        if (task.tileIndex + 1 < order.count) {
            ++task.tileIndex;
            return;
        }
        task.phase = BuildPhase::WalkOut;
        unit.action = StayAction{};
        updateWalkOut(id, unit, task, *site);
    }

    std::optional<World::DigStep> World::firstUndugStep(const House& site) const {
        const DigOrder order = digOrder(m_houseTypes.types[site.type], site);
        for (std::uint8_t index = 0; index < order.count; ++index) {
            const TilePos tile = order.tiles[index];
            if (m_terrain.lockAt(tile.x, tile.y) != TileLock::Digged) {
                return DigStep{.index = index, .tile = tile};
            }
        }
        return std::nullopt;
    }

    void World::updateWalkOut(EntityId<Unit> id, Unit& unit, BuildTask& task, const House& site) {
        if (!task.walking) {
            std::optional<TilePos> exit = siteExitTile(id, unit, WorkSalt::ExitTile);
            if (!exit) {
                const data::FootprintTile entrance =
                    data::entranceTile(m_houseTypes.types[site.type], site.x, site.y);
                exit = TilePos{.x = entrance.x, .y = entrance.y + 1};
            }
            // The route may still cross the site's Digged tiles (digWalkMask holds until the task ends).
            if (walkUnitTo(id, RouteGoal{.target = *exit})) {
                task.walking = true;
                return;
            }
        }
        dropBuild(id);
    }

    std::optional<TileMask> World::digWalkMask(const Unit& unit) const {
        const auto* task = std::get_if<BuildTask>(&unit.task);
        // A builder hitting a site walks around it, not over its dug tiles.
        const House* site =
            task != nullptr && task->phase < BuildPhase::Approach && m_houses.isAlive(task->site)
                ? m_houses.get(task->site)
                : nullptr;
        if (site == nullptr) {
            return std::nullopt;
        }
        const auto size = static_cast<std::int32_t>(data::kHousePlanSize);
        TileMask mask{.origin = {site->x - static_cast<std::int32_t>(data::kHousePlanPositionColumn),
                                 site->y - static_cast<std::int32_t>(data::kHousePlanPositionRow)},
                      .width = size,
                      .height = size,
                      .tiles = std::vector<std::uint8_t>(data::kHousePlanSize * data::kHousePlanSize, 0)};
        data::forEachFootprintTile(m_houseTypes.types[site->type], site->x, site->y,
                                   [&](data::FootprintTile at, data::HousePlanTile) {
                                       const auto offset = static_cast<std::size_t>(
                                           (at.y - mask.origin.y) * size + (at.x - mask.origin.x));
                                       mask.tiles[offset] =
                                           m_terrain.lockAt(at.x, at.y) == TileLock::Digged ? 1 : 0;
                                   });
        return mask;
    }

    bool World::digWalkable(const Unit& unit, TilePos tile) const {
        const std::optional<TileMask> mask = digWalkMask(unit);
        return mask && mask->contains(tile);
    }

}
