#include <kr/ui/widgets.hpp>

#include <utility>

namespace kr::ui {

    // The memo keeps one empty row per text line in a column list state, so it scrolls, wheels and draws its
    // bar with the list's own code.
    ControlId UiTree::addMemo(Box box, FontId font, ControlId parent, int rowHeight) {
        const ControlId id = add(ControlKind::Memo, box, parent);
        m_controls[id].font = font;
        ColumnListState& state = m_lists.emplace(id, ColumnListState{}).first->second;
        state.showHeader = false;
        state.rowHeight = rowHeight;
        return id;
    }

    void UiTree::setMemoText(ControlId id, std::string text) {
        Control& c = m_controls[id];
        c.text = std::move(text);
        ColumnListState& state = m_lists.at(id);
        recountMemoRows(c, state);
        state.topRow = 0;
    }

    void UiTree::appendMemoLine(ControlId id, std::string_view line) {
        Control& c = m_controls[id];
        ColumnListState& state = m_lists.at(id);
        const bool follow = state.topRow >= state.maxTopRow(c.box.height) - 2;
        if (!c.text.empty()) {
            if (!c.text.ends_with("[]")) {
                c.text += "[]";
            }
            c.text += '|';
        }
        c.text += line;
        recountMemoRows(c, state);
        state.topRow = follow ? state.maxTopRow(c.box.height) : state.topRow;
    }

    void UiTree::scrollMemoDown(ControlId id) {
        ColumnListState& state = m_lists.at(id);
        state.topRow = state.maxTopRow(m_controls[id].box.height);
    }

    void UiTree::recountMemoRows(const Control& c, ColumnListState& state) const {
        state.clear();
        const std::optional<TextLayout> layout = memoLayout(c, c.box);
        for (std::size_t i = 0; layout && i < layout->lines.size(); ++i) {
            state.addRow(static_cast<int>(i), {});
        }
    }

    // TKMMemo wraps at its width less the scroll bar and 8 px, whether the bar is shown or not; none without
    // the font.
    std::optional<TextLayout> UiTree::memoLayout(const Control& c, Box abs) const {
        const UiFont& source = m_assets.fonts[static_cast<std::size_t>(c.font)];
        if (source.font == nullptr) {
            return std::nullopt;
        }
        TextOptions options;
        options.boxWidth = abs.width - kScrollBarWidth - 8;
        options.wrap = true;
        options.defaultColor = c.textColor;
        options.indentAfterWrap = true;
        return layoutText(*source.font, source.atlasSet, c.text, options);
    }

}
