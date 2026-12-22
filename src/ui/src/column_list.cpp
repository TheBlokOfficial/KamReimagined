#include <kr/ui/column_list.hpp>
#include <kr/ui/widgets.hpp>

#include <algorithm>
#include <cmath>

namespace kr::ui {

    void ColumnListState::addRow(int key, std::vector<std::string> cells,
                                 std::vector<render::UiSpriteId> icons, std::string subText,
                                 std::vector<std::uint32_t> colors, std::vector<bool> enabled,
                                 std::vector<std::optional<data::Rgb8>> iconTints) {
        m_rows.push_back({key, std::move(cells), std::move(icons), std::move(subText), std::move(colors),
                          std::move(enabled), std::move(iconTints)});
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

    int ColumnListState::maxTopRow(int listHeight) const {
        return std::max(0, static_cast<int>(m_rows.size()) - visibleRows(listHeight));
    }

    void ColumnListState::scrollTo(int row, int listHeight) {
        topRow = std::clamp(row, 0, maxTopRow(listHeight));
    }

    void ColumnListState::scrollIntoView(int row, int listHeight) {
        const int visible = std::max(1, visibleRows(listHeight));
        scrollTo(row < topRow ? row : std::max(topRow, row - visible + 1), listHeight);
    }

    // One row per notch, up shows earlier rows; fractions of a notch (touchpads) add up as in the camera.
    void ColumnListState::scrollWheel(float notches, int listHeight) {
        wheelCarry += notches;
        const float whole = std::trunc(wheelCarry);
        wheelCarry -= whole;
        scrollTo(topRow - static_cast<int>(whole), listHeight);
    }

    // TKMScrollBar: round(track * page / total) rows, at least half the bar's width.
    int ColumnListState::thumbSize(int listHeight) const {
        const int track = listHeight - 2 * kScrollBarWidth;
        const int total = static_cast<int>(m_rows.size());
        if (track <= 0 || total <= 0) {
            return std::max(track, 0);
        }
        const int size = (2 * track * visibleRows(listHeight) + total) / (2 * total);
        return std::clamp(size, std::min(kScrollBarWidth / 2, track), track);
    }

    int ColumnListState::thumbTop(int listHeight) const {
        const int max = maxTopRow(listHeight);
        const int span = listHeight - 2 * kScrollBarWidth - thumbSize(listHeight);
        return max > 0 ? topRow * span / max : 0;
    }

    // The row whose thumb position is `top` (from the top of the track), rounded, inside the range.
    int ColumnListState::rowAtThumbTop(int top, int listHeight) const {
        const int span = listHeight - 2 * kScrollBarWidth - thumbSize(listHeight);
        if (span <= 0 || top <= 0) {
            return 0;
        }
        return std::min((2 * top * maxTopRow(listHeight) + span) / (2 * span), maxTopRow(listHeight));
    }

    ControlId UiTree::addColumnList(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::ColumnList, box, parent);
        m_lists.emplace(id, ColumnListState{});
        // The cell font; Remake's list default is the Metal-looking one, the campaigns list asks for Grey.
        m_controls[id].font = FontId::Metal;
        return id;
    }

    bool UiTree::pointListBar(ColumnListState& list, Box abs, int x, int y, bool press) {
        const int height = abs.height;
        const int trackY = abs.y + kScrollBarWidth;
        if (press) {
            list.onScrollBar =
                list.hasScrollBar(height) && abs.contains(x, y) && x >= abs.x + abs.width - kScrollBarWidth;
            list.thumbGrab = -1;
            if (list.onScrollBar) {
                // The arrows step a row; on the track the thumb's centre jumps to the pointer and a drag
                // goes on from there; on the thumb it is held where it was grabbed.
                const int localY = y - abs.y;
                const int size = list.thumbSize(height);
                const int top = trackY + list.thumbTop(height);
                if (localY < kScrollBarWidth || localY >= height - kScrollBarWidth) {
                    list.scrollTo(list.topRow + (localY < kScrollBarWidth ? -1 : 1), height);
                } else {
                    list.thumbGrab = y >= top && y < top + size ? y - top : size / 2;
                }
            }
        }
        if (list.onScrollBar && list.thumbGrab >= 0) {
            list.scrollTo(list.rowAtThumbTop(y - trackY - list.thumbGrab, height), height);
        }
        return list.onScrollBar;
    }

    // Remake's UpdateItemIndex: the selection follows the pointer on the press and while the button is held;
    // a point past the last row keeps it. A header press reports a sort request instead. A memo has only the
    // scroll bar part.
    void UiTree::pointColumnList(ControlId id, int x, int y, bool press, UiUpdate& result) {
        ColumnListState& list = m_lists.at(id);
        const Box abs = absoluteBox(id);
        if (pointListBar(list, abs, x, y, press)) {
            return;
        }
        if (m_controls[id].kind == ControlKind::Memo) {
            return; // only scrolls
        }
        if (press) {
            list.onActionCell = false;
        } else if (list.onActionCell) {
            return; // sliding off the pressed cell must not select a row
        }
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
        if (row < 0) {
            return;
        }
        const ListRow& hit = list.rows()[static_cast<std::size_t>(row)];
        // A disabled cell is dead: no selection, no double-click.
        const int column = list.columnAt(x - abs.x);
        if (column >= 0 && !hit.cellEnabled(column)) {
            return;
        }
        const int key = hit.key;
        if (column >= 0 && list.columns[static_cast<std::size_t>(column)].action) {
            if (press) {
                list.onActionCell = true;
                result.cellActions.push_back({id, key, column});
                m_lastClickList = kNoControl;
            }
            return;
        }
        if (key != list.selectedKey()) {
            list.setSelectedKey(key);
            result.selections.push_back({id, key});
        }
        if (press) {
            const bool again =
                m_lastClickList == id && m_lastClickKey == key && m_nowMs - m_lastClickMs <= kDoubleClickMs;
            if (again) {
                result.activations.push_back({id, key});
            }
            // A third press starts a new pair rather than a second double-click.
            m_lastClickList = again ? kNoControl : id;
            m_lastClickKey = key;
            m_lastClickMs = m_nowMs;
        }
    }

    void UiTree::keyColumnList(ControlId id, const platform::Input& input, UiUpdate& result) {
        using platform::Key;
        ColumnListState& list = m_lists.at(id);
        const int height = absoluteBox(id).height;
        const int count = static_cast<int>(list.rows().size());
        if (input.wasPressed(Key::Enter) && list.selectedRow() >= 0) {
            result.activations.push_back({id, list.selectedKey()});
        }
        if (list.searchColumn >= 0 && !input.typedText().empty()) {
            if (m_nowMs - list.searchTimeMs > kTypeAheadMs) {
                list.search.clear();
            }
            list.search += input.typedText();
            list.searchTimeMs = m_nowMs;
            const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
            const auto column = static_cast<std::size_t>(list.searchColumn);
            for (int row = 0; row < count; ++row) {
                const ListRow& candidate = list.rows()[static_cast<std::size_t>(row)];
                if (column >= candidate.cells.size() || candidate.cells[column].size() < list.search.size() ||
                    !std::equal(list.search.begin(), list.search.end(), candidate.cells[column].begin(),
                                [&](char a, char b) { return lower(a) == lower(b); })) {
                    continue;
                }
                list.scrollIntoView(row, height);
                if (candidate.key != list.selectedKey()) {
                    list.setSelectedKey(candidate.key);
                    result.selections.push_back({id, candidate.key});
                }
                break;
            }
        }
        // From no selection (-1) Down and PgDn land on a row below the first, Up and PgUp on the first.
        const int current = list.selectedRow();
        const int page = std::max(1, list.visibleRows(height));
        int target = current;
        if (input.wasTyped(Key::Up)) {
            target = current - 1;
        } else if (input.wasTyped(Key::Down)) {
            target = current + 1;
        } else if (input.wasTyped(Key::PageUp)) {
            target = current - page;
        } else if (input.wasTyped(Key::PageDown)) {
            target = current + page;
        } else if (input.wasPressed(Key::Home)) {
            target = 0;
        } else if (input.wasPressed(Key::End)) {
            target = count - 1;
        }
        if (count == 0 || target == current) {
            return;
        }
        target = std::clamp(target, 0, count - 1);
        list.scrollIntoView(target, height);
        if (const int key = list.rows()[static_cast<std::size_t>(target)].key; key != list.selectedKey()) {
            list.setSelectedKey(key);
            result.selections.push_back({id, key});
        }
    }

}
