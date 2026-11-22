#pragma once

#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/text_layout.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace kr::ui {

    // One column of a ColumnList (Remake's TKMColumnBox). `offset` is from the list's left edge; the column
    // reaches to the next column's offset, the last one to the list's right edge. The header shows `glyph`
    // when it has one, else `header`.
    struct ListColumn {
        int offset = 0;
        std::string header;
        render::UiSpriteId glyph = render::kNoUiSprite;
        TextAlign align = TextAlign::Left; // of the cells
    };

    // A row is its stable user `key` (the owner's id, not the display position) and one string per column.
    // Icons, sub-text, a per-row enabled flag and colour cells are left for the pages that need them.
    struct ListRow {
        int key = 0;
        std::vector<std::string> cells;
    };

    inline constexpr int kNoListKey = -1;

    // The state of one ColumnList control, kept in UiTree's side table (UiTree::columnList). The list does
    // not sort: the owner refills it in the order it wants and tells it which column to mark.
    class ColumnListState {
    public:
        int rowHeight = 40;
        int headerHeight = 40;
        bool showHeader = true;
        std::vector<ListColumn> columns;
        int topRow = 0;              // first visible row; the scroll bar of a later slice moves it
        int sortColumn = -1;         // the column drawn with a sort arrow, -1 none
        bool sortDescending = false; // arrow down (Remake's sdDown)

        void clear() { m_rows.clear(); }
        void addRow(int key, std::vector<std::string> cells);
        [[nodiscard]] const std::vector<ListRow>& rows() const noexcept { return m_rows; }

        // The selection is the key, so it survives a clear and a refill in another order; a key that is
        // not in the rows selects nothing. kNoListKey clears it.
        [[nodiscard]] int selectedKey() const noexcept { return m_selectedKey; }
        void setSelectedKey(int key) noexcept { m_selectedKey = key; }
        // The index of the selected row, -1 when none.
        [[nodiscard]] int selectedRow() const;

        // The row under `localY` (from the list's top) and the column under `localX`, -1 outside.
        [[nodiscard]] int rowAt(int localY) const;
        [[nodiscard]] int columnAt(int localX) const;
        [[nodiscard]] int columnWidth(std::size_t column, int listWidth) const;
        // Rows shown below the header in a list `listHeight` high.
        [[nodiscard]] int visibleRows(int listHeight) const;
        [[nodiscard]] bool inHeader(int localY) const {
            return showHeader && localY >= 0 && localY < headerHeight;
        }

    private:
        std::vector<ListRow> m_rows;
        int m_selectedKey = kNoListKey;
    };

}
