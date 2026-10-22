#include <kr/platform/input.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;

TEST_CASE("Input starts with nothing held", "[platform][input]") {
    const Input input;
    CHECK_FALSE(input.isDown(Key::A));
    CHECK_FALSE(input.wasPressed(Key::Escape));
    CHECK_FALSE(input.isDown(MouseButton::Left));
    CHECK(input.scroll().y == 0.0F);
}

TEST_CASE("Input reports press and release edges for one frame only", "[platform][input]") {
    Input input;

    input.beginFrame();
    input.onKey(Key::Space, true);
    CHECK(input.isDown(Key::Space));
    CHECK(input.wasPressed(Key::Space));
    CHECK_FALSE(input.wasReleased(Key::Space));

    input.beginFrame();
    CHECK(input.isDown(Key::Space));
    CHECK_FALSE(input.wasPressed(Key::Space));

    input.onKey(Key::Space, false);
    CHECK_FALSE(input.isDown(Key::Space));
    CHECK(input.wasReleased(Key::Space));

    input.beginFrame();
    CHECK_FALSE(input.wasReleased(Key::Space));
}

TEST_CASE("Input keeps a tap shorter than a frame visible", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onMouseButton(MouseButton::Right, true);
    input.onMouseButton(MouseButton::Right, false);
    CHECK_FALSE(input.isDown(MouseButton::Right));
    CHECK(input.wasPressed(MouseButton::Right));
    CHECK(input.wasReleased(MouseButton::Right));
}

TEST_CASE("Input merges physical keys of one logical key", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onKey(Key::Shift, true); // left shift
    input.onKey(Key::Shift, true); // right shift
    CHECK(input.wasPressed(Key::Shift));

    input.beginFrame();
    input.onKey(Key::Shift, false); // one of them released
    CHECK(input.isDown(Key::Shift));
    CHECK_FALSE(input.wasReleased(Key::Shift));

    input.onKey(Key::Shift, false);
    CHECK_FALSE(input.isDown(Key::Shift));
    CHECK(input.wasReleased(Key::Shift));
}

TEST_CASE("Input ignores a release without a press", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onKey(Key::Ctrl, false);
    CHECK_FALSE(input.isDown(Key::Ctrl));
    CHECK_FALSE(input.wasReleased(Key::Ctrl));
}

TEST_CASE("Input accumulates scroll per frame and keeps the pointer", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onPointerMoved({120.0F, 45.5F});
    input.onScroll({0.0F, 1.0F});
    input.onScroll({0.5F, 2.0F});
    CHECK(input.scroll().x == 0.5F);
    CHECK(input.scroll().y == 3.0F);

    input.beginFrame();
    CHECK(input.scroll().x == 0.0F);
    CHECK(input.scroll().y == 0.0F);
    CHECK(input.pointer().x == 120.0F);
    CHECK(input.pointer().y == 45.5F);
}

TEST_CASE("Input tracks whether the pointer is over the window", "[platform][input]") {
    Input input;
    CHECK_FALSE(input.pointerInside()); // nothing known before the first move
    input.onPointerMoved({10.0F, 20.0F});
    CHECK(input.pointerInside());
    input.beginFrame();
    CHECK(input.pointerInside());
    input.onPointerLeft();
    CHECK_FALSE(input.pointerInside());
    CHECK(input.pointer().x == 10.0F); // the last position stays
    input.onPointerMoved({11.0F, 20.0F});
    CHECK(input.pointerInside());
}

TEST_CASE("Input knows the camera keys", "[platform][input]") {
    Input input;
    for (const Key key : {Key::PageUp, Key::PageDown, Key::Backspace}) {
        input.onKey(key, true);
        CHECK(input.isDown(key));
        CHECK(input.wasPressed(key));
    }
}

TEST_CASE("Input reports the modifiers held at the moment of the edge", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onKey(Key::Shift, true);
    input.onKey(Key::Alt, true);
    input.onMouseButton(MouseButton::Left, true);
    input.beginFrame();
    input.onMouseButton(MouseButton::Left, false);
    input.onKey(Key::Shift, false); // released after the button, in the same frame

    const auto atRelease = input.modifiersAtRelease(MouseButton::Left);
    CHECK(atRelease.shift);
    CHECK(atRelease.alt);
    CHECK_FALSE(atRelease.ctrl);
    CHECK_FALSE(input.isDown(Key::Shift)); // the end-of-frame state differs

    input.beginFrame();
    CHECK_FALSE(input.modifiersAtRelease(MouseButton::Left).shift); // no edge this frame
}

TEST_CASE("Input keeps press and release modifiers apart", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onKey(Key::Ctrl, true);
    input.onKey(Key::H, true);
    input.onKey(Key::Ctrl, false);
    input.onKey(Key::H, false);
    CHECK(input.modifiersAtPress(Key::H).ctrl);
    CHECK_FALSE(input.modifiersAtRelease(Key::H).ctrl);
}

TEST_CASE("Input keeps the main block and keypad signs apart", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onKey(Key::KeypadPlus, true);
    CHECK(input.wasPressed(Key::KeypadPlus));
    CHECK_FALSE(input.isDown(Key::Equal));
    input.onKey(Key::Minus, true);
    CHECK_FALSE(input.isDown(Key::KeypadMinus));
}

TEST_CASE("Input flags a focus loss for the frame of the artificial releases", "[platform][input]") {
    Input input;
    input.beginFrame();
    input.onMouseButton(MouseButton::Right, true);
    input.beginFrame();
    input.onFocusChanged(false); // GLFW calls the focus callback first, then releases what is held
    input.onMouseButton(MouseButton::Right, false);
    CHECK(input.wasReleased(MouseButton::Right));
    CHECK(input.focusLost());
    CHECK_FALSE(input.focused());

    input.beginFrame();
    CHECK_FALSE(input.focusLost());
    CHECK_FALSE(input.focused());
}

TEST_CASE("Input treats out-of-range enum values as never down", "[platform][input]") {
    Input input;
    input.onKey(Key::Count, true);
    CHECK_FALSE(input.isDown(Key::Count));
    CHECK_FALSE(input.wasPressed(MouseButton::Count));
}
