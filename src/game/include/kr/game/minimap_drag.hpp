#pragma once

#include <kr/game/panel_layout.hpp>
#include <kr/platform/input.hpp>

#include <optional>

namespace kr::game {

    // The window pointer as a position on the minimap control, in UI pixels from its top left corner, with
    // its fraction; outside 0..kMinimapSize off the control. `uiScale` is in percent.
    [[nodiscard]] inline platform::PointerPosition minimapPointer(platform::PointerPosition window,
                                                                  int uiScale) noexcept {
        const auto factor = static_cast<float>(uiScale) / 100.0F;
        return {window.x / factor - static_cast<float>(kMinimapX),
                window.y / factor - static_cast<float>(kMinimapY)};
    }

    // The left button's hold on the minimap: a press over it starts a drag that lasts until the release,
    // wherever the pointer goes meanwhile.
    class MinimapDrag {
    public:
        // Once a frame. The minimapPointer() to aim at, on the frame of a left press with `mayStart` and on
        // every following frame the button is held, the release's included; else nullopt. `cancel` ends
        // the drag, as does a lost focus.
        [[nodiscard]] std::optional<platform::PointerPosition>
        update(const platform::Input& input, bool mayStart, bool cancel, int uiScale) noexcept {
            const bool pressed = input.wasPressed(platform::MouseButton::Left);
            if (input.focusLost() || cancel || (!pressed && !input.isDown(platform::MouseButton::Left))) {
                m_dragging = false;
            } else if (pressed && mayStart) {
                m_dragging = true;
            }
            if (!m_dragging) {
                return std::nullopt;
            }
            // A tap shorter than a frame still aims once.
            m_dragging = input.isDown(platform::MouseButton::Left);
            return minimapPointer(input.pointer(), uiScale);
        }

    private:
        bool m_dragging = false;
    };

}
