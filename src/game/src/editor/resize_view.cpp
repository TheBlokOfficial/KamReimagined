#include "resize_view.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/menu/map_editor_list.hpp>
#include <kr/ui/panel_kit.hpp>

#include <charconv>

namespace kr::game {

    namespace {

        constexpr int kRowHeight = 20;
        constexpr int kRowStep = kRowHeight + ui::kSidePageGap;
        constexpr int kRowsY = ui::kSidePageTop;
        constexpr int kLabelWidth = 80;
        constexpr int kStepWidth = 20;
        constexpr int kFieldX = kLabelWidth + kStepWidth;
        constexpr int kFieldWidth = ui::kSidePageWidth - kFieldX - kStepWidth;
        constexpr int kSizeY = kRowsY + 4 * kRowStep;
        constexpr int kMessageY = kSizeY + ui::kSidePageLabelStep + ui::kSidePageGap;
        constexpr int kMessageHeight = 6 * ui::kSidePageLabelHeight;
        constexpr int kApplyY = kMessageY + kMessageHeight + ui::kSidePageGap;
        constexpr int kBackY = kApplyY + ui::kSidePageButtonStep;
        constexpr int kShiftStep = 10;
        // As many as "-1024" takes.
        constexpr std::size_t kFieldLength = 5;

        std::array<std::int32_t*, 4> sidesOf(mapdoc::MapResize& by) {
            return {&by.left, &by.top, &by.right, &by.bottom};
        }

        bool validSide(std::int32_t side) {
            return side >= menu::kMinMapSide && side <= menu::kMaxMapSide;
        }

    }

    ResizeView::ResizeView(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts)
        : m_texts(texts) {
        constexpr std::array<std::uint32_t, 4> kNames{data::kTextEditorResizeLeft, data::kTextEditorResizeTop,
                                                      data::kTextEditorResizeRight,
                                                      data::kTextEditorResizeBottom};
        for (std::size_t i = 0; i < m_sides.size(); ++i) {
            const int y = kRowsY + static_cast<int>(i) * kRowStep;
            Side& side = m_sides[i];
            side.label = tree.addLabel({0, y + 2, kLabelWidth, ui::kSidePageLabelHeight},
                                       texts.text(kNames[i]), ui::FontId::Grey, parent);
            side.minus = tree.addGameButton({kLabelWidth, y, kStepWidth, kRowHeight}, "-", parent);
            side.field = tree.addEdit({kFieldX, y, kFieldWidth, kRowHeight}, parent);
            tree.setEditLimits(side.field, kFieldLength, ui::AllowedChars::SignedDigits);
            side.plus =
                tree.addGameButton({ui::kSidePageWidth - kStepWidth, y, kStepWidth, kRowHeight}, "+", parent);
        }
        m_size = tree.addLabel({0, kSizeY, ui::kSidePageWidth, ui::kSidePageLabelHeight}, {},
                               ui::FontId::Grey, parent, ui::TextAlign::Center);
        m_message = tree.addLabel({0, kMessageY, ui::kSidePageWidth, kMessageHeight}, {}, ui::FontId::Grey,
                                  parent, ui::TextAlign::Center);
        tree.control(m_message).wrap = true;
        m_apply = tree.addGameButton({0, kApplyY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                     texts.text(data::kTextEditorResizeApply), parent);
        m_back = tree.addGameButton({0, kBackY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                    texts.text(kMenuGoBackText), parent);
        show(tree, false);
    }

    void ResizeView::open(ui::UiTree& tree, const mapdoc::MapResize& by) {
        m_entered = by;
        const std::array<std::int32_t*, 4> values = sidesOf(m_entered);
        for (std::size_t i = 0; i < m_sides.size(); ++i) {
            tree.setEditText(m_sides[i].field, std::to_string(*values[i]));
        }
        show(tree, true);
    }

    void ResizeView::close(ui::UiTree& tree) {
        if (hasFocus(tree)) {
            tree.clearFocus();
        }
        show(tree, false);
    }

    bool ResizeView::hasFocus(const ui::UiTree& tree) const {
        for (const Side& side : m_sides) {
            if (tree.focusedEdit() == side.field) {
                return true;
            }
        }
        return false;
    }

    bool ResizeView::handle(ui::UiTree& tree, const ui::UiUpdate& update, EditorSession& session) {
        read(tree);
        const std::array<std::int32_t*, 4> values = sidesOf(m_entered);
        for (const ui::UiClick& click : update.clicks) {
            const bool left = click.button == platform::MouseButton::Left;
            const int step = !left || click.modifiers.shift ? kShiftStep : 1;
            for (std::size_t i = 0; i < m_sides.size(); ++i) {
                if (click.control == m_sides[i].minus || click.control == m_sides[i].plus) {
                    *values[i] = std::clamp(*values[i] + (click.control == m_sides[i].plus ? step : -step),
                                            -sim::Terrain::kMaxEdge, sim::Terrain::kMaxEdge);
                    tree.setEditText(m_sides[i].field, std::to_string(*values[i]));
                }
            }
            if (left && click.control == m_back) {
                return true;
            }
            if (left && click.control == m_apply) {
                if (const std::optional<mapdoc::Change> change = session.document.resize(m_entered)) {
                    session.apply(*change);
                    open(tree); // the fields start over on the new size
                }
                return false;
            }
        }
        return false;
    }

    void ResizeView::refresh(ui::UiTree& tree, const EditorSession& session) {
        if (!m_open) {
            return;
        }
        read(tree);
        const content::MapDocument& document = session.document.data();
        const std::int32_t width = document.map.terrain.width() + m_entered.left + m_entered.right;
        const std::int32_t height = document.map.terrain.height() + m_entered.top + m_entered.bottom;
        tree.control(m_size).text =
            m_texts.text(data::kTextEditorResizeSize, std::to_string(width) + " x " + std::to_string(height));

        const bool valid = validSide(width) && validSide(height);
        std::string message;
        if (!valid) {
            message = m_texts.text(data::kTextEditorResizeLimits, std::to_string(menu::kMinMapSide) + "-" +
                                                                      std::to_string(menu::kMaxMapSide));
        } else if (m_entered == mapdoc::MapResize{}) {
            message = m_texts.text(data::kTextEditorResizeHint);
        } else {
            const mapdoc::ResizeLoss loss =
                mapdoc::resizeLoss(document, m_entered, session.display.world().houseTypes());
            const auto add = [&](std::uint32_t text, std::int32_t count) {
                if (count > 0) {
                    message += message.empty() ? m_texts.text(data::kTextEditorResizeRemoves) + " " : ", ";
                    message += m_texts.text(text, std::to_string(count));
                }
            };
            add(data::kTextEditorResizeHouses, loss.houses);
            add(data::kTextEditorResizeUnits, loss.units);
            add(data::kTextEditorResizeStarts, loss.starts);
            add(data::kTextEditorResizeFields, loss.fields);
            add(data::kTextEditorResizeReveals, loss.reveals);
            add(data::kTextEditorResizeOrders, loss.marchOrders);
            add(data::kTextEditorResizeDefence, loss.defencePositions);
            add(data::kTextEditorResizeFlags, loss.flags);
            if (loss.movedAiPositions > 0) {
                message += message.empty() ? "" : "\n";
                message += m_texts.text(data::kTextEditorResizeMoved, std::to_string(loss.movedAiPositions));
            }
        }
        tree.control(m_message).text = std::move(message);
        tree.control(m_apply).enabled = valid && m_entered != mapdoc::MapResize{};
    }

    void ResizeView::read(const ui::UiTree& tree) {
        const std::array<std::int32_t*, 4> values = sidesOf(m_entered);
        for (std::size_t i = 0; i < m_sides.size(); ++i) {
            const std::string& text = tree.editText(m_sides[i].field);
            std::int32_t value = 0;
            const char* end = text.data() + text.size();
            const auto [stop, error] = std::from_chars(text.data(), end, value);
            *values[i] = error == std::errc{} && stop == end ? value : 0;
        }
    }

    void ResizeView::show(ui::UiTree& tree, bool shown) {
        m_open = shown;
        for (const Side& side : m_sides) {
            for (const ui::ControlId id : {side.label, side.minus, side.field, side.plus}) {
                tree.control(id).visible = shown;
            }
        }
        for (const ui::ControlId id : {m_size, m_message, m_apply, m_back}) {
            tree.control(id).visible = shown;
        }
    }

}
