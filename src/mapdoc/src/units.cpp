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
        // holds none.
        class TakenTiles {
        public:
            TakenTiles(const content::MapDocument& document, const sim::World& display)
                : m_width(document.map.terrain.width()), m_height(document.map.terrain.height()),
                  m_taken(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), false) {
                for (const content::MissionUnit& unit : document.map.units) {
                    take(unit.tile);
                }
                for (const content::MissionGroup& group : document.map.groups) {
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

        // What the school's graduates start with on average.
        std::int32_t citizenCondition(const data::UnitRules& rules) noexcept {
            return rules.maxCondition * rules.startPermille / 1000;
        }

        void addUnit(Stroke& stroke, const sim::World& display, sim::UnitType type, std::uint8_t owner,
                     sim::TilePos tile, std::uint8_t fishCount) {
            stroke.add(
                content::MissionUnit{.command = nextCommand(stroke.data().map),
                                     .type = type,
                                     .owner = owner,
                                     .tile = tile,
                                     .direction = sim::Direction::S,
                                     .condition = citizenCondition(display.unitDefinitions().types.rules),
                                     .fishCount = fishCount});
        }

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
        const std::int32_t width = document.map.terrain.width();
        const std::int32_t height = document.map.terrain.height();
        const sim::PassabilityCache& passability = display.passability();
        // Members stay where the leader can walk, not across a river or a wall of trees from it.
        const sim::AreaId area = passability.walkConnectAt(origin.x, origin.y, sim::Passability::Walk);
        const auto fits = [&](sim::TilePos tile) {
            return canStand(taken, display, *definition, tile) &&
                   (area == sim::kNoArea ||
                    passability.walkConnectAt(tile.x, tile.y, sim::Passability::Walk) == area);
        };
        std::vector<GroupSlot> slots;
        for (std::int32_t i = 0; i < count; ++i) {
            const sim::GroupPosition position =
                sim::positionInGroup(origin, direction, i, columns, width, height);
            if (!position.fits) {
                continue;
            }
            const std::optional<sim::TilePos> stands = sim::findPlace(position.tile, width, height, fits);
            if (stands) {
                taken.take(*stands);
            }
            slots.push_back({.tile = position.tile, .stands = stands});
        }
        return slots;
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
        const std::int32_t condition = display.unitDefinitions().types.rules.maxCondition / 2;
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
