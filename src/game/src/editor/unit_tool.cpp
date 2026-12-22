#include "unit_tool.hpp"

#include "tile_line.hpp"

#include <kr/game/group_panel.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <algorithm>
#include <limits>

namespace kr::game {

    std::vector<UnitField> editorUnitFields(const content::SimData& sim) {
        // GUI.rxx button pictures: a citizen's is this plus the type id, the others' run in type order.
        constexpr std::int32_t kCitizenIconBase = 141;
        constexpr std::array<std::int32_t, 14> kWarriorIcons{61, 62, 63, 64, 65, 66, 67,
                                                             68, 69, 70, 79, 80, 81, 82};
        constexpr std::int32_t kFirstAnimalIcon = 71;
        // The animals' names are a run of their own, not found by unit.dat record.
        constexpr std::uint32_t kFirstAnimalNameText = 698;

        const data::UnitTypeTable& table = sim.unitDefinitions.types;
        std::vector<std::string> trains;
        std::vector<std::string> equips;
        for (const data::HouseTypeDefinition& house : sim.houseTypes.types) {
            trains.insert(trains.end(), house.trains.begin(), house.trains.end());
            equips.insert(equips.end(), house.equips.begin(), house.equips.end());
        }

        std::vector<UnitField> fields;
        const auto add = [&](const data::UnitTypeDefinition& type, UnitField::Group group,
                             std::int32_t icon) {
            fields.push_back(
                {.type = static_cast<sim::UnitType>(type.id),
                 .kind = type.kind,
                 .group = group,
                 .shoal = table.rules.fishType == type.id,
                 .icon = icon,
                 .nameText = type.kind == data::UnitKind::Animal
                                 ? kFirstAnimalNameText + static_cast<std::uint32_t>(icon - kFirstAnimalIcon)
                                 : kUnitNameFirstText + type.datRecord});
        };
        for (const std::string& key : trains) {
            if (const std::optional<std::size_t> id = table.idOfKey(key)) {
                add(table.types[*id], UnitField::Group::Citizens,
                    kCitizenIconBase + static_cast<std::int32_t>(*id));
            }
        }
        std::size_t warriors = 0;
        std::int32_t animals = 0;
        for (const data::UnitTypeDefinition& type : table.types) {
            if (type.kind == data::UnitKind::Warrior && warriors < kWarriorIcons.size()) {
                const bool barracks = std::ranges::find(equips, type.key) != equips.end();
                add(type, barracks ? UnitField::Group::Barracks : UnitField::Group::TownHall,
                    kWarriorIcons[warriors++]);
            } else if (type.kind == data::UnitKind::Animal) {
                add(type, UnitField::Group::Animals, kFirstAnimalIcon + animals++);
            }
        }
        return fields;
    }

    void UnitTool::setCount(std::int32_t count) noexcept {
        m_count = std::clamp(count, 1, mapdoc::kMaxPlacedGroupSize);
    }

    void UnitTool::setColumns(std::int32_t columns) noexcept {
        m_columns = std::clamp(columns, 1, mapdoc::kMaxPlacedGroupColumns);
    }

    void UnitTool::setFish(std::int32_t fish) noexcept {
        m_fish = std::clamp(fish, 1, mapdoc::kMaxFishAmount);
    }

    void UnitTool::rightClick() {
        const int step = m_turnBack ? sim::kDirectionCount - 1 : 1;
        m_direction =
            static_cast<sim::Direction>((static_cast<int>(m_direction) + step) % sim::kDirectionCount);
    }

    void UnitTool::press(EditorSession&, sim::TilePos, platform::MouseButton button) {
        m_strokeErases = button == platform::MouseButton::Right || m_erase;
        m_last.reset();
        m_groupTried = false;
    }

    void UnitTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t) {
        const sim::World& world = session.display.world();
        if (!m_strokeErases && warrior()) {
            // One group a press, wherever the pointer goes afterwards.
            if (!m_groupTried) {
                mapdoc::placeGroup(session.document.openStroke(), world, session.player, m_unit->type, tile,
                                   m_direction, m_count, m_columns);
                m_groupTried = true;
            }
            return;
        }
        forEachOnLine(m_last, tile, [&](sim::TilePos at) {
            mapdoc::Stroke& stroke = session.document.openStroke();
            if (m_strokeErases) {
                mapdoc::eraseUnitAt(stroke, at);
            } else if (m_unit && m_unit->kind == data::UnitKind::Citizen) {
                mapdoc::placeCitizen(stroke, world, session.player, m_unit->type, at);
            } else if (m_unit) {
                mapdoc::placeAnimal(stroke, world, m_unit->type, at, m_fish);
            }
        });
        m_last = tile;
    }

    void UnitTool::cursorMarks(const EditorSession& session, sim::TilePos tile, bool stroking,
                               std::vector<CursorMark>& out) const {
        const content::MapDocument& document = session.document.data();
        if (stroking ? m_strokeErases : m_erase) {
            const mapdoc::UnitTarget target = mapdoc::unitTargetAt(document, tile);
            if (target.kind == mapdoc::UnitTargetKind::Nothing) {
                out.push_back({tile, CursorMarkKind::Block});
            } else if (target.kind == mapdoc::UnitTargetKind::Unit) {
                out.push_back({tile, CursorMarkKind::OkQuad});
            } else {
                for (const auto& member : document.map.groups[target.index].members) {
                    out.push_back({member.tile, CursorMarkKind::OkQuad});
                }
            }
            return;
        }
        // While placing, what was just put down would be marked as in the way of the next one.
        if (stroking || !m_unit) {
            return;
        }
        const sim::World& world = session.display.world();
        if (!warrior()) {
            if (!mapdoc::canPlaceUnit(document, world, m_unit->type, tile)) {
                out.push_back({tile, CursorMarkKind::Block});
            }
            return;
        }
        const std::vector<mapdoc::GroupSlot> slots =
            mapdoc::planGroup(document, world, m_unit->type, tile, m_direction, m_count, m_columns);
        if (slots.empty()) {
            out.push_back({tile, CursorMarkKind::Block});
        }
        for (const mapdoc::GroupSlot& slot : slots) {
            if (!slot.free()) {
                out.push_back({slot.tile, CursorMarkKind::Block});
            }
        }
    }

    void UnitTool::cursorSprites(const EditorSession& session, sim::TilePos tile, bool stroking,
                                 render::WorldSpriteLayer& sprites) const {
        if (stroking || !m_unit) {
            return;
        }
        const content::MapDocument& document = session.document.data();
        const sim::World& world = session.display.world();
        const data::UnitTypeTable& types = world.unitDefinitions().types;
        const UnitSpriteArchive archive{sprites.geometry(render::WorldArchive::Units),
                                        sprites.archiveBase(render::WorldArchive::Units)};
        const auto team =
            static_cast<std::uint8_t>(m_unit->kind == data::UnitKind::Animal ? 0 : session.player + 1);
        std::vector<render::SpriteInstance> ghost;
        const auto add = [&](sim::TilePos at, sim::Direction direction, bool flag) {
            addStandingUnit(types, *m_unitDat, archive, world.terrainView(),
                            {.type = m_unit->type,
                             .tile = at,
                             .direction = direction,
                             .team = team,
                             .fishCount = static_cast<std::uint8_t>(m_unit->shoal ? m_fish : 0),
                             .flag = flag},
                            ghost);
        };
        if (warrior()) {
            const std::vector<mapdoc::GroupSlot> slots =
                mapdoc::planGroup(document, world, m_unit->type, tile, m_direction, m_count, m_columns);
            for (std::size_t i = 0; i < slots.size(); ++i) {
                if (slots[i].stands) {
                    add(*slots[i].stands, m_direction, i == 0); // the leader comes first
                }
            }
        } else if (mapdoc::canPlaceUnit(document, world, m_unit->type, tile)) {
            add(tile, sim::Direction::S, false);
        }
        // Over everything on the map, and among itself as units are.
        for (render::SpriteInstance& sprite : ghost) {
            sprite.sortKey += std::numeric_limits<std::int32_t>::max() / 2;
            sprite.reveal = render::kRevealGhost;
        }
        sprites.addSprites(ghost);
    }

}
