#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <utility>

namespace kr::ui {

    ControlId UiTree::addPopUpMenu(ControlId parent, PopUpMode mode) {
        const ControlId id = add(ControlKind::PopUpMenu, {0, 0, 0, 0}, parent);
        m_popups[id].mode = mode;
        return id;
    }

    void UiTree::setPopUpMenuItems(ControlId id, std::vector<std::string> items, int width) {
        Control& c = m_controls[id];
        c.box.width = width;
        c.box.height = static_cast<int>(items.size()) * kPopUpRowHeight;
        PopUpState& state = m_popups.at(id);
        state.items = std::move(items);
        state.selected = -1;
        if (state.items.empty() && m_openPopUp == id) {
            m_openPopUp = kNoControl;
        }
    }

    void UiTree::openPopUpMenu(ControlId id, int x, int y) {
        PopUpState& state = m_popups.at(id);
        if (state.items.empty()) {
            return;
        }
        Control& c = m_controls[id];
        const Box abs = absoluteBox(id);
        c.box.x += x - abs.x;
        c.box.y += y - abs.y;
        state.selected = -1;
        state.pressInside = false;
        m_openPopUp = id;
    }

    // The menu takes the pointer over any control while open. A press outside closes it and is swallowed, as
    // Remake's full-screen shape swallows it. The row under a held left button is selected; the release of a
    // press that began inside chooses it in ActOnMouseUp. Remake hides the menu on every mouse up.
    void UiTree::updatePopUp(const platform::Input& input, int x, int y, UiUpdate& result) {
        using platform::MouseButton;
        if (m_openPopUp == kNoControl) {
            return;
        }
        const ControlId id = m_openPopUp;
        if (!shown(id) || !m_controls[id].enabled || input.focusLost()) {
            m_openPopUp = kNoControl;
            return;
        }
        PopUpState& state = m_popups.at(id);
        const Box box = absoluteBox(id);
        const bool inMenu = input.pointerInside() && box.contains(x, y);
        if (inMenu) {
            m_hovered = id;
        }
        const int row = inMenu ? (y - box.y) / kPopUpRowHeight : -1;

        for (const MouseButton button : {MouseButton::Left, MouseButton::Right}) {
            if (m_pressed == kNoControl && input.wasPressed(button)) {
                m_pressed = id;
                m_pressedButton = button;
                if (!inMenu) {
                    m_openPopUp = kNoControl;
                    return;
                }
                state.pressInside = button == MouseButton::Left;
            }
        }

        const bool dragSelects = state.mode == PopUpMode::ActOnMouseDownNMove || state.pressInside;
        if (dragSelects && row >= 0 && input.isDown(MouseButton::Left) && row != state.selected) {
            state.selected = row;
            if (state.mode == PopUpMode::ActOnMouseDownNMove) {
                result.menuChoices.push_back({id, row});
            }
        }

        const bool leftUp = input.wasReleased(MouseButton::Left);
        if (leftUp || input.wasReleased(MouseButton::Right)) {
            if (leftUp && state.mode == PopUpMode::ActOnMouseUp && state.pressInside && row >= 0) {
                result.menuChoices.push_back({id, row});
            }
            m_openPopUp = kNoControl;
            m_pressed = kNoControl; // the release is the menu's: no click on what was pressed before
        }
    }

}
