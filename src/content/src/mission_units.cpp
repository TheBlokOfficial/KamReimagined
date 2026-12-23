#include "mission_units.hpp"

#include <kr/sim/placement.hpp>
#include <kr/sim/unit.hpp>

#include <algorithm>
#include <utility>

namespace kr::content::detail {

    namespace {

        constexpr std::uint8_t kCustomKind = 0;
        // The mission start is the same in every match, so its start conditions use one fixed seed (ADR-0002
        // point 5); the command number is the subject, as no unit slot exists yet (economy-g4-people.md C2).
        constexpr std::uint64_t kMissionSeed = 0;
        constexpr std::int32_t kMaxFishCount = 255;
        constexpr std::int32_t kMaxUnitsPerRow = 255; // sim::Group stores it in a byte

        // `index` tells apart the units one command places with their own condition.
        std::int32_t missionCondition(const data::UnitRules& rules, std::uint32_t commandNumber,
                                      std::uint32_t index = 0) noexcept {
            return sim::startCondition(kMissionSeed, commandNumber, index, rules);
        }

        sim::Passability passabilityOf(data::UnitPassability passability) noexcept {
            switch (passability) {
            case data::UnitPassability::Walk:
                return sim::Passability::Walk;
            case data::UnitPassability::Wolf:
                return sim::Passability::Wolf;
            case data::UnitPassability::Fish:
                return sim::Passability::Fish;
            case data::UnitPassability::Crab:
                return sim::Passability::Crab;
            }
            return sim::Passability::Walk;
        }

        sim::TileRect unite(const sim::TileRect& a, const sim::TileRect& b) noexcept {
            return {std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
        }

    }

    std::uint8_t tileBaseOf(const data::TileLook& look,
                            std::span<const data::TileDefinition> tiles) noexcept {
        if (look.baseTile >= tiles.size()) {
            return sim::kTileBaseNone;
        }
        const data::TileDefinition& tile = tiles[look.baseTile];
        const auto flags = static_cast<sim::KindFlags>(
            (tile.walkable ? sim::kKindWalkable : 0U) | (tile.water ? sim::kKindWater : 0U) |
            (tile.sand ? sim::kKindSand : 0U) | (tile.soil ? sim::kKindSoil : 0U) |
            (tile.roadable ? sim::kKindRoadable : 0U));
        return sim::encodeTileBase({look.layers[0].kind != kCustomKind, flags});
    }

    std::string missionWarning(const data::MissionCommand& command, std::optional<std::int32_t> hand,
                               std::string_view problem) {
        std::string text = command.name;
        for (const std::optional<std::int32_t>& parameter : command.params) {
            text += ' ';
            text += parameter ? std::to_string(*parameter) : std::string("?");
        }
        text += hand ? " (player " + std::to_string(*hand) + "): " : std::string(" (no player): ");
        return text + std::string(problem);
    }

    MissionUnits::MissionUnits(const MissionTerrainRules& rules, MissionTerrainState state,
                               MissionTerrainStats& stats)
        : m_rules(rules), m_state(std::move(state)), m_stats(stats), m_occupied(m_state.looks.size(), 0) {
        if (rules.elements.size() == data::kMapElementCount) {
            m_passabilityRules =
                sim::PassabilityRules(rules.kinds, rules.elements.first<data::kMapElementCount>());
        }
    }

    void MissionUnits::playerChanged() noexcept {
        m_lastUnit.reset();
        m_lastGroup.reset();
    }

    void MissionUnits::terrainChanged(sim::TileRect rect) noexcept {
        if (m_scratch) { // before the first unit command the whole map is copied anyway
            m_dirty = m_dirty ? unite(*m_dirty, rect) : rect;
        }
    }

    std::size_t MissionUnits::tileIndex(sim::TilePos tile) const noexcept {
        return m_state.terrain.tileIndex(tile.x, tile.y);
    }

    bool MissionUnits::hasUnit(sim::TilePos tile) const noexcept {
        return m_state.terrain.containsTile(tile.x, tile.y) && m_occupied[tileIndex(tile)] != 0;
    }

    void MissionUnits::copyToScratch(sim::TileRect rect) {
        sim::Terrain& scratch = *m_scratch;
        const sim::Terrain& terrain = m_state.terrain;
        for (std::int32_t y = std::max(rect.y0, 0); y < std::min(rect.y1, terrain.height()); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x < std::min(rect.x1, terrain.width()); ++x) {
                const std::size_t index = terrain.tileIndex(x, y);
                scratch.setTileObject(x, y, terrain.objectAt(x, y));
                scratch.setTileOverlay(x, y, terrain.overlayAt(x, y));
                scratch.setTileLock(
                    x, y, m_state.houseTiles[index] != 0 ? sim::TileLock::House : sim::TileLock::None);
                scratch.setTileBase(x, y, tileBaseOf(m_state.looks[index], m_state.tiles));
            }
        }
        // The corners of the tiles above: vertex columns x0..x1, rows y0..y1.
        for (std::int32_t y = std::max(rect.y0, 0); y <= std::min(rect.y1, terrain.height()); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x <= std::min(rect.x1, terrain.width()); ++x) {
                scratch.setVertexHeight(x, y, m_state.remakeHeights[terrain.vertexIndex(x, y)]);
            }
        }
    }

    void MissionUnits::refreshPassability() {
        if (!m_scratch) {
            m_scratch = m_state.terrain;
            copyToScratch({0, 0, m_scratch->width(), m_scratch->height()});
            m_passability.rebuild(*m_scratch, m_passabilityRules, sim::HeightScale::Remake);
            m_dirty.reset();
        } else if (m_dirty) {
            copyToScratch(*m_dirty);
            m_passability.update(*m_scratch, m_passabilityRules, *m_dirty, sim::HeightScale::Remake);
            m_dirty.reset();
        }
    }

    // KaM Remake: the WalkConnect area a unit placed near `tile` must stay in; 0 (any) off the tiles and
    // on tiles without an area.
    sim::AreaId MissionUnits::walkAreaOf(sim::TilePos tile) const noexcept {
        if (!m_state.terrain.containsTile(tile.x, tile.y)) {
            return sim::kNoArea;
        }
        return m_passability.walkConnectAt(tile.x, tile.y, sim::Passability::Walk);
    }

    // KaM Remake FindPlaceForUnit; every tile of ours is placeable (sim::isPlaceableTile).
    std::optional<sim::TilePos> MissionUnits::findTile(sim::TilePos desired, std::size_t type,
                                                       sim::AreaId area) const {
        const sim::Passability passability = passabilityOf(m_rules.units->types.types[type].passability);
        // Wolves and crabs keep off crop fields; the field lives in the saved look, not in the terrain.
        const bool avoidsFields =
            passability == sim::Passability::Wolf || passability == sim::Passability::Crab;
        const auto canStand = [&](sim::TilePos tile) {
            return m_occupied[tileIndex(tile)] == 0 && m_passability.passable(tile.x, tile.y, passability) &&
                   (area == sim::kNoArea ||
                    m_passability.walkConnectAt(tile.x, tile.y, sim::Passability::Walk) == area) &&
                   !(avoidsFields && m_state.cropField(tile));
        };
        return sim::findPlace(desired, m_state.terrain.width(), m_state.terrain.height(), canStand);
    }

    void MissionUnits::warn(const data::MissionCommand& command, std::optional<std::int32_t> hand,
                            std::string_view problem) {
        m_stats.warnings.push_back(missionWarning(command, hand, problem));
    }

    std::optional<std::size_t> MissionUnits::placeUnit(const data::MissionCommand& command,
                                                       std::optional<std::int32_t> hand,
                                                       const MissionUnit& unit) {
        const auto type = static_cast<std::size_t>(unit.type);
        const std::optional<sim::TilePos> tile = findTile(unit.tile, type, walkAreaOf(unit.tile));
        if (!tile) {
            ++m_stats.unitsRejected;
            warn(command, hand, "no free tile for the unit nearby; it is left out");
            return std::nullopt;
        }
        m_occupied[tileIndex(*tile)] = 1;
        m_units.push_back(unit);
        m_units.back().tile = *tile;
        ++m_stats.units;
        if (m_rules.units->types.types[type].kind == data::UnitKind::Animal) {
            ++m_stats.animals;
        }
        return m_units.size() - 1;
    }

    // SET_UNIT type x y [fish]: one unit facing south; animals (any player or none) belong to nature.
    void MissionUnits::addUnit(const data::MissionCommand& command, std::uint32_t number,
                               std::optional<std::int32_t> hand) {
        const auto scriptId = command.param(0);
        const auto x = command.param(1);
        const auto y = command.param(2);
        if (m_rules.units == nullptr || !x || !y || !m_state.terrain.containsVertex(*x, *y)) {
            return; // KaM Remake: outside PointInMap without a word
        }
        std::optional<std::size_t> type;
        if (scriptId && *scriptId >= 0 && *scriptId < data::kUnitScriptUnitIdCount) {
            type = m_rules.units->types.typeOfScriptUnitId(static_cast<std::uint8_t>(*scriptId));
        }
        if (!type) {
            warn(command, hand, "no such unit type; the command is skipped");
            return;
        }
        const data::UnitTypeDefinition& definition = m_rules.units->types.types[*type];
        const bool animal = definition.kind == data::UnitKind::Animal;
        if (!animal && !hand) {
            return; // people need a current player, as every command but animals
        }
        refreshPassability();
        std::uint8_t fishCount = 0;
        const data::UnitRules& rules = m_rules.units->types.rules;
        if (rules.fishType == *type) {
            const std::int32_t count = command.param(3).value_or(-1);
            fishCount = static_cast<std::uint8_t>(
                count >= 1 && count <= kMaxFishCount ? count : rules.defaultFishCount);
        }
        m_lastUnit = placeUnit(command, hand,
                               {.command = number,
                                .type = static_cast<sim::UnitType>(*type),
                                .owner = animal ? sim::kNatureOwner : static_cast<std::uint8_t>(*hand),
                                .tile = {*x, *y},
                                .direction = sim::Direction::S,
                                .condition = missionCondition(rules, number),
                                .fishCount = fishCount});
    }

    // SET_UNIT_BY_STOCK type: a person on the tile below the entrance of the player's first storehouse.
    void MissionUnits::addUnitByStock(const data::MissionCommand& command, std::uint32_t number,
                                      std::int32_t hand, std::optional<sim::TilePos> storeEntrance) {
        const auto scriptId = command.param(0);
        if (m_rules.units == nullptr || !storeEntrance) {
            return;
        }
        std::optional<std::size_t> type;
        if (scriptId && *scriptId >= 0 && *scriptId < data::kUnitScriptUnitIdCount) {
            type = m_rules.units->types.typeOfScriptUnitId(static_cast<std::uint8_t>(*scriptId));
        }
        if (!type || m_rules.units->types.types[*type].kind == data::UnitKind::Animal) {
            warn(command, hand, "no such person type; the command is skipped");
            return;
        }
        refreshPassability();
        m_lastUnit = placeUnit(command, hand,
                               {.command = number,
                                .type = static_cast<sim::UnitType>(*type),
                                .owner = static_cast<std::uint8_t>(hand),
                                .tile = {storeEntrance->x, storeEntrance->y + 1},
                                .direction = sim::Direction::S,
                                .condition = missionCondition(m_rules.units->types.rules, number),
                                .fishCount = 0});
    }

    // SET_GROUP type x y direction unitsPerRow count (unit-placement.md §4, O5).
    void MissionUnits::addGroup(const data::MissionCommand& command, std::uint32_t number,
                                std::int32_t hand) {
        const auto scriptId = command.param(0);
        const auto x = command.param(1);
        const auto y = command.param(2);
        if (m_rules.units == nullptr || !x || !y || !m_state.terrain.containsVertex(*x, *y)) {
            return;
        }
        std::optional<std::size_t> type;
        if (scriptId && *scriptId >= 0 && *scriptId < data::kUnitScriptGroupIdCount) {
            type = m_rules.units->types.typeOfScriptGroupId(static_cast<std::uint8_t>(*scriptId));
        }
        const auto direction = command.param(3);
        // KaM Remake asserts on these two; a warning keeps the rest of the mission.
        if (!type) {
            warn(command, hand, "no such unit type; the command is skipped");
            return;
        }
        if (!direction || *direction < 0 || *direction >= sim::kDirectionCount) {
            warn(command, hand, "no direction; the command is skipped");
            return;
        }
        const data::UnitTypeDefinition& definition = m_rules.units->types.types[*type];
        const std::int32_t count = std::min(command.param(5).value_or(-1), sim::kMaxGroupParameter);
        const std::int32_t unitsPerRow = std::min(command.param(4).value_or(-1), sim::kMaxGroupParameter);
        if (definition.kind == data::UnitKind::Warrior && unitsPerRow <= 0) {
            warn(command, hand, "no units per row; the command is skipped");
            return;
        }
        m_lastGroup.reset(); // only a warrior group with members becomes the last one
        if (definition.kind == data::UnitKind::Animal) {
            warn(command, hand, "animals form no group; nothing is placed");
            return;
        }
        if (count <= 0) {
            return; // KaM Remake: an empty group vanishes without a word
        }
        refreshPassability();
        const sim::TilePos origin{*x, *y};
        if (definition.kind == data::UnitKind::Citizen) {
            // Citizens come as `count` single units facing south, each with its own condition.
            for (std::int32_t i = 0; i < count; ++i) {
                static_cast<void>(placeUnit(command, hand,
                                            {.command = number,
                                             .type = static_cast<sim::UnitType>(*type),
                                             .owner = static_cast<std::uint8_t>(hand),
                                             .tile = origin,
                                             .direction = sim::Direction::S,
                                             .condition = missionCondition(m_rules.units->types.rules, number,
                                                                           static_cast<std::uint32_t>(i)),
                                             .fishCount = 0}));
            }
            return;
        }
        placeGroup(command, hand,
                   {.command = number,
                    .owner = static_cast<std::uint8_t>(hand),
                    .direction = static_cast<sim::Direction>(*direction),
                    .unitsPerRow = 1,
                    .members = {}},
                   *type, origin, count, unitsPerRow);
    }

    // TKMUnitGroup.Create: one condition for all, members in index order, each near its formation tile
    // and in the WalkConnect area of the origin; a member off the map is skipped without a search.
    void MissionUnits::placeGroup(const data::MissionCommand& command, std::int32_t hand, MissionGroup group,
                                  std::size_t type, sim::TilePos origin, std::int32_t count,
                                  std::int32_t unitsPerRow) {
        const std::int32_t condition = missionCondition(m_rules.units->types.rules, group.command);
        const sim::AreaId area = walkAreaOf(origin);
        for (std::int32_t i = 0; i < count; ++i) {
            const sim::GroupPosition position = sim::positionInGroup(
                origin, group.direction, i, unitsPerRow, m_state.terrain.width(), m_state.terrain.height());
            if (!position.fits) {
                continue;
            }
            if (const auto tile = findTile(position.tile, type, area)) {
                m_occupied[tileIndex(*tile)] = 1;
                group.members.push_back(
                    {.type = static_cast<sim::UnitType>(type), .tile = *tile, .condition = condition});
            }
        }
        const auto placed = static_cast<std::int32_t>(group.members.size());
        if (placed < count) {
            m_stats.unitsRejected += static_cast<std::size_t>(count - placed);
            warn(command, hand,
                 std::to_string(count - placed) + " of " + std::to_string(count) +
                     " members are off the map or have no free tile nearby; they are left out");
        }
        if (placed == 0) {
            return;
        }
        group.unitsPerRow =
            static_cast<std::uint8_t>(std::clamp(unitsPerRow, 1, std::min(placed, kMaxUnitsPerRow)));
        m_stats.units += group.members.size();
        ++m_stats.groups;
        m_groups.push_back(std::move(group));
        m_lastGroup = m_groups.size() - 1;
    }

    // SET_UNIT_FOOD condition: the last unit's condition; -1 keeps the random one.
    void MissionUnits::setUnitFood(const data::MissionCommand& command, std::int32_t hand) {
        if (m_rules.units == nullptr) {
            return;
        }
        if (!m_lastUnit) {
            warn(command, hand, "no unit before it; ignored");
            return;
        }
        const std::int32_t value = command.param(0).value_or(-1);
        if (value != -1) {
            m_units[*m_lastUnit].condition = std::clamp(value, 0, m_rules.units->types.rules.maxCondition);
        }
    }

    // SET_GROUP_FOOD [condition]: every member of the last group; none or -1 is full.
    void MissionUnits::setGroupFood(const data::MissionCommand& command, std::int32_t hand) {
        if (m_rules.units == nullptr) {
            return;
        }
        if (!m_lastGroup) {
            warn(command, hand, "no group before it; ignored");
            return;
        }
        const std::int32_t value = command.param(0).value_or(-1);
        const std::int32_t condition = value == -1
                                           ? m_rules.units->types.rules.maxCondition
                                           : std::clamp(value, 0, m_rules.units->types.rules.maxCondition);
        for (sim::World::MemberPlacement& member : m_groups[*m_lastGroup].members) {
            member.condition = condition;
        }
    }

    // SEND_GROUP x y dir: a march order of the last group. A later one replaces it, as a second order does
    // to a group that has not set out yet.
    void MissionUnits::sendGroup(const data::MissionCommand& command, std::int32_t hand) {
        if (m_rules.units == nullptr) {
            return;
        }
        const auto x = command.param(0);
        const auto y = command.param(1);
        if (!x || !y || !m_state.terrain.containsVertex(*x, *y)) {
            return; // off the map: scripts in the wild carry such orders, so no warning
        }
        if (!m_lastGroup) {
            warn(command, hand, "no group before it; ignored");
            return;
        }
        const auto dir = command.param(2);
        if (!dir || *dir < -1 || *dir >= sim::kDirectionCount) {
            warn(command, hand, "no direction in -1..7; ignored");
            return;
        }
        const MissionGroupOrder order{
            .group = *m_lastGroup,
            .tile = {*x, *y},
            .direction = *dir == -1 ? std::nullopt : std::optional(static_cast<sim::Direction>(*dir))};
        // Groups are numbered as they appear and only the newest is ordered, so its order is the last one.
        if (!m_groupOrders.empty() && m_groupOrders.back().group == order.group) {
            m_groupOrders.back() = order;
        } else {
            m_groupOrders.push_back(order);
        }
    }

    void MissionUnits::leaveHouses() {
        bool current = false;
        // False when no tile near the unit is free of houses and fit for it to stand on.
        const auto moveOut = [&](sim::UnitType type, sim::TilePos& tile) {
            if (m_state.houseTiles[tileIndex(tile)] == 0) {
                return true;
            }
            if (!current) {
                terrainChanged({0, 0, m_state.terrain.width(), m_state.terrain.height()});
                refreshPassability();
                current = true;
            }
            const auto free = findTile(tile, static_cast<std::size_t>(type), sim::kNoArea);
            if (!free) {
                return false;
            }
            m_occupied[tileIndex(tile)] = 0;
            m_occupied[tileIndex(*free)] = 1;
            tile = *free;
            return true;
        };
        const auto leftOut = [&](std::size_t count) {
            if (count != 0) {
                m_stats.units -= count;
                m_stats.unitsRejected += count;
                m_stats.warnings.push_back(std::to_string(count) +
                                           " units under a house have no free tile; they are left out");
            }
        };

        leftOut(std::erase_if(m_units, [&](MissionUnit& unit) {
            const bool stays = moveOut(unit.type, unit.tile);
            if (!stays && m_rules.units->types.types[static_cast<std::size_t>(unit.type)].kind ==
                              data::UnitKind::Animal) {
                --m_stats.animals;
            }
            return !stays;
        }));
        // Orders name their group by index, so the indices follow the groups that stay.
        std::size_t kept = 0;
        std::vector<std::optional<std::size_t>> newIndex;
        newIndex.reserve(m_groups.size());
        for (MissionGroup& group : m_groups) {
            leftOut(std::erase_if(group.members, [&](sim::World::MemberPlacement& member) {
                return !moveOut(member.type, member.tile);
            }));
            if (group.members.empty()) {
                newIndex.emplace_back();
                --m_stats.groups;
                continue;
            }
            group.unitsPerRow =
                static_cast<std::uint8_t>(std::min<std::size_t>(group.unitsPerRow, group.members.size()));
            newIndex.emplace_back(kept++);
        }
        std::erase_if(m_groupOrders, [&](const MissionGroupOrder& order) { return !newIndex[order.group]; });
        for (MissionGroupOrder& order : m_groupOrders) {
            order.group = *newIndex[order.group];
        }
        std::erase_if(m_groups, [](const MissionGroup& group) { return group.members.empty(); });
    }

}
