#pragma once

#include <kr/data/color.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/text_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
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
        // A DropColumns reports a press that changes the selection only when it lands on a cell of a column
        // with this set (Remake's TriggerOnChange); the selection changes either way.
        bool triggersChange = true;
        // The text colour (ABGR) of an enabled cell of this column under the pointer, 0 = no hover effect
        // (Remake's cell HighlightOnMouseOver with its HighlightColor).
        std::uint32_t hoverColor = 0;
        // A cell of this column is a button of its own: a press reports `cellActions` and neither selects
        // the row nor counts towards a double-click.
        bool action = false;
        // The lightness added to the picture of an enabled cell of this column under the pointer.
        float hoverLift = 0.0F;
    };

    // A row is its stable user `key` (the owner's id, not the display position) and one string per column.
    // `icons` holds an optional atlas sprite per column (shorter or kNoUiSprite = none), drawn
    // centred in its column; `subText` is drawn grey under the text of the list's subTextColumn. `colors` is
    // the text colour per cell (ABGR, shorter or 0 = white); `enabled` marks cells per column (shorter =
    // enabled): a disabled cell is drawn grey and a press on it neither selects its row nor reports.
    struct ListRow {
        int key = 0;
        std::vector<std::string> cells;
        std::vector<render::UiSpriteId> icons;
        std::string subText;
        std::vector<std::uint32_t> colors;
        std::vector<bool> enabled;
        // A tint per icon column like a team flag's (shorter or nullopt = untinted).
        std::vector<std::optional<data::Rgb8>> iconTints;

        [[nodiscard]] std::uint32_t cellColor(std::size_t column) const noexcept {
            return column < colors.size() && colors[column] != 0 ? colors[column] : 0xFFFFFFFFU;
        }
        [[nodiscard]] bool cellEnabled(std::size_t column) const noexcept {
            return column >= enabled.size() || enabled[column];
        }
    };

    inline constexpr int kNoListKey = -1;
    inline constexpr std::int64_t kDoubleClickMs = 500; // Windows' default double-click time, as Remake uses
    inline constexpr int kScrollBarWidth = 20;          // also the height of its two arrow buttons
    inline constexpr std::int64_t kTypeAheadMs = 1000;  // a longer pause starts a new search

    // The state of one ColumnList control, kept in UiTree's side table (UiTree::columnList). The list does
    // not sort: the owner refills it in the order it wants and tells it which column to mark.
    class ColumnListState {
    public:
        int rowHeight = 40;
        int headerHeight = 40;
        bool showHeader = true;
        bool showLines = false; // Remake's ShowLines (off by default): grid lines, a 2 px selection outline
        TextAlign headerAlign = TextAlign::Left; // of the header captions (Remake's Header.TextAlign)
        // Remake's ShowHintWhenShort: after the pointer rests on the list, a cell whose text does not fit
        // its column is shown whole over it.
        bool hintWhenShort = false;
        std::vector<ListColumn> columns;
        int topRow = 0;              // first visible row, moved by the scroll bar and the wheel
        float wheelCarry = 0.0F;     // wheel movement not yet worth a whole row
        bool onScrollBar = false;    // the held press began on the scroll bar
        int thumbGrab = -1;          // where on the thumb a drag holds it, -1 when not dragging it
        int sortColumn = -1;         // the column drawn with a sort arrow, -1 none
        bool sortDescending = false; // arrow down (Remake's sdDown)
        bool onActionCell = false;   // the held press began on a cell of an action column
        // While the list has the keyboard, typed characters select the first row whose cell in this column
        // starts with them, ignoring ASCII case; -1 none. `search` is what was typed, and when.
        int searchColumn = -1;
        std::string search;
        std::int64_t searchTimeMs = 0;

        void clear() { m_rows.clear(); }
        int subTextColumn = -1; // the column whose rows show their subText, -1 none
        void addRow(int key, std::vector<std::string> cells, std::vector<render::UiSpriteId> icons = {},
                    std::string subText = {}, std::vector<std::uint32_t> colors = {},
                    std::vector<bool> enabled = {}, std::vector<std::optional<data::Rgb8>> iconTints = {});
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
        // Scrolling in a list `listHeight` high. The bar (Remake's: visible only when the rows do not fit)
        // takes the right kScrollBarWidth px, the thumb slides between the two arrow buttons.
        [[nodiscard]] int maxTopRow(int listHeight) const;
        [[nodiscard]] bool hasScrollBar(int listHeight) const { return maxTopRow(listHeight) > 0; }
        void scrollTo(int row, int listHeight);
        // Scrolls the least that brings a row into view.
        void scrollIntoView(int row, int listHeight);
        void scrollWheel(float notches, int listHeight);
        [[nodiscard]] int thumbSize(int listHeight) const;
        [[nodiscard]] int thumbTop(int listHeight) const; // from the top of the track
        [[nodiscard]] int rowAtThumbTop(int top, int listHeight) const;
        [[nodiscard]] bool inHeader(int localY) const {
            return showHeader && localY >= 0 && localY < headerHeight;
        }

    private:
        std::vector<ListRow> m_rows;
        int m_selectedKey = kNoListKey;
    };

}
