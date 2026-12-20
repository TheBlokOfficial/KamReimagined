#pragma once

#include <kr/platform/clipboard.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace kr::platform {

    // Keys the game reacts to. Shift, Ctrl, Alt and Enter each stand for several physical keys (left/right,
    // main block/keypad); they count as down while any of them is held.
    enum class Key : std::uint8_t {
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H,
        I,
        J,
        K,
        L,
        M,
        N,
        O,
        P,
        Q,
        R,
        S,
        T,
        U,
        V,
        W,
        X,
        Y,
        Z,
        Num0,
        Num1,
        Num2,
        Num3,
        Num4,
        Num5,
        Num6,
        Num7,
        Num8,
        Num9,
        Left,
        Right,
        Up,
        Down,
        Escape,
        Space,
        Shift,
        Ctrl,
        F1,
        F2,
        F3,
        F4,
        F5,
        F6,
        F7,
        F8,
        F9,
        F10,
        F11,
        F12,
        Equal,       // '=' of the main block
        Minus,       // '-' of the main block
        KeypadPlus,  // kept apart from the main block: the unit panel binds only the main-block keys
        KeypadMinus, // (ADR-0010 point 8)
        PageUp,
        PageDown,
        Backspace,
        Alt,
        Tab,
        Enter, // main block and keypad
        Delete,
        Comma,
        Period,
        Home,
        End,
        Count
    };

    enum class MouseButton : std::uint8_t { Left, Right, Middle, Count };

    // Shift, Ctrl and Alt as held when an edge happened, not as they are at the end of the frame. On Windows
    // GLFW reports AltGr as Alt alone (it drops the fake left Ctrl); Remake sees Ctrl+Alt, which gives the
    // same multiplier result because Ctrl is zeroed there.
    struct Modifiers {
        bool shift = false;
        bool ctrl = false;
        bool alt = false;
    };

    struct PointerPosition {
        float x = 0.0F; // framebuffer pixels, origin at the top-left corner
        float y = 0.0F;
    };

    // A rectangle in the same pixels as PointerPosition; right and bottom are exclusive. May reach beyond the
    // framebuffer, as the screen does beyond the window.
    struct ScreenBounds {
        float left = 0.0F;
        float top = 0.0F;
        float right = 0.0F;
        float bottom = 0.0F;
    };

    struct ScrollDelta {
        float x = 0.0F; // positive = right
        float y = 0.0F; // positive = away from the user (wheel up)
    };

    // Input state for one frame. The window feeds it events while polling; the game reads it afterwards.
    // "Pressed" and "released" are edges seen since the last beginFrame(), so a tap shorter than a frame
    // reports both while isDown() is already false again.
    class Input {
    public:
        [[nodiscard]] bool isDown(Key key) const noexcept;
        [[nodiscard]] bool wasPressed(Key key) const noexcept;
        [[nodiscard]] bool wasReleased(Key key) const noexcept;
        // A press or an auto-repeat of the key since beginFrame(): what a text field edits with.
        [[nodiscard]] bool wasTyped(Key key) const noexcept;

        // The printable ASCII characters typed since beginFrame(), in order. Other characters are dropped:
        // the fonts and file names are single-byte.
        [[nodiscard]] const std::string& typedText() const noexcept { return m_typed; }
        // A copy with every key forgotten and the mouse kept, for code that must not see keystrokes (the
        // game's hotkeys while a text field has focus).
        [[nodiscard]] Input withoutKeys() const noexcept;

        // The clipboard the window gave this input, or null (no window, as in tests). Not owned; it
        // outlives the input.
        [[nodiscard]] Clipboard* clipboard() const noexcept { return m_clipboard; }
        void setClipboard(Clipboard* clipboard) noexcept { m_clipboard = clipboard; }

        [[nodiscard]] bool isDown(MouseButton button) const noexcept;
        [[nodiscard]] bool wasPressed(MouseButton button) const noexcept;
        [[nodiscard]] bool wasReleased(MouseButton button) const noexcept;

        // Modifiers at the moment of the last press / release edge of this frame; all false without such an
        // edge. They follow the order of events, so Shift released after the button in the same frame is
        // still reported as held for the button's release.
        [[nodiscard]] Modifiers modifiersAtPress(Key key) const noexcept;
        [[nodiscard]] Modifiers modifiersAtRelease(Key key) const noexcept;
        [[nodiscard]] Modifiers modifiersAtPress(MouseButton button) const noexcept;
        [[nodiscard]] Modifiers modifiersAtRelease(MouseButton button) const noexcept;

        [[nodiscard]] PointerPosition pointer() const noexcept { return m_pointer; }
        // Whether pointer() is live: after the pointer leaves the window it keeps its last position, which
        // must not count as resting at a window edge.
        [[nodiscard]] bool pointerInside() const noexcept { return m_pointerInside; }
        [[nodiscard]] bool focused() const noexcept { return m_focused; } // the window has keyboard focus
        // The window lost focus since beginFrame(). GLFW then releases every held key and button
        // artificially, so releases seen in a frame with focusLost() are cancellations, not clicks.
        [[nodiscard]] bool focusLost() const noexcept { return m_focusLost; }
        [[nodiscard]] ScrollDelta scroll() const noexcept {
            return m_scroll;
        } // accumulated since beginFrame()

        // Event feed (called by Window; public so the state machine is testable without a window).
        void beginFrame() noexcept; // clears edges and scroll; held keys and the pointer stay
        void onKey(Key key, bool down) noexcept;
        void onKeyRepeat(Key key) noexcept;
        void onChar(char32_t codepoint);
        void onMouseButton(MouseButton button, bool down) noexcept;
        void onPointerMoved(PointerPosition position) noexcept; // also marks the pointer inside
        void onPointerLeft() noexcept;
        void onFocusChanged(bool focused) noexcept {
            m_focused = focused;
            m_focusLost = m_focusLost || !focused;
        }
        void onScroll(ScrollDelta delta) noexcept;

    private:
        // Per logical button: how many physical keys hold it, plus this frame's edges.
        struct ButtonState {
            std::uint8_t heldCount = 0;
            bool pressed = false;
            bool released = false;
            Modifiers pressModifiers{};
            Modifiers releaseModifiers{};
        };

        [[nodiscard]] Modifiers currentModifiers() const noexcept;
        void apply(ButtonState& state, bool down) noexcept;

        std::array<ButtonState, static_cast<std::size_t>(Key::Count)> m_keys{};
        std::array<ButtonState, static_cast<std::size_t>(MouseButton::Count)> m_buttons{};
        std::array<bool, static_cast<std::size_t>(Key::Count)> m_repeated{};
        std::string m_typed;
        Clipboard* m_clipboard = nullptr;
        PointerPosition m_pointer{};
        bool m_pointerInside = false;
        bool m_focused = true;
        bool m_focusLost = false;
        ScrollDelta m_scroll{};
    };

}
