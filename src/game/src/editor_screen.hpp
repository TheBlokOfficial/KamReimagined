#pragma once

#include "game_ui.hpp"
#include "map_view.hpp"
#include "screen.hpp"
#include "startup_assets.hpp"

#include <kr/core/logger.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // What the editor borrows from the run; all of it outlives the screen.
    struct EditorContext {
        const StartupAssets& assets;
        render::TerrainRenderer& terrain;
        render::WorldSpriteLayer* sprites; // null: objects, houses and units are not drawn
        platform::Window& window;
        platform::Clock& clock;
        core::Logger& log;
        GameUi& ui;
        const data::Settings& settings; // read every frame, so a changed scroll speed applies at once
        std::uint64_t mapSeed;          // picks the variants of computed terrain looks, as in a match
        std::optional<Camera> camera;   // where the camera starts, in place of the first start screen
    };

    // The map editor's screen: it shows the opened or a new map without fog of war, with the camera of a
    // match and an outline of the tiles under the brush, beside a column with Quick play and Quit. Dragging
    // with the left button plants trees and with the right one removes objects; Esc during a drag takes it
    // back. The changes are not saved anywhere. The shown world never ticks. Quick play asks to play the
    // map file as it is on disk; a new map has no file yet, so the button stays disabled. A launch shows its
    // loading and error views here; Back or Esc leaves the error view for editing, and Quit or Esc while
    // editing asks to close the editor. A map that cannot be read opens on the error view, from which Back
    // or Esc closes the editor.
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
        void updateView(float seconds);
        // Starts, continues and ends the stroke of a mouse drag.
        void updateHistory(const platform::Input& input);
        void updatePaint(const platform::Input& input, std::int32_t elapsedMs);
        // Shows what the document changed.
        void applyChange(const mapdoc::Change& change);
        void endPaint();
        void cancelPaint();
        void drawWorld(std::int64_t nowNs);

        EditorContext m_context;
        ui::UiTree m_tree;
        View m_view = View::Editing;
        std::filesystem::path m_mapPath; // empty: a new map
        // The edited map and the world showing it; both empty when it could not be read. The renderers keep
        // none of it, so it is uploaded again after another screen used them.
        std::optional<mapdoc::EditorDocument> m_document;
        std::optional<mapdoc::DisplayWorld> m_display;
        std::optional<platform::MouseButton> m_paintButton; // set while its stroke is open
        std::optional<sim::TilePos> m_lastSample;           // the tile the drag painted last
        std::uint32_t m_strokeSeed = 0;                     // new for every stroke
        Camera m_camera;
        CameraMap m_cameraMap;
        MapRect m_mapRect;
        std::optional<render::TerrainPick> m_hover;
        WorldDrawList m_drawList;                  // reused every frame
        std::vector<render::GroundDecal> m_decals; // field fences, reused every frame
        std::int64_t m_previousNs = 0;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        ui::ControlId m_background = ui::kNoControl;
        ui::ControlId m_page = ui::kNoControl;
        ui::ControlId m_column = ui::kNoControl;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_sourceName = ui::kNoControl;
        ui::ControlId m_play = ui::kNoControl;
        ui::ControlId m_quit = ui::kNoControl;
        ui::ControlId m_loading = ui::kNoControl;
        ui::ControlId m_errorHeader = ui::kNoControl;
        ui::ControlId m_errorText = ui::kNoControl;
        ui::ControlId m_errorBack = ui::kNoControl;
    };

}
