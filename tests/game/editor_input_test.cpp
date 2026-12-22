#include "editor/map_pointer.hpp"
#include "editor/page_switch.hpp"

#include <catch2/catch_test_macros.hpp>

using kr::game::EditorSession;
using kr::game::MapPointer;
using kr::game::MapTool;
using kr::platform::Input;
using kr::platform::MouseButton;

namespace {

    class IdleTool final : public MapTool {
    public:
        void press(EditorSession&, kr::sim::TilePos, MouseButton) override {}
        void drag(EditorSession&, kr::sim::TilePos, std::int32_t) override {}
        void release(EditorSession&) override {}
        void drawCursor(const EditorSession&, kr::render::TerrainRenderer&, const kr::render::TerrainCamera&,
                        kr::render::Viewport, kr::sim::TilePos) const override {}
    };

    void frame(Input& input, MouseButton button, bool down) {
        input.beginFrame();
        input.onMouseButton(button, down);
    }

}

TEST_CASE("a press on the interface never reaches the map", "[game][editor]") {
    const IdleTool tool;
    MapPointer pointer;
    Input input;
    frame(input, MouseButton::Left, true);
    const MapPointer::Step pressed = pointer.step(input, true, false, &tool);
    CHECK_FALSE(pressed.press);
    CHECK_FALSE(pressed.hover);
    input.beginFrame(); // dragged onto the map
    const MapPointer::Step dragged = pointer.step(input, false, true, &tool);
    CHECK_FALSE(dragged.press);
    CHECK_FALSE(dragged.drag);
    CHECK_FALSE(dragged.hover);
}

TEST_CASE("a stroke that started on the map goes on across the interface", "[game][editor]") {
    const IdleTool tool;
    MapPointer pointer;
    Input input;
    frame(input, MouseButton::Right, true);
    CHECK(pointer.step(input, false, true, &tool).press == MouseButton::Right);
    input.beginFrame();
    const MapPointer::Step over = pointer.step(input, true, true, &tool);
    CHECK(over.drag);
    CHECK(over.hover);
    CHECK_FALSE(over.release);
    frame(input, MouseButton::Right, false);
    CHECK(pointer.step(input, true, true, &tool).release);
}

TEST_CASE("a stroke ends when its tool is hidden, and without a tool a left click selects",
          "[game][editor]") {
    const IdleTool tool;
    MapPointer pointer;
    Input input;
    frame(input, MouseButton::Left, true);
    CHECK(pointer.step(input, false, true, &tool).press);
    input.beginFrame();
    const MapPointer::Step hidden = pointer.step(input, false, true, nullptr);
    CHECK(hidden.release);
    CHECK_FALSE(hidden.drag);
    CHECK_FALSE(hidden.select); // the held button does not turn into a click
    frame(input, MouseButton::Left, false);
    static_cast<void>(pointer.step(input, false, true, nullptr));
    frame(input, MouseButton::Left, true);
    const MapPointer::Step click = pointer.step(input, false, true, nullptr);
    CHECK(click.select);
    CHECK_FALSE(click.press);
}

namespace {

    class FakePage final : public kr::game::TablessPage {
    public:
        FakePage(kr::ui::UiTree& tree, MapTool* pageTool) : TablessPage(tree), m_tool(pageTool) {}
        [[nodiscard]] MapTool* tool() noexcept override { return m_tool; }
        [[nodiscard]] bool isOpen() const noexcept override { return open; }
        void close() noexcept override { open = false; }
        bool open = false;

    private:
        MapTool* m_tool;
    };

}

TEST_CASE("a tool works only while its page is shown", "[game][editor]") {
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    IdleTool tool;
    FakePage terrain(tree, &tool);
    FakePage other(tree, nullptr);
    FakePage selection(tree, nullptr);
    FakePage problems(tree, nullptr);
    kr::game::PageSwitch pages({&terrain, &other, &other, &other}, selection, problems);
    CHECK(pages.tool() == &tool);
    problems.open = true;
    CHECK(pages.tool() == nullptr);
    pages.select(kr::game::kPlayersTab);
    CHECK_FALSE(problems.open);
    CHECK(pages.tool() == nullptr);
    pages.select(kr::game::kTerrainTab);
    CHECK(pages.tool() == &tool);
}