#include "game_input.hpp"

#include <algorithm>
#include <cmath>

namespace kr::game {

    namespace {

        // Longest frame the camera integrates, so a stall (window drag, breakpoint) does not fling the view
        // away.
        constexpr float kMaxCameraStepSeconds = 0.1F;

    }

    GameInput::GameInput(const sim::TerrainView& terrain, const MapRect& map, const Options& options)
        : m_options(options), m_cameraMap(cameraMap(terrain)) {
        m_camera.centreX = static_cast<float>(terrain.width) * 0.5F;
        m_camera.centreY = static_cast<float>(terrain.height) * 0.5F;
        clampCamera(m_camera, m_cameraMap, map.size);
    }

    void GameInput::update(const platform::Input& input, float seconds, const sim::TerrainView& terrain,
                           const MapRect& map) {
        const bool mouseCaptured = updateUi(input);
        updateWorld(input, terrain, map, mouseCaptured);
        updateCameraStep(input, seconds, map, mouseCaptured);
        // The world step picked with the camera of the previous frame, which is what the player clicked on;
        // the highlight is drawn with the camera as it is now, so it needs the pick under that one.
        if (!mouseCaptured) {
            m_hover = pickUnderPointer(input.pointer(), terrain, map);
        }
    }

    void GameInput::onTerrainHeightChanged(const sim::TerrainView& terrain) noexcept {
        m_cameraMap = cameraMap(terrain);
    }

    bool GameInput::updateUi(const platform::Input& /*input*/) noexcept {
        return false;
    }

    void GameInput::updateWorld(const platform::Input& input, const sim::TerrainView& terrain,
                                const MapRect& map, bool mouseCaptured) {
        m_hover = mouseCaptured ? std::nullopt : pickUnderPointer(input.pointer(), terrain, map);
        if (m_options.terrainEditor) {
            m_editor.onFrame(input, m_hover);
        }
    }

    // mouseCaptured is for the wheel and the middle-button drag, which belong to the map only when the UI
    // did not take the mouse; nothing captures it yet. Edge panning ignores it (ADR-0010 point 5).
    void GameInput::updateCameraStep(const platform::Input& input, float seconds, const MapRect& map,
                                     bool mouseCaptured) {
        const CameraPlacement placement{map.x, {map.x + map.size.width, map.size.height}, mouseCaptured};
        updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, map.size,
                     placement);
    }

    std::optional<render::TerrainPick> GameInput::pickUnderPointer(platform::PointerPosition pointer,
                                                                   const sim::TerrainView& terrain,
                                                                   const MapRect& map) const {
        const float x = pointer.x - static_cast<float>(map.x);
        if (x < 0.0F || pointer.y < 0.0F || x >= static_cast<float>(map.size.width) ||
            pointer.y >= static_cast<float>(map.size.height)) {
            return std::nullopt;
        }
        // The drawn colour of a pixel is sampled at its centre.
        const render::ScreenPoint centre{std::floor(x) + 0.5F, std::floor(pointer.y) + 0.5F};
        return render::pickTerrain(terrain, m_camera.terrainCamera(), map.size, centre);
    }

}
