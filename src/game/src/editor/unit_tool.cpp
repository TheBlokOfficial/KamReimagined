#include "unit_tool.hpp"

#include "editor_units.hpp"
#include "tile_line.hpp"

#include <kr/game/group_panel.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/units.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <algorithm>
#include <limits>

namespace kr::game {

    std::uint32_t animalNameText(const data::UnitTypeTable& table, sim::UnitType type) {
        // The animals' names are a run of texts in type order.
        constexpr std::uint32_t kFirstAnimalNameText = 698;
        const auto before = std::ranges::count_if(table.types, [type](const data::UnitTypeDefinition& other) {
            return other.kind == data::UnitKind::Animal && other.id < static_cast<std::uint8_t>(type);
        });
        return kFirstAnimalNameText + static_cast<std::uint32_t>(before);
    }

    std::vector<UnitField> editorUnitFields(const content::SimData& sim) {
        // GUI.rxx button pictures of the animals run in type order, as their names do; neither is found by
        // unit.dat record.
        constexpr std::int32_t kFirstAnimalIcon = 71;

        const data::UnitTypeTable& table = sim.unitDefinitions.types;
        std::vector<UnitField> fields;
        const auto addPeople = [&](const std::vector<std::uint8_t>& ids, UnitField::Group group) {
            for (const std::uint8_t id : ids) {
                const data::UnitTypeDefinition& type = table.types[id];
                fields.push_back({.type = static_cast<sim::UnitType>(id),
                                  .kind = type.kind,
                                  .group = group,
                                  .icon = editorUnitPicture(id),
                                  .nameText = kUnitNameFirstText + type.datRecord});
            }
        };
        const EditorUnitGroups groups = editorUnitGroups(table, sim.houseTypes);
        addPeople(groups.citizens, UnitField::Group::Citizens);
        addPeople(groups.barracks, UnitField::Group::Barracks);
        addPeople(groups.townHall, UnitField::Group::TownHall);
        std::int32_t animals = 0;
        for (const data::UnitTypeDefinition& type : table.types) {
            if (type.kind == data::UnitKind::Animal) {
                fields.push_back({.type = static_cast<sim::UnitType>(type.id),
                                  .kind = type.kind,
                                  .group = UnitField::Group::Animals,
                                  .shoal = table.rules.fishType == type.id,
                                  .icon = kFirstAnimalIcon + animals,
                                  .nameText = animalNameText(table, static_cast<sim::UnitType>(type.id))});
                ++animals;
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
        if (!warrior()) {
            letGo();
            return;
        }
        const int step = m_turnBack ? sim::kDirectionCount - 1 : 1;
        m_direction =
            static_cast<sim::Direction>((static_cast<int>(m_direction) + step) % sim::kDirectionCount);
    }

    void UnitTool::press(EditorSession&, sim::TilePos, platform::MouseButton) {
        m_strokeErases = m_erase;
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
                out.push_back({tile, CursorMarkKind::Doomed});
            } else {
                for (const auto& member : document.map.groups[target.index].members) {
                    out.push_back({member.tile, CursorMarkKind::Doomed});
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
        const auto team =
            static_cast<std::uint8_t>(m_unit->kind == data::UnitKind::Animal ? 0 : session.player + 1);
        std::vector<StandingUnit> ghosts;
        const auto add = [&](sim::TilePos at, sim::Direction direction, bool flag) {
            ghosts.push_back({.type = m_unit->type,
                              .tile = at,
                              .direction = direction,
                              .team = team,
                              .fishCount = static_cast<std::uint8_t>(m_unit->shoal ? m_fish : 0),
                              .flag = flag});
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
        addUnitGhosts(ghosts, world, session.shownTerrain(), *m_unitDat, sprites);
    }

    void addUnitGhosts(std::span<const StandingUnit> units, const sim::World& world,
                       const sim::TerrainView& terrain, const data::UnitDatFile& unitDat,
                       render::WorldSpriteLayer& sprites) {
        const data::UnitTypeTable& types = world.unitDefinitions().types;
        const UnitSpriteArchive archive{sprites.geometry(render::WorldArchive::Units),
                                        sprites.archiveBase(render::WorldArchive::Units)};
        std::vector<render::SpriteInstance> ghost;
        for (const StandingUnit& unit : units) {
            const std::size_t first = ghost.size();
            addStandingUnit(types, unitDat, archive, terrain, unit, ghost);
            // Animals are small and close to the colour of what they live on, so half transparent they
            // vanish into it: they are drawn whole.
            const auto type = static_cast<std::size_t>(unit.type);
            const bool animal = type < types.types.size() && types.types[type].kind == data::UnitKind::Animal;
            for (std::size_t i = first; i < ghost.size(); ++i) {
                // Over everything on the map, and among itself as units are.
                ghost[i].sortKey += std::numeric_limits<std::int32_t>::max() / 2;
                ghost[i].reveal = animal ? render::kRevealFull : render::kRevealGhost;
            }
        }
        sprites.addSprites(ghost);
    }

}
