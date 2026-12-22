#pragma once

#include "editor/map_pointer.hpp"
#include "editor/side_column.hpp"
#include "map_view.hpp"
#include "screen.hpp"

#include <kr/game/camera.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // The map editor's screen: it shows the opened or a new map without fog of war, with the camera of a
    // match, beside the side column with its tabs and fixed strip. A press on the map goes to the tool of the
    // shown page; Esc takes a running stroke back, else puts the tool away, else opens the Menu page. The
    // changes are not saved anywhere. The shown world never ticks. Try map asks to play the map file as it is
    // on disk; a new map has no file yet, so the button stays disabled. A launch shows its loading and error
    // views here; Back or Esc leaves the error view for editing. A map that cannot be read opens on the error
    // view, from which Back or Esc closes the editor.
    class EditorScreen final : public Screen {
    public:
        // Reads the map or builds the new one. The language of the UI must not change meanwhile.
        EditorScreen(const EditorContext& context, const menu::EditorSource& source);

        [[nodiscard]] Transition frame() override;
        void onEnter() override;
        void onLeave() override;
        [[nodiscard]] ui::ClickSound takeClickSound() override {
            return std::exchange(m_clickSound, ui::ClickSound::None);
        }
        void showLoading(const std::string& title) override;
        void showLaunchError(const std::string& text) override;

    private:
        enum class View : std::uint8_t { Editing, Loading, Error };

        void open(const menu::EditorSource& source);
        void show(View view);
        void place(platform::FramebufferSize logical);
        // Moves the camera and picks the tile under the pointer.
        void updateView(const platform::Input& input, float seconds, bool overUi);
        // Writes the tile under the pointer and its height over the map's top left corner.
        void refreshReadout();
        // Gives the pointer to the tool of the shown page: starts, continues and ends its stroke.
        void updatePointer(const platform::Input& input, bool overUi, std::int32_t elapsedMs);
        // Shows what the document changed.
        void applyChange(const mapdoc::Change& change);
        void endStroke();
        void cancelStroke();
        void uploadTeamColors();
        void drawWorld(std::int64_t nowNs);
        EditorContext m_context;
        ui::UiTree m_tree;
        View m_view = View::Editing;
        // The edited map and the world showing it; all empty when it could not be read. The renderers keep
        // none of it, so it is uploaded again after another screen used them.
        std::optional<mapdoc::EditorDocument> m_document;
        std::optional<mapdoc::DisplayWorld> m_display;
        std::optional<EditorSession> m_session;
        std::optional<SideColumn> m_column; // made after the background, which it draws over
        MapPointer m_pointer;
        MapTool* m_strokeTool = nullptr; // set while its stroke is open
        bool m_mapHovered = false;       // the map has the pointer
        std::array<data::Rgb8, content::kMaxPlayers> m_teamColors{};
        Camera m_camera;
        CameraMap m_cameraMap;
        MapRect m_mapRect;
        std::optional<render::TerrainPick> m_hover;
        WorldDrawList m_drawList;                  // reused every frame
        std::vector<render::GroundDecal> m_decals; // field fences, reused every frame
        std::int64_t m_previousNs = 0;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_readout = ui::kNoControl;
        ui::ControlId m_page = ui::kNoControl;
        ui::ControlId m_loading = ui::kNoControl;
        ui::ControlId m_errorHeader = ui::kNoControl;
        ui::ControlId m_errorText = ui::kNoControl;
        ui::ControlId m_errorBack = ui::kNoControl;
    };
}
