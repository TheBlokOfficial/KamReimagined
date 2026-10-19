#include <kr/platform/input.hpp>

#include <limits>

namespace kr::platform {

    namespace {

        template <typename Enum> constexpr std::size_t indexOf(Enum value) noexcept {
            return static_cast<std::size_t>(value);
        }

        template <typename Enum> constexpr bool isValid(Enum value) noexcept {
            return indexOf(value) < indexOf(Enum::Count);
        }

    }

    bool Input::isDown(Key key) const noexcept {
        return isValid(key) && m_keys[indexOf(key)].heldCount > 0;
    }

    bool Input::wasPressed(Key key) const noexcept {
        return isValid(key) && m_keys[indexOf(key)].pressed;
    }

    bool Input::wasReleased(Key key) const noexcept {
        return isValid(key) && m_keys[indexOf(key)].released;
    }

    bool Input::isDown(MouseButton button) const noexcept {
        return isValid(button) && m_buttons[indexOf(button)].heldCount > 0;
    }

    bool Input::wasPressed(MouseButton button) const noexcept {
        return isValid(button) && m_buttons[indexOf(button)].pressed;
    }

    bool Input::wasReleased(MouseButton button) const noexcept {
        return isValid(button) && m_buttons[indexOf(button)].released;
    }

    void Input::beginFrame() noexcept {
        for (auto& key : m_keys) {
            key.pressed = false;
            key.released = false;
        }
        for (auto& button : m_buttons) {
            button.pressed = false;
            button.released = false;
        }
        m_scroll = {};
    }

    void Input::onKey(Key key, bool down) noexcept {
        if (isValid(key)) {
            apply(m_keys[indexOf(key)], down);
        }
    }

    void Input::onMouseButton(MouseButton button, bool down) noexcept {
        if (isValid(button)) {
            apply(m_buttons[indexOf(button)], down);
        }
    }

    void Input::onPointerMoved(PointerPosition position) noexcept {
        m_pointer = position;
        m_pointerInside = true;
    }

    void Input::onPointerLeft() noexcept {
        m_pointerInside = false;
    }

    void Input::onScroll(ScrollDelta delta) noexcept {
        m_scroll.x += delta.x;
        m_scroll.y += delta.y;
    }

    // Edges fire only on the transitions "no physical key held" <-> "some held", so holding left and right
    // Shift together and releasing one of them does not report a release of Shift. A release without a
    // matching press (key held before the window got focus) is ignored.
    void Input::apply(ButtonState& state, bool down) noexcept {
        if (down) {
            if (state.heldCount == 0) {
                state.pressed = true;
            }
            if (state.heldCount < std::numeric_limits<std::uint8_t>::max()) {
                ++state.heldCount;
            }
            return;
        }
        if (state.heldCount == 0) {
            return;
        }
        --state.heldCount;
        if (state.heldCount == 0) {
            state.released = true;
        }
    }

}
