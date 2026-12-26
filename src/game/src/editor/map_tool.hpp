#pragma once

#include "../build_cursor.hpp"

#include <kr/game/shown_terrain.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/map_draw_list.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/direction.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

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
        const data::UnitDatFile* unitDat = nullptr; // the units' pictures, for tools that draw ghosts
        // The map vertex nearest the pointer, for tools that work on vertices; kept from the last frame
        // while the pointer is off the map.
        sim::TilePos vertex{};
        ShownTerrain* view = nullptr; // null: the map is always shown as it is
        // Set by a tool whose sample reached a mountain the view hides; the editor then shows the mountains.
        bool reachedMountain = false;
        // The shown map's terrain as it is drawn, for placing things on screen.
        [[nodiscard]] sim::TerrainView shownTerrain() const {
            const sim::TerrainView terrain = display.world().terrainView();
            return view == nullptr ? terrain : view->shown(terrain);
        }
    };

    // The ground a left press would paint: `kind` over the brush of `shape` and `size` around `centre`, a
    // tile for an odd size and a vertex for an even one. `amount` is the ore an ore kind lays in the middle.
    struct PaintAim {
        sim::TerrainKind kind = sim::TerrainKind::Grass;
        std::uint8_t amount = mapdoc::kMaxDepositAmount;
        std::uint8_t slope = mapdoc::kMaxDepositSlope;
        std::optional<sim::TerrainKind> mask{};
        std::uint8_t style = 0; // data::makeTileStyle
        mapdoc::Shape shape = mapdoc::Shape::Circle;
        std::int32_t size = 0;
        sim::TilePos centre{};

        friend bool operator==(const PaintAim&, const PaintAim&) = default;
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

        // False for a tool the right button does nothing with: it opens no stroke and never reaches press().
        [[nodiscard]] virtual bool usesRightButton() const noexcept { return true; }
        // False while the tool has nothing for the left button: the press selects what is there, as on a page
        // without a tool.
        [[nodiscard]] virtual bool usesLeftButton() const noexcept { return true; }
        // Whether a press of `button` starts a stroke that lays or erases map objects.
        [[nodiscard]] virtual bool writesObjects(platform::MouseButton) const noexcept { return false; }
        // The left or right button went down on `tile`; drag() follows in the same frame.
        virtual void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) = 0;
        // Every frame of the stroke with the pointer on the map, `elapsedMs` since the last frame.
        virtual void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) = 0;
        // A frame of the stroke with the pointer off the map: the next drag() does not join the last one.
        virtual void leave() {}
        virtual void release(EditorSession& session) = 0;
        // The right button went down on the map, for a tool that does not use it for strokes.
        virtual void rightClick() {}
        // Asked after a press of the right button: whether holding it chooses a facing, which aim() is then
        // told every frame until release(). A choice that is cancelled takes the stroke back.
        [[nodiscard]] virtual bool choosesDirection() const noexcept { return false; }
        // The facing chosen so far; none while the pointer is near the press point.
        virtual void aim(std::optional<sim::Direction>) {}
        // True when Ctrl or Shift with the wheel belongs to the tool, so the camera does not zoom then.
        [[nodiscard]] virtual bool takesWheel() const noexcept { return false; }
        // Shows what a press on `tile` would touch: drawn over the map at once through `terrain`, or added
        // to `overlay`, which the caller draws.
        virtual void drawCursor(const EditorSession&, render::TerrainRenderer& /*terrain*/,
                                const render::TerrainCamera&, render::Viewport, sim::TilePos /*tile*/,
                                render::MapDrawList& /*overlay*/) const {}
        // Adds the match's build cursor marks that a press on `tile` shows. `stroking`: a stroke of this
        // tool is running, so the marks are those of its button.
        virtual void cursorMarks(const EditorSession&, sim::TilePos /*tile*/, bool /*stroking*/,
                                 std::vector<CursorMark>& /*out*/) const {}
        // Adds what the cursor on `tile` shows among the world's sprites; `stroking` as for cursorMarks.
        virtual void cursorSprites(const EditorSession&, sim::TilePos /*tile*/, bool /*stroking*/,
                                   render::WorldSpriteLayer& /*sprites*/) const {}
        // The ground a left press on `tile` would paint, which the editor shows painted in place of the
        // map; none for a tool that paints no ground.
        [[nodiscard]] virtual std::optional<PaintAim> paintAim(const EditorSession&,
                                                               sim::TilePos /*tile*/) const {
            return std::nullopt;
        }
    };

}
