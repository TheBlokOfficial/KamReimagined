#include <kr/game/terrain_editor.hpp>

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <variant>

using kr::game::EditMode;
using kr::game::kHeightStep;
using kr::game::kPaintKinds;
using kr::game::TerrainEditor;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::render::TerrainPick;
using kr::sim::AdjustVertexHeight;
using kr::sim::SetVertexKind;
using kr::sim::TerrainKind;

namespace {

    constexpr TerrainPick kHover{3, 4, 4, 5};
    constexpr TerrainPick kOtherHover{7, 7, 7, 8};

    void requireAdjust(const std::optional<kr::sim::Command>& command, int x, int y, int delta) {
        REQUIRE(command.has_value());
        const auto* adjust = std::get_if<AdjustVertexHeight>(&*command);
        REQUIRE(adjust != nullptr);
        CHECK(adjust->x == x);
        CHECK(adjust->y == y);
        CHECK(adjust->delta == delta);
    }

}

TEST_CASE("TerrainEditor raises the vertex picked at press every tick while held", "[game][editor]") {
    TerrainEditor editor;
    Input input;
    input.onMouseButton(MouseButton::Left, true);
    editor.onFrame(input, kHover);
    requireAdjust(editor.commandForTick(), 4, 5, kHeightStep);

    // The rising terrain moves the pick; the edit stays on the vertex grabbed at the press.
    input.beginFrame();
    editor.onFrame(input, kOtherHover);
    requireAdjust(editor.commandForTick(), 4, 5, kHeightStep);
    requireAdjust(editor.commandForTick(), 4, 5, kHeightStep);

    input.beginFrame();
    input.onMouseButton(MouseButton::Left, false);
    editor.onFrame(input, kOtherHover);
    CHECK_FALSE(editor.commandForTick().has_value());
}

TEST_CASE("TerrainEditor lowers with the right button and keeps a click shorter than a tick",
          "[game][editor]") {
    TerrainEditor editor;
    Input input;
    input.onMouseButton(MouseButton::Right, true);
    input.onMouseButton(MouseButton::Right, false);
    editor.onFrame(input, kHover);
    input.beginFrame();
    editor.onFrame(input, kOtherHover); // no tick in the click's frame
    requireAdjust(editor.commandForTick(), 4, 5, -kHeightStep);
    CHECK_FALSE(editor.commandForTick().has_value());
}

TEST_CASE("TerrainEditor does nothing without a picked vertex", "[game][editor]") {
    TerrainEditor editor;
    Input input;
    input.onMouseButton(MouseButton::Left, true);
    editor.onFrame(input, std::nullopt);
    CHECK_FALSE(editor.commandForTick().has_value());
}

TEST_CASE("TerrainEditor paints the selected kind on the hovered vertex in kind mode", "[game][editor]") {
    TerrainEditor editor;
    Input input;
    input.onKey(Key::K, true);
    input.onKey(Key::E, true);
    editor.onFrame(input, kHover);
    CHECK(editor.mode() == EditMode::Kind);
    CHECK(editor.paintKind() == kPaintKinds[1]);

    input.beginFrame();
    input.onMouseButton(MouseButton::Left, true);
    editor.onFrame(input, kHover);
    auto command = editor.commandForTick();
    REQUIRE(command.has_value());
    const auto* paint = std::get_if<SetVertexKind>(&*command);
    REQUIRE(paint != nullptr);
    CHECK(paint->x == 4);
    CHECK(paint->y == 5);
    CHECK(paint->kind == TerrainKind::Dirt);

    // Painting follows the pointer while held.
    input.beginFrame();
    editor.onFrame(input, kOtherHover);
    command = editor.commandForTick();
    REQUIRE(command.has_value());
    CHECK(std::get<SetVertexKind>(*command).y == 8);
}

TEST_CASE("TerrainEditor cycles the paint kind with Q and E", "[game][editor]") {
    TerrainEditor editor;
    Input input;
    input.onKey(Key::Q, true);
    editor.onFrame(input, std::nullopt);
    CHECK(editor.paintKind() == kPaintKinds.back());
    input.beginFrame();
    input.onKey(Key::Q, false);
    input.onKey(Key::E, true);
    editor.onFrame(input, std::nullopt);
    CHECK(editor.paintKind() == kPaintKinds.front());
    input.beginFrame();
    input.onKey(Key::H, true);
    editor.onFrame(input, std::nullopt);
    CHECK(editor.mode() == EditMode::Height);
}
