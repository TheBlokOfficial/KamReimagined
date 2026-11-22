#include <kr/ui/column_list.hpp>
#include <kr/ui/widgets.hpp>

#include <algorithm>

namespace kr::ui {

    void ColumnListState::addRow(int key, std::vector<std::string> cells) {
        m_rows.push_back({key, std::move(cells)});
    }

    int ColumnListState::selectedRow() const {
        const auto it = std::find_if(m_rows.begin(), m_rows.end(),
                                     [this](const ListRow& row) { return row.key == m_selectedKey; });
        return m_selectedKey == kNoListKey || it == m_rows.end() ? -1 : static_cast<int>(it - m_rows.begin());
    }

    int ColumnListState::rowAt(int localY) const {
        const int body = localY - (showHeader ? headerHeight : 0);
        if (body < 0 || rowHeight <= 0) {
            return -1;
        }
        const int row = topRow + body / rowHeight;
        return row < static_cast<int>(m_rows.size()) ? row : -1;
    }

    int ColumnListState::columnAt(int localX) const {
        int found = -1;
        for (std::size_t i = 0; i < columns.size() && columns[i].offset <= localX; ++i) {
            found = static_cast<int>(i);
        }
        return found;
    }

    int ColumnListState::columnWidth(std::size_t column, int listWidth) const {
        const int next = column + 1 < columns.size() ? columns[column + 1].offset : listWidth;
        return next - columns[column].offset;
    }

    int ColumnListState::visibleRows(int listHeight) const {
        return rowHeight > 0 ? (listHeight - (showHeader ? headerHeight : 0)) / rowHeight : 0;
    }

    ControlId UiTree::addColumnList(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::ColumnList, box, parent);
        m_lists.emplace(id, ColumnListState{});
        return id;
    }

    // Remake's UpdateItemIndex: the selection follows the pointer on the press and while the button is held;
    // a point past the last row keeps it. A header press reports a sort request instead.
    void UiTree::pointColumnList(ControlId id, int x, int y, bool press, UiUpdate& result) {
        ColumnListState& list = m_lists.at(id);
        const Box abs = absoluteBox(id);
        if (!abs.contains(x, y)) {
            return; // a drag that left the list, and rows past the bottom are clipped
        }
        if (press && list.inHeader(y - abs.y)) {
            if (const int column = list.columnAt(x - abs.x); column >= 0) {
                result.headerClicks.push_back({id, column});
            }
            return;
        }
        const int row = list.rowAt(y - abs.y);
        if (row >= 0 && list.rows()[static_cast<std::size_t>(row)].key != list.selectedKey()) {
            list.setSelectedKey(list.rows()[static_cast<std::size_t>(row)].key);
            result.selections.push_back({id, list.selectedKey()});
        }
    }

}
