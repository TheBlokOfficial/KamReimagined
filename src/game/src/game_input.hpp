#pragma once

#include "map_view.hpp"

#include <kr/game/camera.hpp>
#include <kr/game/terrain_editor.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // The player's input for one frame, in a fixed order (ADR-0010 point 5): the UI first, so it can take the
    // mouse; then the world (hover, and later selection and orders), which only sees the mouse when the UI
    // did not take it; then the camera. Window-free: the caller passes the polled Input.
    class GameInput {
    public:
        struct Options {
            // The hand whose units the player commands (ADR-0010 point 5); ordering needs it from U6a on.
            std::uint8_t localHand = 0;
            // --terrain-editor: the only way the TerrainEditor reacts to input.
            bool terrainEditor = false;
        };

        GameInput(const sim::TerrainView& terrain, const MapRect& map, const Options& options);

        // Once per frame, after input polling. `seconds` is the real frame time.
        void update(const platform::Input& input, float seconds, const sim::TerrainView& terrain,
                    const MapRect& map);

        // A raised or lowered vertex near the top edge changes how far the view may go above it.
        void onTerrainHeightChanged(const sim::TerrainView& terrain) noexcept;

        // Once per simulated tick, before World::tick(): the command the world's input yields, if any.
        [[nodiscard]] std::optional<sim::Command> commandForTick() noexcept {
            return m_options.terrainEditor ? m_editor.commandForTick() : std::nullopt;
        }

        [[nodiscard]] std::uint8_t localHand() const noexcept { return m_options.localHand; }
        [[nodiscard]] bool terrainEditorEnabled() const noexcept { return m_options.terrainEditor; }
        [[nodiscard]] const Camera& camera() const noexcept { return m_camera; }
        [[nodiscard]] const TerrainEditor& editor() const noexcept { return m_editor; }
        [[nodiscard]] const std::optional<render::TerrainPick>& hover() const noexcept { return m_hover; }

    private:
        // Extension point of the UI step; true when the UI holds the mouse this frame.
        [[nodiscard]] bool updateUi(const platform::Input& input) noexcept;
        void updateWorld(const platform::Input& input, const sim::TerrainView& terrain, const MapRect& map,
                         bool mouseCaptured);
        void updateCameraStep(const platform::Input& input, float seconds, const MapRect& map,
                              bool mouseCaptured);

        [[nodiscard]] std::optional<render::TerrainPick> pickUnderPointer(platform::PointerPosition pointer,
                                                                          const sim::TerrainView& terrain,
                                                                          const MapRect& map) const;

        Options m_options;
        Camera m_camera;
        CameraMap m_cameraMap;
        TerrainEditor m_editor;
        std::optional<render::TerrainPick> m_hover;
    };

}
