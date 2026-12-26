#pragma once

#include "editor/map_pointer.hpp"
#include "editor/side_column.hpp"
#include "editor/vein_labels.hpp"
#include "map_view.hpp"
#include "screen.hpp"
#include "world_view.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/group_march.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/render/map_draw_renderer.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // The map editor's screen: it shows the opened or a new map without fog of war, with the camera of a
    // match, beside the side column with its tabs and fixed strip. A press on the map goes to the tool of the
    // shown page; Esc takes a running stroke back, else puts the tool away, else opens the Menu page. Save
    // writes over a map of the project's own format and asks for the name of a new one otherwise. The shown
    // world never ticks. Try map asks to play a scratch copy of the edited map, which is deleted once editing
    // goes on. A launch shows its loading and error views here; Back or Esc leaves the error view for
    // editing. A map that cannot be read opens on the error view, from which Back or Esc closes the editor.
    class EditorScreen final : public Screen {
    public:
        // Reads the map or builds the new one. The language of the UI must not change meanwhile.
        EditorScreen(const EditorContext& context, const menu::EditorSource& source);
        ~EditorScreen() override;
        EditorScreen(const EditorScreen&) = delete;
        EditorScreen& operator=(const EditorScreen&) = delete;
        EditorScreen(EditorScreen&&) = delete;
        EditorScreen& operator=(EditorScreen&&) = delete;

        // False when the map could not be read and only the error view is left, or when the tile of the
        // context's `show` is not on the map.
        [[nodiscard]] bool opened() const noexcept { return m_document.has_value() && !m_tileOffMap; }

        [[nodiscard]] Transition frame() override;
        void onEnter() override;
        void onLeave() override;
        [[nodiscard]] ui::ClickSound takeClickSound() override {
            return std::exchange(m_clickSound, ui::ClickSound::None);
        }
        [[nodiscard]] bool settingsOpen() const override { return m_settings && m_settings->isOpen(); }
        [[nodiscard]] bool takeSettingsClosed() override { return std::exchange(m_settingsClosed, false); }
        void showLoading(const std::string& title) override;
        void showLaunchError(const std::string& text) override;
        // With unsaved changes, asks about them as the button that closes the editor does; agreeing or saving
        // then ends the program.
        [[nodiscard]] bool holdClose() override;

    private:
        enum class View : std::uint8_t { Editing, Loading, Error };

        void open(const menu::EditorSource& source);
        // Takes the context's `show`, all but its stroke, which needs the renderers to hold the map.
        void applyShow();
        // One left click of the shown page's tool on the pinned tile, held for a second.
        void paintPinned();
        void show(View view);
        void place(platform::FramebufferSize logical);
        // Moves the camera and picks the tile under the pointer.
        void updateView(const platform::Input& input, float seconds, bool overUi, bool overBox);
        // Writes the map's name, and the tile under the pointer with its height, over the map's top left
        // corner.
        void refreshReadout();
        // Gives the pointer to the tool of the shown page: starts, continues and ends its stroke.
        void updatePointer(const platform::Input& input, bool overUi, std::int32_t elapsedMs);
        // Whether a left press on the map now would select what is under the pointer.
        [[nodiscard]] bool overSelectable() const;
        // Shows what the document changed.
        void applyChange(const mapdoc::Change& change);
        // Shows the map with its heights or flat, as the column's switch says.
        void followViewOptions();
        // Shows again the hidden parts that a press of `button` with `tool` on `tile` is about to edit.
        void showEdited(const MapTool& tool, platform::MouseButton button, sim::TilePos tile);
        // Shows the hidden mountains once a sample of the tool has reached one.
        void showReached();
        // Hands the whole map, as it is shown, to the renderer.
        void uploadShown();
        // Shows the map at its new size, everything on it `moved` tiles from where it was.
        void followResize(sim::TilePos moved);
        // Shows the other map that took the place of the one shown, from its first start.
        void followReplacement();
        void reloadMap();
        void endStroke();
        void cancelStroke();
        [[nodiscard]] mapdoc::EditRules editRules() const noexcept;
        // Saves under `name`, or with an empty one where the map came from, as mapdoc::saveUnder does; asks
        // for a name or shows why not. True when the map was written.
        bool save(const std::string& name);
        // Opens the name entry with the name of a map that may be written over, else with a free name.
        void askName();
        // Shows a failure on the Menu page and logs it.
        void showFailure(std::uint32_t text, const std::vector<content::MapIssue>& issues);
        // Writes the scratch copy and asks to play it; nothing to do when it cannot be written.
        [[nodiscard]] Transition tryMap();
        void removeTryCopy();
        // Computes the painting preview anew when what it shows changed, and takes it off the map when no
        // click would paint. Before drawWorld in a frame.
        void refreshPreview(const platform::Input& input);
        void drawWorld(std::int64_t nowNs);
        EditorContext m_context;
        ui::UiTree m_tree;
        View m_view = View::Editing;
        // The edited map and the world showing it; all empty when it could not be read. The renderers keep
        // none of it, so it is uploaded again after another screen used them.
        std::optional<mapdoc::EditorDocument> m_document;
        std::optional<mapdoc::DisplayWorld> m_display;
        ShownTerrain m_shown; // the session refers to it
        std::optional<EditorSession> m_session;
        std::optional<SideColumn> m_column;       // made after the background, which it draws over
        std::optional<SettingsWindow> m_settings; // made last, so it draws over everything
        bool m_settingsClosed = false;
        MapPointer m_pointer;
        MapTool* m_strokeTool = nullptr; // set while its stroke is open
        DirectionChoice m_choice;        // of the running stroke, for a tool that chooses a facing
        bool m_mapHovered = false;       // the map has the pointer
        std::array<data::Rgb8, content::kMaxPlayers> m_teamColors{};
        std::uint64_t m_mapChanges = 0; // of what is shown, live during a stroke
        Camera m_camera;
        CameraMap m_cameraMap;
        MapRect m_mapRect;
        std::optional<render::TerrainPick> m_hover;
        std::optional<sim::TilePos> m_pinnedTile; // takes the pointer's place over the map
        bool m_paintPinned = false;               // a stroke at m_pinnedTile is still to be made
        bool m_selectPinned = false;              // what stands at m_pinnedTile is still to be selected
        bool m_tileOffMap = false;
        bool m_scriptPending = false; // what --editor-show presses is still to be pressed
        WorldBuffers m_buffers;
        std::optional<VeinLabels> m_veinLabels;                  // made with the document
        std::optional<render::MapDrawRenderer> m_cursorRenderer; // none: brushes show nothing on the map
        render::MapDrawList m_cursorOverlay;                     // reused every frame
        std::optional<render::MapDrawRenderer> m_areaRenderer;   // none: reveal areas are not shown
        render::MapDrawList m_areaOverlay;                 // the reveal areas, as m_areaRenderer holds them
        std::vector<CursorMark> m_cursorMarks;             // the tool's, of the frame being drawn
        std::vector<render::SpriteInstance> m_markSprites; // reused every frame
        std::vector<sim::TilePos> m_quadTiles;             // reused every frame
        // What the renderer's preview shows, with m_mapChanges as it was computed; none: no preview.
        std::optional<std::pair<PaintAim, std::uint64_t>> m_previewed;
        std::filesystem::path m_tryCopy; // of the test match under way or just ended
        bool m_savedMaps = false;        // the menu's map lists are out of date
        bool m_closePending = false;     // the program closes once the unsaved changes are saved or let go
        std::int64_t m_noticeUntilNs = 0;
        ui::ControlId m_notice = ui::kNoControl;
        std::int64_t m_previousNs = 0;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_mapName = ui::kNoControl;
        ui::ControlId m_readout = ui::kNoControl;
        ui::ControlId m_page = ui::kNoControl;
        ui::ControlId m_loading = ui::kNoControl;
        ui::ControlId m_errorHeader = ui::kNoControl;
        ui::ControlId m_errorText = ui::kNoControl;
        ui::ControlId m_errorBack = ui::kNoControl;
    };
}
