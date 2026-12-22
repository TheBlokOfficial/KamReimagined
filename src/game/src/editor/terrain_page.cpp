#include "terrain_page.hpp"

#include <kr/game/panel_layout.hpp>
#include <kr/mapdoc/brush.hpp>

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace kr::game {

    namespace {

        constexpr mapdoc::BrushArea kBrushArea{.shape = mapdoc::Shape::Circle, .radius = 2};
        constexpr std::uint8_t kTreeDensityPercent = 50;
        constexpr std::uint32_t kTitleText = 368; // "Terrain editing"
        constexpr std::uint32_t kTreesText = 1347;
        constexpr std::int32_t kTreesSprite = 666;
        constexpr int kFirstRowY = ui::kSidePageTop + ui::kSidePageTitleHeight + ui::kSidePageGap;

    }

    void TreeTool::press(EditorSession&, sim::TilePos, platform::MouseButton button) {
        m_erase = button == platform::MouseButton::Right;
        m_lastSample.reset();
        ++m_strokeSeed;
    }

    void TreeTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) {
        const sim::TilePos from = m_lastSample.value_or(tile);
        const mapdoc::Brush brush =
            m_erase ? mapdoc::Brush{mapdoc::ObjectBrush{}}
                    : mapdoc::Brush{
                          mapdoc::TreeBrush{.densityPercent = kTreeDensityPercent, .seed = m_strokeSeed}};
        // Every tile on the line from the last sample, so a fast drag leaves no gaps.
        const std::int32_t steps = std::max(std::abs(tile.x - from.x), std::abs(tile.y - from.y));
        for (std::int32_t step = std::min(steps, 1); step <= steps; ++step) {
            const sim::TilePos centre{from.x + (tile.x - from.x) * step / std::max(steps, 1),
                                      from.y + (tile.y - from.y) * step / std::max(steps, 1)};
            mapdoc::paint(session.document.openStroke(), session.display.world(), brush, kBrushArea, centre,
                          elapsedMs, m_erase);
        }
        m_lastSample = tile;
    }

    void TreeTool::drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                              const render::TerrainCamera& camera, render::Viewport view,
                              sim::TilePos tile) const {
        const std::vector<sim::TilePos> tiles =
            mapdoc::brushTiles(session.display.world().terrainView(), kBrushArea, tile);
        terrain.drawTileOutlines(camera, view, tiles, {1.0F, 1.0F, 1.0F, 1.0F});
    }

    TerrainPage::TerrainPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        const data::LocalizedTexts& texts = context.ui.texts();
        tree.addLabel({0, ui::kSidePageTop, ui::kSidePageWidth, ui::kSidePageTitleHeight},
                      texts.text(kTitleText), ui::FontId::Outline, root(), ui::TextAlign::Center);
        const ui::Box button{0, kFirstRowY, kTabWidth, kTabHeight}; // the size of the tabs below the strip
        m_treesButton = tree.addButton(button, tree.gui(kTreesSprite), root());
        tree.control(m_treesButton).hint = texts.text(kTreesText);
        m_treesFrame = addSelectionFrame(tree, button, root());
    }

    void TerrainPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.control == m_treesButton && click.button == platform::MouseButton::Left) {
                m_treesChosen = true;
            }
        }
    }

    void TerrainPage::refresh(ui::UiTree& tree, const EditorSession&) {
        tree.control(m_treesButton).down = m_treesChosen;
        tree.control(m_treesFrame).visible = m_treesChosen;
    }

    bool TerrainPage::escape() {
        const bool had = m_treesChosen;
        m_treesChosen = false;
        return had;
    }

}
