#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <algorithm>

namespace kr::ui {

    ControlId UiTree::addDropColumns(Box box, ControlId parent) {
        const ControlId id = add(ControlKind::DropColumns, box, parent);
        Control& c = m_controls[id];
        c.font = FontId::Metal;
        c.edgeAlpha = 1.0F;
        c.backAlpha = 0.5F;
        DropColumnsState& state = m_dropCols[id];
        state.list.rowHeight = kDropRowHeight;
        state.list.headerHeight = 24;
        return id;
    }

    // Right-aligned to the box, `dropWidth` wide, under it or above it with dropUp; `min(dropCount, rows)`
    // rows and the header high.
    Box UiTree::dropColumnsListBox(ControlId id) const {
        const DropColumnsState& state = m_dropCols.at(id);
        const Box abs = absoluteBox(id);
        const int rows = std::min(state.dropCount, static_cast<int>(state.list.rows().size()));
        const int height =
            rows * state.list.rowHeight + (state.list.showHeader ? state.list.headerHeight : 0);
        const int width = state.dropWidth > 0 ? state.dropWidth : abs.width;
        return {abs.x + abs.width - width, state.dropUp ? abs.y - height : abs.y + abs.height, width, height};
    }

    // TKMDropColumns. A press on the box opens the list (at the selected row when it is out of view). With
    // the list open a press on the box closes it, a press on the list acts on the row as TKMColumnBox does
    // (the selection follows the press; a disabled cell does nothing) and, with autoClose, closes the list:
    // Remake's click on the list hides it whatever the cell. With autoClose a full-screen shape sits behind
    // the list, so a press elsewhere closes it and goes no further; without it only the box toggles, and
    // the rest of the screen stays live.
    void UiTree::updateDropColumns(const platform::Input& input, int x, int y, UiUpdate& result) {
        using platform::MouseButton;
        const bool press = m_pressed == kNoControl && input.wasPressed(MouseButton::Left);
        if (m_openDrop == kNoControl) {
            if (!press) {
                return;
            }
            DropColumnsState& state = m_dropCols.at(m_hovered);
            if (state.list.rows().empty()) {
                return;
            }
            const int height = dropColumnsListBox(m_hovered).height;
            const int row = state.list.selectedRow();
            if (row >= 0 &&
                (row < state.list.topRow || row >= state.list.topRow + state.list.visibleRows(height))) {
                state.list.scrollTo(row, height);
            }
            state.list.onScrollBar = false;
            state.list.thumbGrab = -1;
            m_openDrop = m_pressed = m_hovered;
            m_pressedButton = MouseButton::Left;
            return;
        }
        const ControlId id = m_openDrop;
        DropColumnsState& state = m_dropCols.at(id);
        ColumnListState& columns = state.list;
        const Box list = dropColumnsListBox(id);
        columns.scrollTo(columns.topRow, list.height); // the rows may have been refilled
        const bool inList = input.pointerInside() && list.contains(x, y);
        if (inList) {
            m_hovered = id; // the list takes the pointer over any control
            columns.scrollWheel(input.scroll().y, list.height);
        }
        if (state.autoClose && input.wasPressed(platform::Key::Escape)) {
            m_openDrop = kNoControl;
            return;
        }
        if (m_pressed == id && columns.onScrollBar) {
            if (input.isDown(MouseButton::Left)) {
                pointListBar(columns, list, x, y, false);
            } else {
                columns.onScrollBar = false;
                columns.thumbGrab = -1;
            }
            return;
        }
        if (!press) {
            return;
        }
        if (!inList) {
            const bool onBox = input.pointerInside() && absoluteBox(id).contains(x, y);
            if (onBox || state.autoClose) {
                m_pressed = id;
                m_pressedButton = MouseButton::Left;
                m_openDrop = kNoControl;
            }
            return;
        }
        m_pressed = id;
        m_pressedButton = MouseButton::Left;
        if (pointListBar(columns, list, x, y, true)) {
            return;
        }
        const int localY = y - list.y;
        if (columns.inHeader(localY)) {
            if (const int column = columns.columnAt(x - list.x); column >= 0) {
                result.headerClicks.push_back({id, column});
            }
            return;
        }
        if (const int row = columns.rowAt(localY); row >= 0) {
            const ListRow& hit = columns.rows()[static_cast<std::size_t>(row)];
            const int column = columns.columnAt(x - list.x);
            if (column >= 0 && hit.cellEnabled(static_cast<std::size_t>(column))) {
                const bool triggers = columns.columns[static_cast<std::size_t>(column)].triggersChange;
                if (hit.key != columns.selectedKey()) {
                    columns.setSelectedKey(hit.key);
                    if (triggers) {
                        result.dropChanges.push_back({id, row});
                    }
                }
                if (!triggers) {
                    result.dropCellClicks.push_back({id, row, column});
                }
            }
        }
        if (state.autoClose) {
            m_openDrop = kNoControl;
        }
    }

}
