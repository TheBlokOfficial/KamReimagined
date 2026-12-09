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
        state.clear();
        const std::optional<TextLayout> layout = memoLayout(c, c.box);
        for (std::size_t i = 0; layout && i < layout->lines.size(); ++i) {
            state.addRow(static_cast<int>(i), {});
        }
        state.topRow = 0;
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
        return layoutText(*source.font, source.atlasSet, c.text, options);
    }

}
