#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <limits>
#include <utility>

namespace kr::mapdoc {

    namespace {

        const data::UnitTypeDefinition* unitType(const sim::World& display, sim::UnitType type) {
            const auto& types = display.unitDefinitions().types.types;
            const auto index = static_cast<std::size_t>(type);
            return index < types.size() ? &types[index] : nullptr;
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

        // The tiles of the map that a unit or a house of the document holds. A recruit inside a barracks
        // holds none. The ignored unit or group, one being moved, holds none either.
        class TakenTiles {
        public:
            TakenTiles(const content::MapDocument& document, const sim::World& display,
                       const content::MissionUnit* ignoredUnit = nullptr,
                       const content::MissionGroup* ignoredGroup = nullptr)
                : m_width(document.map.terrain.width()), m_height(document.map.terrain.height()),
                  m_taken(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), false) {
                for (const content::MissionUnit& unit : document.map.units) {
                    if (&unit != ignoredUnit) {
                        take(unit.tile);
                    }
                }
                for (const content::MissionGroup& group : document.map.groups) {
                    if (&group == ignoredGroup) {
                        continue;
                    }
                    for (const auto& member : group.members) {
                        take(member.tile);
                    }
                }
                const auto& houseTypes = display.houseTypes().types;
                for (const content::MissionHouse& house : document.map.houses) {
                    if (house.type < houseTypes.size()) {
                        data::forEachFootprintTile(houseTypes[house.type], house.x, house.y,
                                                   [this](data::FootprintTile tile, data::HousePlanTile) {
                                                       take({tile.x, tile.y});
                                                   });
                    }
                }
            }

            void take(sim::TilePos tile) {
                if (contains(tile)) {
                    m_taken[index(tile)] = true;
                }
            }
            // False also off the map.
            [[nodiscard]] bool free(sim::TilePos tile) const {
                return contains(tile) && !m_taken[index(tile)];
            }

        private:
            [[nodiscard]] bool contains(sim::TilePos tile) const noexcept {
                return sim::isPlaceableTile(tile, m_width, m_height);
            }
            [[nodiscard]] std::size_t index(sim::TilePos tile) const noexcept {
                return static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(m_width) +
                       static_cast<std::size_t>(tile.x);
            }

            std::int32_t m_width;
            std::int32_t m_height;
            std::vector<bool> m_taken;
        };

        bool canStand(const TakenTiles& taken, const sim::World& display,
                      const data::UnitTypeDefinition& type, sim::TilePos tile) {
            return taken.free(tile) &&
                   display.passability().passable(tile.x, tile.y, passabilityOf(type.passability));
        }

        // The places of `count` men around a leader who can stand on `origin`, the leader first.
        // `definitionOf(i)` is the type of man i. The tiles given out are taken.
        template <typename DefinitionOf>
        std::vector<GroupSlot> formation(TakenTiles& taken, const content::MapDocument& document,
                                         const sim::World& display, sim::TilePos origin,
                                         sim::Direction direction, std::int32_t count, std::int32_t columns,
                                         const DefinitionOf& definitionOf) {
            const std::int32_t width = document.map.terrain.width();
            const std::int32_t height = document.map.terrain.height();
            const sim::PassabilityCache& passability = display.passability();
            // Members stay where the leader can walk, not across a river or a wall of trees from it.
            const sim::AreaId area = passability.walkConnectAt(origin.x, origin.y, sim::Passability::Walk);
            std::vector<GroupSlot> slots;
            for (std::int32_t i = 0; i < count; ++i) {
                const sim::GroupPosition position =
                    sim::positionInGroup(origin, direction, i, columns, width, height);
                if (!position.fits) {
                    continue;
                }
                const data::UnitTypeDefinition& definition = definitionOf(i);
                const auto fits = [&](sim::TilePos tile) {
                    return canStand(taken, display, definition, tile) &&
                           (area == sim::kNoArea ||
                            passability.walkConnectAt(tile.x, tile.y, sim::Passability::Walk) == area);
                };
                const std::optional<sim::TilePos> stands = sim::findPlace(position.tile, width, height, fits);
                if (stands) {
                    taken.take(*stands);
                }
                slots.push_back(
                    {.tile = position.tile, .stands = stands, .member = static_cast<std::size_t>(i)});
            }
            return slots;
        }

        // Units and groups share one creation order, which each list ascends by.
        auto nextCommand(const content::OriginalMap& map) {
            decltype(content::MissionUnit::command) last = 0;
            for (const content::MissionUnit& unit : map.units) {
                last = std::max(last, unit.command);
            }
            for (const content::MissionGroup& group : map.groups) {
                last = std::max(last, group.command);
            }
            return last + 1;
        }

        void addUnit(Stroke& stroke, const sim::World& display, sim::UnitType type, std::uint8_t owner,
                     sim::TilePos tile, std::uint8_t fishCount) {
            stroke.add(content::MissionUnit{.command = nextCommand(stroke.data().map),
                                            .type = type,
                                            .owner = owner,
                                            .tile = tile,
                                            .direction = sim::Direction::S,
                                            .condition =
                                                citizenStartCondition(display.unitDefinitions().types.rules),
                                            .fishCount = fishCount});
        }

    }

    // What the school's graduates start with on average.
    std::int32_t citizenStartCondition(const data::UnitRules& rules) noexcept {
        return rules.maxCondition * rules.startPermille / 1000;
    }

    std::int32_t groupStartCondition(const data::UnitRules& rules) noexcept {
        return rules.maxCondition / 2;
    }

    bool reshapeGroup(Stroke& stroke, const sim::World& display, std::size_t index, sim::Direction direction,
                      std::int32_t columns, std::int32_t count) {
        if (index >= stroke.data().map.groups.size() || stroke.data().map.groups[index].members.empty()) {
            return false;
        }
        content::MissionGroup group = stroke.data().map.groups[index];
        // Planned on a copy without the group, whose own tiles are free to its members.
        content::MapDocument others = stroke.data();
        others.map.groups.erase(others.map.groups.begin() + static_cast<std::ptrdiff_t>(index));
        const sim::World::MemberPlacement leader = group.members.front();
        const std::vector<GroupSlot> slots =
            planGroup(others, display, leader.type, leader.tile, direction, count, columns);
        std::vector<sim::World::MemberPlacement> members;
        for (const GroupSlot& slot : slots) {
            if (slot.stands) {
                members.push_back({.type = leader.type, .tile = *slot.stands, .condition = leader.condition});
            }
        }
        const auto held = static_cast<std::int32_t>(group.members.size());
        if (members.empty() || static_cast<std::int32_t>(members.size()) < std::min(count, held) ||
            (count > held && static_cast<std::int32_t>(members.size()) <= held)) {
            return false;
        }
        group.direction = direction;
        group.unitsPerRow =
            static_cast<std::uint8_t>(std::min(columns, static_cast<std::int32_t>(members.size())));
        group.members = std::move(members);
        const content::MissionGroup& before = stroke.data().map.groups[index];
        const bool same = group.direction == before.direction && group.unitsPerRow == before.unitsPerRow &&
                          std::ranges::equal(group.members, before.members,
                                             [](const auto& a, const auto& b) { return a.tile == b.tile; });
        if (same) {
            return false;
        }
        stroke.replace(EntityKind::Group, index, std::move(group));
        return true;
    }

    bool canPlaceUnit(const content::MapDocument& document, const sim::World& display, sim::UnitType type,
                      sim::TilePos tile) {
        const data::UnitTypeDefinition* definition = unitType(display, type);
        return definition != nullptr && canStand(TakenTiles(document, display), display, *definition, tile);
    }

    bool placeCitizen(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::UnitType type,
                      sim::TilePos tile) {
        const data::UnitTypeDefinition* definition = unitType(display, type);
        if (definition == nullptr || definition->kind != data::UnitKind::Citizen ||
            player >= stroke.data().meta.locations.size() ||
            !canPlaceUnit(stroke.data(), display, type, tile)) {
            return false;
        }
        addUnit(stroke, display, type, player, tile, 0);
        return true;
    }

    bool placeAnimal(Stroke& stroke, const sim::World& display, sim::UnitType type, sim::TilePos tile,
                     std::int32_t fishAmount) {
        const data::UnitTypeDefinition* definition = unitType(display, type);
        if (definition == nullptr || definition->kind != data::UnitKind::Animal) {
            return false;
        }
        const bool shoal = display.unitDefinitions().types.rules.fishType == static_cast<std::uint8_t>(type);
        if ((shoal && (fishAmount < 1 || fishAmount > kMaxFishAmount)) ||
            !canPlaceUnit(stroke.data(), display, type, tile)) {
            return false;
        }
        addUnit(stroke, display, type, sim::kNatureOwner, tile,
                static_cast<std::uint8_t>(shoal ? fishAmount : 0));
        return true;
    }

    std::vector<GroupSlot> planGroup(const content::MapDocument& document, const sim::World& display,
                                     sim::UnitType type, sim::TilePos origin, sim::Direction direction,
                                     std::int32_t count, std::int32_t columns) {
        const data::UnitTypeDefinition* definition = unitType(display, type);
        if (definition == nullptr || definition->kind != data::UnitKind::Warrior || count < 1 ||
            count > kMaxPlacedGroupSize || columns < 1 || columns > kMaxPlacedGroupColumns ||
            static_cast<std::int32_t>(direction) >= sim::kDirectionCount) {
            return {};
        }
        TakenTiles taken(document, display);
        if (!canStand(taken, display, *definition, origin)) {
            return {};
        }
        return formation(
            taken, document, display, origin, direction, count, columns,
            [definition](std::int32_t) -> const data::UnitTypeDefinition& { return *definition; });
    }

    bool placeGroup(Stroke& stroke, const sim::World& display, std::uint8_t player, sim::UnitType type,
                    sim::TilePos origin, sim::Direction direction, std::int32_t count, std::int32_t columns) {
        if (player >= stroke.data().meta.locations.size()) {
            return false;
        }
        const std::vector<GroupSlot> slots =
            planGroup(stroke.data(), display, type, origin, direction, count, columns);
        content::MissionGroup group{.command = nextCommand(stroke.data().map),
                                    .owner = player,
                                    .direction = direction,
                                    .unitsPerRow = 1,
                                    .members = {}};
        const std::int32_t condition = groupStartCondition(display.unitDefinitions().types.rules);
        for (const GroupSlot& slot : slots) {
            if (slot.stands) {
                group.members.push_back({.type = type, .tile = *slot.stands, .condition = condition});
            }
        }
        if (group.members.empty()) {
            return false;
        }
        // A group is no wider than it has members.
        group.unitsPerRow =
            static_cast<std::uint8_t>(std::min(columns, static_cast<std::int32_t>(group.members.size())));
        stroke.add(std::move(group));
        return true;
    }

    std::vector<GroupSlot> planGroupMove(const content::MapDocument& document, const sim::World& display,
                                         std::size_t index, sim::TilePos leader, sim::Direction direction) {
        if (index >= document.map.groups.size() || document.map.groups[index].members.empty() ||
            static_cast<std::int32_t>(direction) >= sim::kDirectionCount) {
            return {};
        }
        const content::MissionGroup& group = document.map.groups[index];
        for (const auto& member : group.members) {
            if (unitType(display, member.type) == nullptr) {
                return {};
            }
        }
        TakenTiles taken(document, display, nullptr, &group);
        const auto definitionOf = [&](std::int32_t i) -> const data::UnitTypeDefinition& {
            return *unitType(display, group.members[static_cast<std::size_t>(i)].type);
        };
        if (!canStand(taken, display, definitionOf(0), leader)) {
            return {};
        }
        // A loaded group may be larger than one that can be placed, so no size limit applies.
        return formation(taken, document, display, leader, direction,
                         static_cast<std::int32_t>(group.members.size()),
                         std::max<std::int32_t>(group.unitsPerRow, 1), definitionOf);
    }

    bool moveGroup(Stroke& stroke, const sim::World& display, std::size_t index, sim::TilePos leader,
                   sim::Direction direction) {
        const std::vector<GroupSlot> slots = planGroupMove(stroke.data(), display, index, leader, direction);
        if (slots.empty()) {
            return false;
        }
        content::MissionGroup group = stroke.data().map.groups[index];
        if (slots.size() != group.members.size() ||
            !std::ranges::all_of(slots, [](const GroupSlot& slot) { return slot.stands.has_value(); }) ||
            (group.members.front().tile == leader && group.direction == direction)) {
            return false;
        }
        for (const GroupSlot& slot : slots) {
            group.members[slot.member].tile = *slot.stands;
        }
        group.direction = direction;
        // Replaced in place: removing the group would drop its march order.
        stroke.replace(EntityKind::Group, index, std::move(group));
        return true;
    }

    bool canMoveUnit(const content::MapDocument& document, const sim::World& display, std::size_t index,
                     sim::TilePos tile) {
        if (index >= document.map.units.size()) {
            return false;
        }
        const content::MissionUnit& unit = document.map.units[index];
        const data::UnitTypeDefinition* definition = unitType(display, unit.type);
        return definition != nullptr &&
               canStand(TakenTiles(document, display, &unit), display, *definition, tile);
    }

    bool moveUnit(Stroke& stroke, const sim::World& display, std::size_t index, sim::TilePos tile,
                  sim::Direction direction) {
        if (!canMoveUnit(stroke.data(), display, index, tile)) {
            return false;
        }
        content::MissionUnit unit = stroke.data().map.units[index];
        if (unit.tile == tile && unit.direction == direction) {
            return false;
        }
        unit.tile = tile;
        unit.direction = direction;
        stroke.replace(EntityKind::Unit, index, std::move(unit));
        return true;
    }

    UnitTarget unitTargetAt(const content::MapDocument& document, sim::TilePos tile) {
        const std::vector<content::MissionUnit>& units = document.map.units;
        for (std::size_t i = 0; i < units.size(); ++i) {
            if (units[i].tile == tile) {
                return {.kind = UnitTargetKind::Unit, .index = i};
            }
        }
        const std::vector<content::MissionGroup>& groups = document.map.groups;
        for (std::size_t i = 0; i < groups.size(); ++i) {
            if (std::ranges::any_of(groups[i].members,
                                    [tile](const auto& member) { return member.tile == tile; })) {
                return {.kind = UnitTargetKind::Group, .index = i};
            }
        }
        return {};
    }

    bool eraseUnitAt(Stroke& stroke, sim::TilePos tile) {
        const UnitTarget target = unitTargetAt(stroke.data(), tile);
        if (target.kind == UnitTargetKind::Nothing) {
            return false;
        }
        stroke.remove(target.kind == UnitTargetKind::Unit ? EntityKind::Unit : EntityKind::Group,
                      target.index);
        return true;
    }

}
