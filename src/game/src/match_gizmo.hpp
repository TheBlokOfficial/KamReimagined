#pragma once

#include "minimap.hpp"

#include <kr/core/logger.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/gizmo/toggle_panel.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/map_draw_renderer.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace kr::game {

    // The tint the debug layers put on a match's minimap: the enabled minimap layers of `registry` read from
    // `source`, both borrowed by the returned function. Empty without a registry, and in a multiplayer match,
    // because the layers show what the fog hides.
    [[nodiscard]] MinimapTint gizmoMinimapTint(const gizmo::Registry* registry, const gizmo::Source& source,
                                               bool multiplayer);

    // The debug layers of one match: which are on, the panel that switches them, their composed drawing and
    // its GL objects. It reads the world and changes nothing in it. Needs a current GL context for its whole
    // lifetime.
    class MatchGizmo {
    public:
        // The standard layers with those named in `ids` on; an id no layer has is ignored. Null, with a
        // warning in `log`, when the renderer cannot be made.
        [[nodiscard]] static std::unique_ptr<MatchGizmo> create(std::span<const std::string> ids,
                                                                core::Logger& log);

        // Composes the enabled layers for this view and draws their tile tints over the ground just drawn
        // with `heightsTexture`. Same viewport contract as render::TerrainRenderer::draw(). `world` is the
        // same one on every call.
        void drawGround(const sim::World& world, const render::TerrainCamera& camera, render::Viewport view,
                        std::uint32_t heightsTexture);

        // Draws the lines and marks composed by the frame's drawGround() over what was drawn since.
        void drawTop(const render::TerrainCamera& camera, render::Viewport view,
                     std::uint32_t heightsTexture) const;

        // Feeds the panel this frame's mouse and switches the layers clicked. The panel sits in the top right
        // corner of a window `logicalWidth` UI pixels wide at the UI scale `scale` (percent). `uiCaptured`:
        // the match's own UI, which is drawn over the panel, has the mouse. True when the panel has it, so
        // the map must not see it. `assets` and `texts` are read on the first call; the fonts of `assets`
        // must outlive this.
        [[nodiscard]] bool updatePanel(const platform::Input& input, const ui::UiAssets& assets,
                                       const data::LocalizedTexts& texts, int logicalWidth, int scale,
                                       bool uiCaptured);

        [[nodiscard]] const gizmo::Registry& registry() const noexcept { return m_registry; }

        // The panel's widgets, to draw under the match's UI; null before the first updatePanel().
        [[nodiscard]] const ui::UiTree* panelTree() const noexcept { return m_tree ? &*m_tree : nullptr; }

    private:
        MatchGizmo(gizmo::Registry registry, render::MapDrawRenderer renderer) noexcept;

        gizmo::Registry m_registry;
        render::MapDrawRenderer m_renderer;
        render::MapDrawList m_list;
        // What the uploaded list was composed from.
        bool m_composed = false;
        std::uint32_t m_revision = 0;
        std::uint64_t m_tick = 0;
        int m_zoomBand = 0;
        render::TileRect m_rect;
        std::optional<ui::UiTree> m_tree;
        ui::ControlId m_anchor = ui::kNoControl; // moved to keep the panel at the right edge
        std::optional<gizmo::TogglePanel> m_panel;
    };

}
