#include "check_view.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/camera.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kPlayerText = 273; // "Player %d"
        constexpr std::uint32_t kErrorColor = 0xFF4040FFU;
        constexpr std::uint32_t kCurrentColor = 0xFF00FFFFU;
        constexpr int kRowHeight = 36;
        constexpr int kRows = 10;

        std::uint32_t textOf(mapdoc::ProblemKind kind) noexcept {
            return data::kTextEditorProblemBase + static_cast<std::uint32_t>(kind);
        }

        // Whom and where, as "Player 2, (13, 8) x4", with tiles counted from 1 as the readout counts them.
        std::string placeOf(const data::LocalizedTexts& texts, const mapdoc::Problem& problem) {
            std::string place;
            if (problem.player) {
                place = texts.text(kPlayerText);
                if (const std::size_t at = place.find("%d"); at != std::string::npos) {
                    place.replace(at, 2, std::to_string(*problem.player + 1));
                }
            }
            if (problem.tile) {
                place += std::string(place.empty() ? "" : ", ") + "(" + std::to_string(problem.tile->x + 1) +
                         ", " + std::to_string(problem.tile->y + 1) + ")";
            }
            if (problem.count > 1) {
                place += " x" + std::to_string(problem.count);
            }
            return place;
        }

    }

    ProblemList::ProblemList(ui::UiTree& tree, const data::LocalizedTexts& texts)
        : TablessPage(tree), m_texts(&texts) {
        addTitle(tree, texts.text(data::kTextEditorProblems));
        m_list = tree.addColumnList({0, 0, ui::kSidePageWidth, kRows * kRowHeight}, root());
        tree.control(m_list).font = ui::FontId::Grey;
        ui::ColumnListState& list = tree.columnList(m_list);
        list.columns = {{}};
        list.showHeader = false;
        list.rowHeight = kRowHeight;
        list.subTextColumn = 0;
        list.hintWhenShort = true;
        m_none = tree.addLabel({0, 0, ui::kSidePageWidth, ui::kSidePageTitleHeight},
                               texts.text(data::kTextEditorNoProblems), ui::FontId::Grey, root(),
                               ui::TextAlign::Center);
    }

    void ProblemList::set(std::vector<mapdoc::Problem> problems) {
        std::optional<std::size_t> current;
        if (m_current) {
            const auto found = std::ranges::find(problems, m_problems[*m_current]);
            if (found != problems.end()) {
                current = static_cast<std::size_t>(found - problems.begin());
            }
        }
        m_problems = std::move(problems);
        m_current = current;
        m_stale = true;
    }

    void ProblemList::fill(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        for (std::size_t i = 0; i < m_problems.size(); ++i) {
            const mapdoc::Problem& problem = m_problems[i];
            const std::uint32_t color = m_current == i                  ? kCurrentColor
                                        : mapdoc::isError(problem.kind) ? kErrorColor
                                                                        : ui::kWhite;
            list.addRow(static_cast<int>(i), {m_texts->text(textOf(problem.kind))}, {},
                        placeOf(*m_texts, problem), {color});
        }
        m_stale = false;
    }

    void ProblemList::refresh(ui::UiTree& tree, const EditorSession&) {
        if (m_stale) {
            fill(tree);
        }
        tree.control(m_list).visible = !m_problems.empty();
        tree.control(m_none).visible = m_problems.empty();
    }

    std::optional<sim::TilePos> ProblemList::pick(ui::UiTree& tree, const ui::UiUpdate& update) {
        std::optional<sim::TilePos> place;
        for (const ui::UiListSelect& select : update.selections) {
            const auto index = static_cast<std::size_t>(select.key);
            if (select.control != m_list || index >= m_problems.size()) {
                continue;
            }
            m_current = index;
            place = m_problems[index].tile;
            m_stale = true;
            // So that a press on the same row reports again, after the camera has been moved elsewhere.
            tree.columnList(m_list).setSelectedKey(ui::kNoListKey);
        }
        return place;
    }

    std::optional<sim::TilePos> ProblemList::next() {
        const std::size_t first = m_current ? *m_current + 1 : 0;
        for (std::size_t step = 0; step < m_problems.size(); ++step) {
            const std::size_t index = (first + step) % m_problems.size();
            if (m_problems[index].tile) {
                m_current = index;
                m_stale = true;
                return m_problems[index].tile;
            }
        }
        return std::nullopt;
    }

    CheckView::CheckView(ui::UiTree& tree, ui::ControlId strip, ui::Box box, const EditorContext& context)
        : m_list(tree, context.ui.texts()) {
        constexpr std::int32_t kProblemsSprite = 54; // GUI.rxx
        m_button = tree.addButton(box, tree.gui(kProblemsSprite), strip);
        tree.control(m_button).hint = context.ui.texts().text(data::kTextEditorProblems);
        // Over the button's lower right corner, on a darkened plate that keeps it readable on the stone.
        m_plate = tree.addBevel({}, strip);
        tree.control(m_plate).edgeAlpha = 0.0F;
        tree.control(m_plate).backAlpha = 0.7F;
        m_count = tree.addLabel({box.x, box.y + 25, box.width - 4, 9}, {}, ui::FontId::Mini, strip,
                                ui::TextAlign::Right);
        tree.control(m_count).textColor = ui::kStatsShortageColor;
    }

    void CheckView::handle(const EditorFrame& frame) {
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.control == m_button && click.button == platform::MouseButton::Left) {
                if (m_list.isOpen()) {
                    m_list.close();
                } else {
                    m_list.open();
                }
            }
        }
        std::optional<sim::TilePos> place = m_list.pick(frame.tree, frame.update);
        if (frame.input.wasPressed(platform::Key::F3)) {
            place = m_list.next();
        }
        if (place) {
            const Camera before = frame.camera;
            const Camera target = cameraOnTile(*place);
            frame.camera.centreX = target.centreX;
            frame.camera.centreY = target.centreY;
            clampCamera(frame.camera, before, frame.cameraMap, frame.map.size);
        }
    }

    void CheckView::refresh(ui::UiTree& tree, const EditorSession& session) {
        // A stroke raises the revision only when it ends, but the document changes while it is open.
        if (!session.document.strokeOpen() && m_checked != session.document.revision()) {
            m_checked = session.document.revision();
            m_list.set(mapdoc::checkMap(session.document.data(), session.display.world()));
        }
        tree.control(m_button).down = m_list.isOpen();
        const std::string count = m_list.count() == 0 ? std::string{} : std::to_string(m_list.count());
        const ui::Box label = tree.control(m_count).box;
        const int width = static_cast<int>(count.size()) * 6 + 3;
        tree.control(m_plate).box = {label.x + label.width - width + 1, label.y, width, label.height};
        tree.control(m_plate).visible = !count.empty();
        tree.control(m_count).text = count;
    }

}
