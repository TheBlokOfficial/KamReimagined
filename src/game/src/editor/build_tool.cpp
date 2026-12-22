#include "build_tool.hpp"

#include "tile_line.hpp"

#include <kr/data/house_footprint.hpp>
#include <kr/mapdoc/place.hpp>
#include <kr/sim/build_query.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        bool unitOn(const content::MapDocument& document, sim::TilePos tile) {
            const auto there = [tile](const auto& unit) { return unit.tile == tile; };
            return std::ranges::any_of(document.map.units, there) ||
                   std::ranges::any_of(document.map.groups, [&](const auto& group) {
                       return std::ranges::any_of(group.members, there);
                   });
        }

        void addEraseMarks(const EditorSession& session, sim::TilePos tile, std::vector<CursorMark>& out) {
            const content::MapDocument& document = session.document.data();
            const sim::World& world = session.display.world();
            const mapdoc::EraseTarget target = mapdoc::eraseTargetAt(document, world, tile);
            if (target.kind == mapdoc::EraseKind::Nothing) {
                out.push_back({tile, CursorMarkKind::Block});
            } else if (target.kind == mapdoc::EraseKind::House) {
                // A house goes whole, so all its ground is marked.
                const content::MissionHouse& house = document.map.houses[target.index];
                data::forEachFootprintTile(world.houseTypes().types[house.type], house.x, house.y,
                                           [&out](data::FootprintTile at, data::HousePlanTile) {
                                               out.push_back({{at.x, at.y}, CursorMarkKind::OkQuad});
                                           });
            } else {
                out.push_back({tile, CursorMarkKind::OkQuad});
            }
        }

    }

    void BuildTool::stepStage(sim::FieldKind kind, int steps, std::size_t count) noexcept {
        if (count == 0) {
            return;
        }
        std::uint8_t& stage = kind == sim::FieldKind::Corn ? m_cornStage : m_wineStage;
        const int size = static_cast<int>(count);
        stage = static_cast<std::uint8_t>(((stage + steps) % size + size) % size);
    }

    void BuildTool::press(EditorSession&, sim::TilePos, platform::MouseButton button) {
        m_stroke = button == platform::MouseButton::Right ? ui::BuildMode::Erase : m_mode;
        m_last.reset();
        m_houseTried = false;
    }

    void BuildTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t) {
        const sim::World& world = session.display.world();
        if (m_stroke == ui::BuildMode::House) {
            // One house a press, wherever the pointer goes afterwards.
            if (!m_houseTried) {
                mapdoc::placeHouse(session.document.openStroke(), world, session.player, m_house, tile);
                m_houseTried = true;
            }
            return;
        }
        forEachOnLine(m_last, tile, [&](sim::TilePos at) {
            mapdoc::Stroke& stroke = session.document.openStroke();
            switch (m_stroke) {
            case ui::BuildMode::Road:
                mapdoc::placeRoad(stroke, world, session.player, at);
                break;
            case ui::BuildMode::Field:
                mapdoc::placeField(stroke, world, session.player, at, sim::FieldKind::Corn, m_cornStage);
                break;
            case ui::BuildMode::Wine:
                mapdoc::placeField(stroke, world, session.player, at, sim::FieldKind::Wine, m_wineStage);
                break;
            case ui::BuildMode::Erase:
                mapdoc::eraseAt(stroke, world, at);
                break;
            default:
                break;
            }
        });
        m_last = tile;
    }

    void BuildTool::cursorMarks(const EditorSession& session, sim::TilePos tile, bool stroking,
                                std::vector<CursorMark>& out) const {
        const ui::BuildMode mode = stroking ? m_stroke : m_mode;
        if (mode == ui::BuildMode::None) {
            return;
        }
        if (mode == ui::BuildMode::Erase) {
            addEraseMarks(session, tile, out);
            return;
        }
        const content::MapDocument& document = session.document.data();
        const sim::World& world = session.display.world();
        std::vector<CursorMark> marks =
            cursorOverlay(world, sim::BuildQueryInputs{}, session.player, mode, m_house, tile, false);
        const auto asBlocked = [&marks] {
            for (CursorMark& mark : marks) {
                if (mark.kind == CursorMarkKind::OkQuad) {
                    mark.kind = CursorMarkKind::Block;
                }
            }
        };
        // The match's check knows nothing of the editor's own rules: no unit under what is placed, and a
        // field takes a new stage where one of its kind lies.
        if (mode == ui::BuildMode::House) {
            const bool refusedByEditorOnly =
                std::ranges::all_of(marks,
                                    [](const CursorMark& mark) {
                                        return mark.kind == CursorMarkKind::OkQuad ||
                                               mark.kind == CursorMarkKind::Entrance;
                                    }) &&
                !mapdoc::canPlaceHouse(document, world, session.player, m_house, tile);
            if (refusedByEditorOnly) {
                asBlocked();
            }
        } else {
            const mapdoc::EraseTarget there = mapdoc::eraseTargetAt(document, world, tile);
            const sim::FieldKind kind =
                mode == ui::BuildMode::Field ? sim::FieldKind::Corn : sim::FieldKind::Wine;
            if (mode != ui::BuildMode::Road && there.kind == mapdoc::EraseKind::Field &&
                document.map.fields[there.index].kind == kind) {
                marks.assign({{tile, CursorMarkKind::OkQuad}});
            } else if (unitOn(document, tile)) {
                asBlocked();
            }
        }
        out.insert(out.end(), marks.begin(), marks.end());
    }

}
