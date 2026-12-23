#include "editor/map_pointer.hpp"
#include "editor/minimap_refresh.hpp"
#include "editor/page_switch.hpp"
#include "editor/terrain_page.hpp"

#include <kr/game/minimap_drag.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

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
                        kr::render::Viewport, kr::sim::TilePos, kr::render::MapDrawList&) const override {}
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

// No press means no stroke is opened, so the map and its undo history stay as they are.
TEST_CASE("the right button does nothing with the ground tool and does not block the left one",
          "[game][editor]") {
    const kr::mapdoc::BrushArea area;
    const kr::data::ObjectGroups groups;
    const kr::data::MapElements elements{};
    const kr::sim::TreeRules trees;
    const kr::game::ObjectTool objects(area, groups, elements, trees);
    const kr::game::KindTool tool(area, objects);
    MapPointer pointer;
    Input input;
    frame(input, MouseButton::Right, true);
    const MapPointer::Step right = pointer.step(input, false, true, &tool);
    CHECK_FALSE(right.press);
    CHECK_FALSE(right.select);
    CHECK(right.hover);
    frame(input, MouseButton::Left, true); // while the right one is held
    CHECK(pointer.step(input, false, true, &tool).press == MouseButton::Left);
    frame(input, MouseButton::Left, false);
    CHECK(pointer.step(input, false, true, &tool).release);
    frame(input, MouseButton::Left, true);
    CHECK(pointer.step(input, false, true, &tool).press == MouseButton::Left);
}

TEST_CASE("a left click selects only while no tool is chosen", "[game][editor]") {
    const kr::mapdoc::BrushArea area;
    const kr::data::ObjectGroups groups;
    const kr::data::MapElements elements{};
    const kr::sim::TreeRules trees;
    const kr::game::ObjectTool objects(area, groups, elements, trees);
    kr::game::KindTool tool(area, objects);
    const auto click = [&tool] {
        MapPointer pointer;
        Input input;
        frame(input, MouseButton::Left, true);
        return pointer.step(input, false, true, &tool);
    };
    CHECK_FALSE(click().select);
    CHECK(click().press);
    tool.letGo(); // the page stays, with no ground chosen
    CHECK(click().select);
    CHECK_FALSE(click().press);
}

TEST_CASE("the time of a tool adds up to the time passed at any frame rate", "[game][editor]") {
    // Frames of a sixth of a millisecond and of 6.9 ms, over one second each.
    for (const std::int64_t frameNs : {166'667, 6'944'444}) {
        std::int64_t total = 0;
        std::int64_t previous = 123'456'789;
        const std::int64_t end = previous + 1'000'000'000;
        while (previous < end) {
            const std::int64_t now = std::min(previous + frameNs, end);
            total += kr::game::frameMs(previous, now);
            previous = now;
        }
        CHECK(total == 1000);
    }
}

TEST_CASE("only a press on the minimap starts its drag, which lasts until the release", "[game][editor]") {
    kr::game::MinimapDrag drag;
    Input input;
    frame(input, MouseButton::Left, true); // pressed elsewhere
    CHECK_FALSE(drag.update(input, false, false, 100));
    input.beginFrame(); // and dragged over the minimap
    CHECK_FALSE(drag.update(input, true, false, 100));
    frame(input, MouseButton::Left, false);
    CHECK_FALSE(drag.update(input, true, false, 100));
    frame(input, MouseButton::Left, true);
    CHECK(drag.update(input, true, false, 100));
    input.beginFrame(); // held off the minimap
    CHECK(drag.update(input, false, false, 100));
    frame(input, MouseButton::Left, false);
    CHECK_FALSE(drag.update(input, false, false, 100));
}

TEST_CASE("the editor's minimap is drawn again only for a changed map, at most every interval",
          "[game][editor]") {
    constexpr std::int64_t kInterval = kr::game::MinimapRefresh::kIntervalNs;
    kr::game::MinimapRefresh refresh;
    CHECK(refresh.due(1, 176, 0));
    CHECK_FALSE(refresh.due(1, 176, 10 * kInterval));
    CHECK(refresh.due(2, 176, 10 * kInterval));
    CHECK_FALSE(refresh.due(3, 176, 10 * kInterval + 1));
    CHECK(refresh.due(3, 176, 11 * kInterval)); // the change held back is not lost
    CHECK(refresh.due(3, 352, 11 * kInterval + 1));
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

TEST_CASE("no tab is lit while a page without a tab covers its page", "[game][editor]") {
    kr::ui::UiTree tree{kr::ui::UiAssets{}};
    FakePage page(tree, nullptr);
    FakePage selection(tree, nullptr);
    FakePage problems(tree, nullptr);
    kr::game::PageSwitch pages({&page, &page, &page, &page}, selection, problems);
    pages.select(kr::game::kTownTab);
    selection.open = true;
    CHECK(pages.litTab() == kr::game::kNoEditorTab);
    selection.open = false;
    CHECK(pages.litTab() == kr::game::kTownTab);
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