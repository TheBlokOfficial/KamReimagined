#include "match_gizmo.hpp"

#include <utility>

namespace kr::game {

    namespace {

        // In UI pixels. The top right corner is free: the message, log and chat windows end at x 824 and the
        // smallest window is 1024 wide.
        constexpr int kPanelBoxWidth = 170;
        constexpr int kPanelMargin = 8;

    }

    MinimapTint gizmoMinimapTint(const gizmo::Registry* registry, const gizmo::Source& source,
                                 bool multiplayer) {
        if (registry == nullptr || multiplayer) {
            return {};
        }
        return [registry, derived = gizmo::withMainWalkArea(source)](sim::TilePos tile) {
            return gizmo::composeMinimapTile(*registry, derived, tile);
        };
    }

    std::unique_ptr<MatchGizmo> MatchGizmo::create(std::span<const std::string> ids, core::Logger& log) {
        std::optional<GizmoDrawing> drawing = GizmoDrawing::create(log);
        if (!drawing) {
            return nullptr;
        }
        gizmo::Registry registry = gizmo::makeStandardRegistry();
        for (const std::string& id : ids) {
            registry.setEnabled(id, true);
        }
        return std::unique_ptr<MatchGizmo>(new MatchGizmo(std::move(registry), std::move(*drawing)));
    }

    MatchGizmo::MatchGizmo(gizmo::Registry registry, GizmoDrawing drawing) noexcept
        : m_registry(std::move(registry)), m_drawing(std::move(drawing)) {
    }

    void MatchGizmo::drawGround(const sim::World& world, const render::TerrainCamera& camera,
                                render::Viewport view, std::uint32_t heightsTexture) {
        // The map changes only in a tick.
        m_drawing.drawGround(m_registry, {&world.terrain(), &world.passability(), &world}, world.tickCount(),
                             camera, view, heightsTexture);
    }

    void MatchGizmo::drawTop(const render::TerrainCamera& camera, render::Viewport view,
                             std::uint32_t heightsTexture) const {
        m_drawing.drawTop(camera, view, heightsTexture);
    }

    bool MatchGizmo::updatePanel(const platform::Input& input, const ui::UiAssets& assets,
                                 const data::LocalizedTexts& texts, int logicalWidth, int scale,
                                 bool uiCaptured) {
        if (!m_tree) {
            m_tree.emplace(assets);
            m_anchor = m_tree->addPanel({});
            // A match has its whole world, so the source meets every need drawGround() can fill.
            m_panel.emplace(*m_tree, m_anchor, ui::Box{0, 0, kPanelBoxWidth, 0}, m_registry,
                            static_cast<gizmo::Needs>(gizmo::kNeedsTerrain | gizmo::kNeedsPassability |
                                                      gizmo::kNeedsWorld),
                            texts);
        }
        m_tree->control(m_anchor).box = {logicalWidth - kPanelBoxWidth - kPanelMargin, kPanelMargin, 0, 0};
        m_tree->setPointerScale(scale);
        // A press that began on the panel is followed to its release wherever the pointer goes.
        if (uiCaptured && m_tree->pressed() == ui::kNoControl) {
            return false;
        }
        const ui::UiUpdate update = m_tree->update(input);
        m_panel->handle(update, m_registry);
        return update.captured;
    }

}
