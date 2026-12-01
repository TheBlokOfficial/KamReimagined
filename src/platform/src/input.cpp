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

    bool Input::wasTyped(Key key) const noexcept {
        return isValid(key) && (m_keys[indexOf(key)].pressed || m_repeated[indexOf(key)]);
    }

    Input Input::withoutKeys() const noexcept {
        Input copy = *this;
        copy.m_keys = {};
        copy.m_repeated = {};
        copy.m_typed.clear();
        return copy;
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

    Modifiers Input::modifiersAtPress(Key key) const noexcept {
        return wasPressed(key) ? m_keys[indexOf(key)].pressModifiers : Modifiers{};
    }

    Modifiers Input::modifiersAtRelease(Key key) const noexcept {
        return wasReleased(key) ? m_keys[indexOf(key)].releaseModifiers : Modifiers{};
    }

    Modifiers Input::modifiersAtPress(MouseButton button) const noexcept {
        return wasPressed(button) ? m_buttons[indexOf(button)].pressModifiers : Modifiers{};
    }

    Modifiers Input::modifiersAtRelease(MouseButton button) const noexcept {
        return wasReleased(button) ? m_buttons[indexOf(button)].releaseModifiers : Modifiers{};
    }

    void Input::beginFrame() noexcept {
        for (auto& key : m_keys) {
            key = {key.heldCount, false, false, {}, {}};
        }
        for (auto& button : m_buttons) {
            button = {button.heldCount, false, false, {}, {}};
        }
        m_repeated = {};
        m_typed.clear();
        m_scroll = {};
        m_focusLost = false;
    }

    void Input::onKeyRepeat(Key key) noexcept {
        if (isValid(key)) {
            m_repeated[indexOf(key)] = true;
        }
    }

    void Input::onChar(char32_t codepoint) {
        if (codepoint >= 0x20 && codepoint < 0x7F) {
            m_typed.push_back(static_cast<char>(codepoint));
        }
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

    Modifiers Input::currentModifiers() const noexcept {
        return {isDown(Key::Shift), isDown(Key::Ctrl), isDown(Key::Alt)};
    }

    // Edges fire only on the transitions "no physical key held" <-> "some held", so holding left and right
    // Shift together and releasing one of them does not report a release of Shift. A release without a
    // matching press (key held before the window got focus) is ignored. Modifiers are sampled after the
    // event is applied, so a modifier key reports itself as held on its own press.
    void Input::apply(ButtonState& state, bool down) noexcept {
        if (down) {
            const bool edge = state.heldCount == 0;
            if (state.heldCount < std::numeric_limits<std::uint8_t>::max()) {
                ++state.heldCount;
            }
            if (edge) {
                state.pressed = true;
                state.pressModifiers = currentModifiers();
            }
            return;
        }
        if (state.heldCount == 0) {
            return;
        }
        --state.heldCount;
        if (state.heldCount == 0) {
            state.released = true;
            state.releaseModifiers = currentModifiers();
        }
    }

}
