#include "match_gizmo.hpp"

#include <algorithm>
#include <utility>

namespace kr::game {

    namespace {

        // Tiles composed beyond the view on each side, so that a scroll does not recompose on every frame.
        constexpr std::int32_t kPadTiles = 8;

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
        return [registry, source](sim::TilePos tile) {
            return gizmo::composeMinimapTile(*registry, source, tile);
        };
    }

    std::unique_ptr<MatchGizmo> MatchGizmo::create(std::span<const std::string> ids, core::Logger& log) {
        render::MapDrawRendererCreateResult created = render::MapDrawRenderer::create();
        if (!created.ok()) {
            log.log(core::LogLevel::Warning, "no debug layers: {}", created.error);
            return nullptr;
        }
        gizmo::Registry registry = gizmo::makeStandardRegistry();
        for (const std::string& id : ids) {
            registry.setEnabled(id, true);
        }
        return std::unique_ptr<MatchGizmo>(new MatchGizmo(std::move(registry), std::move(*created.renderer)));
    }

    MatchGizmo::MatchGizmo(gizmo::Registry registry, render::MapDrawRenderer renderer) noexcept
        : m_registry(std::move(registry)), m_renderer(std::move(renderer)) {
    }

    void MatchGizmo::drawGround(const sim::World& world, const render::TerrainCamera& camera,
                                render::Viewport view, std::uint32_t heightsTexture) {
        const std::int32_t width = world.terrain().width();
        const std::int32_t height = world.terrain().height();
        const render::TileRect visible = render::visibleTiles(camera, view, width, height);
        const bool covered = visible.x0 >= m_rect.x0 && visible.y0 >= m_rect.y0 && visible.x1 <= m_rect.x1 &&
                             visible.y1 <= m_rect.y1;
        const int zoom = gizmo::zoomBand(camera.pixelsPerTile);
        // The map changes only in a tick, so between ticks the list holds while it covers the view.
        if (!m_composed || !covered || m_revision != m_registry.revision() || m_tick != world.tickCount() ||
            m_zoomBand != zoom) {
            m_zoomBand = zoom;
            m_composed = true;
            m_revision = m_registry.revision();
            m_tick = world.tickCount();
            m_rect = {std::max(visible.x0 - kPadTiles, 0), std::max(visible.y0 - kPadTiles, 0),
                      std::min(visible.x1 + kPadTiles, width), std::min(visible.y1 + kPadTiles, height)};
            gizmo::compose(m_registry, {&world.terrain(), &world.passability(), &world}, m_rect,
                           camera.pixelsPerTile, m_list);
            m_renderer.upload(m_list);
        }
        m_renderer.drawGround(camera, view, heightsTexture);
    }

    void MatchGizmo::drawTop(const render::TerrainCamera& camera, render::Viewport view,
                             std::uint32_t heightsTexture) const {
        m_renderer.drawTop(camera, view, heightsTexture);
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
