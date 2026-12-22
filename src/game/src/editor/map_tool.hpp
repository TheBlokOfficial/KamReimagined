#pragma once

#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/map_draw_list.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/direction.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>

namespace kr::game {

    // The open map, as the pages and tools of the editor see it. Replaced whole when another map opens.
    struct EditorSession {
        mapdoc::EditorDocument& document;
        mapdoc::DisplayWorld& display;
        std::uint8_t player = 0;       // the active player, whom the tools place for
        std::filesystem::path mapPath; // the opened file; empty for a new map
        // Puts what an edit changed on screen. For edits made outside a map tool, which makes them as
        // `document.beginStroke()`, the writes, `apply(stroke.takeChange())`, `document.endStroke()`.
        std::function<void(const mapdoc::Change&)> apply;
        // The map vertex nearest the pointer, for tools that work on vertices; kept from the last frame
        // while the pointer is off the map.
        sim::TilePos vertex{};
    };

    // What the pointer does on the map while a page offers it. The editor opens a stroke before press() and
    // closes it after release(), so a tool writes through `session.document.openStroke()` and the editor
    // shows what it wrote. A stroke taken back gets no release(): press() starts the tool afresh.
    class MapTool {
    public:
        MapTool() = default;
        MapTool(const MapTool&) = delete;
        MapTool& operator=(const MapTool&) = delete;
        MapTool(MapTool&&) = delete;
        MapTool& operator=(MapTool&&) = delete;
        virtual ~MapTool() = default;

        // The left or right button went down on `tile`; drag() follows in the same frame.
        virtual void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) = 0;
        // Every frame of the stroke with the pointer on the map, `elapsedMs` since the last frame.
        virtual void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) = 0;
        // A frame of the stroke with the pointer off the map: the next drag() does not join the last one.
        virtual void leave() {}
        virtual void release(EditorSession& session) = 0;
        // True when Ctrl or Shift with the wheel belongs to the tool, so the camera does not zoom then.
        [[nodiscard]] virtual bool takesWheel() const noexcept { return false; }
        // Shows what a press on `tile` would touch: drawn over the map at once through `terrain`, or added
        // to `overlay`, which the caller draws.
        virtual void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                                const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                                render::MapDrawList& overlay) const = 0;
    };

}
