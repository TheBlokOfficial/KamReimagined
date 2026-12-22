#include "terrain_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace kr::game {

    namespace {

        constexpr mapdoc::BrushArea kTreeArea{.shape = mapdoc::Shape::Circle, .radius = 2};
        constexpr std::uint8_t kTreeDensityPercent = 50;

        constexpr std::uint32_t kTitleText = 368; // "Terrain editing"
        constexpr std::uint32_t kBrushText = 369; // "Brushes"
        constexpr std::uint32_t kSizeText = 376;  // "Slide to change brush size"
        constexpr std::uint32_t kCircleText = 381;
        constexpr std::uint32_t kSquareText = 382;
        constexpr std::uint32_t kTreesText = 1347;
        constexpr std::int32_t kBrushSprite = 383;
        constexpr std::int32_t kTreesSprite = 666;
        constexpr std::int32_t kCircleSprite = 592;
        constexpr std::int32_t kSquareSprite = 593;

        // From the page's top: the title, the tools, the size with the shape, the swatches, the chosen name.
        constexpr int kToolY = ui::kSidePageTop + ui::kSidePageTitleHeight + ui::kSidePageGap;
        constexpr int kSizeY = kToolY + ui::kSidePageIconSize + ui::kSidePageGap;
        constexpr int kShapeSize = 24;
        constexpr int kShapeGap = 2;
        constexpr int kSliderHeight = 20;
        constexpr int kSwatchY = kSizeY + kShapeSize + ui::kSidePageGap;
        constexpr int kSwatchSize = ui::kSidePageIconSize; // a tile of the ground, pixel for pixel
        constexpr int kSwatchColumns = 5;
        constexpr int kSwatchStepX = 35;
        constexpr int kSwatchStepY = 34;
        constexpr int kSwatchRows = 6;
        constexpr int kSwatchX = (ui::kSidePageWidth - (kSwatchColumns - 1) * kSwatchStepX - kSwatchSize) / 2;
        constexpr int kNameY = ui::kSidePageHeight - ui::kSidePageLabelHeight;
        static_assert(kSwatchY + (kSwatchRows - 1) * kSwatchStepY + kSwatchSize <= kNameY);

        using Kind = sim::TerrainKind;
        // The kinds offered, a family to a row and `Custom` ending a row early. Ores and coal are deposits,
        // not ground to paint.
        constexpr std::array<std::array<Kind, kSwatchColumns>, kSwatchRows> kPalette{{
            {Kind::Grass, Kind::Moss, Kind::PaleGrass},
            {Kind::CoastSand, Kind::Sand, Kind::GrassSand1, Kind::GrassSand2, Kind::GrassSand3},
            {Kind::GrassDirt, Kind::Dirt, Kind::Gravel, Kind::CobbleStone},
            {Kind::Water, Kind::FastWater, Kind::GrassyWater, Kind::Swamp},
            {Kind::SnowOnGrass, Kind::SnowOnDirt, Kind::Snow, Kind::DeepSnow, Kind::Ice},
            {Kind::Stone, Kind::Abyss, Kind::Lava},
        }};

        bool isOffered(Kind kind) noexcept {
            return kind != Kind::Custom && std::ranges::any_of(kPalette, [kind](const auto& row) {
                       return std::ranges::find(row, kind) != row.end();
                   });
        }

        // Every point on the line from `last` to `to`, without `last` itself, so a fast drag leaves no gaps;
        // without a `last`, `to` alone.
        template <class Sample>
        void forEachOnLine(std::optional<sim::TilePos> last, sim::TilePos to, Sample sample) {
            const sim::TilePos from = last.value_or(to);
            const std::int32_t steps = std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
            for (std::int32_t step = std::min(steps, 1); step <= steps; ++step) {
                sample(sim::TilePos{from.x + (to.x - from.x) * step / std::max(steps, 1),
                                    from.y + (to.y - from.y) * step / std::max(steps, 1)});
            }
        }

        constexpr std::array<float, 4> kOutline{1.0F, 1.0F, 1.0F, 1.0F};

    }

    sim::TilePos KindTool::centreOf(const EditorSession& session, sim::TilePos tile) const noexcept {
        return m_area.radius == 0 ? session.vertex : tile;
    }

    void KindTool::setRadius(std::int32_t radius) noexcept {
        m_area.radius = std::clamp(radius, 0, mapdoc::kMaxBrushRadius);
    }

    void KindTool::press(EditorSession& session, sim::TilePos, platform::MouseButton button) {
        m_erase = button == platform::MouseButton::Right;
        m_painting = m_erase || !m_picking;
        m_lastSample.reset();
        if (!m_painting) {
            const sim::TerrainView terrain = session.display.world().terrainView();
            const auto kind =
                static_cast<Kind>(terrain.kinds[terrain.vertexIndex(session.vertex.x, session.vertex.y)]);
            if (isOffered(kind)) {
                m_kind = kind;
            }
        }
    }

    void KindTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) {
        if (!m_painting) {
            return;
        }
        const sim::TilePos to = centreOf(session, tile);
        const mapdoc::Brush brush{mapdoc::KindBrush{.kind = m_kind}};
        forEachOnLine(m_lastSample, to, [&](sim::TilePos centre) {
            mapdoc::paint(session.document.openStroke(), session.display.world(), brush, m_area, centre,
                          elapsedMs, m_erase);
        });
        m_lastSample = to;
    }

    void KindTool::drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                              const render::TerrainCamera& camera, render::Viewport view,
                              sim::TilePos tile) const {
        std::vector<sim::TilePos> tiles;
        if (m_area.radius == 0) {
            // A single vertex shows on the four tiles that share it.
            const sim::TilePos at = session.vertex;
            tiles = {{at.x - 1, at.y - 1}, {at.x, at.y - 1}, {at.x - 1, at.y}, {at.x, at.y}};
        } else {
            // The corners of these tiles are the vertices painted.
            tiles = mapdoc::brushTiles(session.display.world().terrainView(), m_area, tile);
        }
        terrain.drawTileOutlines(camera, view, tiles, kOutline);
    }

    void TreeTool::press(EditorSession&, sim::TilePos, platform::MouseButton button) {
        m_erase = button == platform::MouseButton::Right;
        m_lastSample.reset();
        ++m_strokeSeed;
    }

    void TreeTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) {
        const mapdoc::Brush brush =
            m_erase ? mapdoc::Brush{mapdoc::ObjectBrush{}}
                    : mapdoc::Brush{
                          mapdoc::TreeBrush{.densityPercent = kTreeDensityPercent, .seed = m_strokeSeed}};
        forEachOnLine(m_lastSample, tile, [&](sim::TilePos centre) {
            mapdoc::paint(session.document.openStroke(), session.display.world(), brush, kTreeArea, centre,
                          elapsedMs, m_erase);
        });
        m_lastSample = tile;
    }

    void TreeTool::drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                              const render::TerrainCamera& camera, render::Viewport view,
                              sim::TilePos tile) const {
        const std::vector<sim::TilePos> tiles =
            mapdoc::brushTiles(session.display.world().terrainView(), kTreeArea, tile);
        terrain.drawTileOutlines(camera, view, tiles, kOutline);
    }

    TerrainPage::TerrainPage(ui::UiTree& tree, const EditorContext& context) : EditorPage(tree) {
        const data::LocalizedTexts& texts = context.ui.texts();
        tree.addLabel({0, ui::kSidePageTop, ui::kSidePageWidth, ui::kSidePageTitleHeight},
                      texts.text(kTitleText), ui::FontId::Outline, root(), ui::TextAlign::Center);

        constexpr int kToolsX = (ui::kSidePageWidth - ui::kSidePageIconStepX - ui::kSidePageIconSize) / 2;
        const auto addTool = [&](int index, std::int32_t sprite, std::uint32_t hint, ui::ControlId& button,
                                 ui::ControlId& frame) {
            const ui::Box box{kToolsX + index * ui::kSidePageIconStepX, kToolY, ui::kSidePageIconSize,
                              ui::kSidePageIconSize};
            button = tree.addButton(box, tree.gui(sprite), root());
            tree.control(button).hint = texts.text(hint);
            frame = addSelectionFrame(tree, box, root());
        };
        addTool(0, kBrushSprite, kBrushText, m_kindButton, m_kindFrame);
        addTool(1, kTreesSprite, kTreesText, m_treesButton, m_treesFrame);

        m_kindControls = tree.addPanel({0, 0, ui::kSidePageWidth, ui::kSidePageHeight}, root());
        constexpr int kSquareX = ui::kSidePageWidth - kShapeSize;
        constexpr int kCircleX = kSquareX - kShapeGap - kShapeSize;
        m_size = tree.addTrackBar(
            {0, kSizeY + (kShapeSize - kSliderHeight) / 2, kCircleX - ui::kSidePageGap, kSliderHeight},
            mapdoc::kMaxBrushRadius, m_kindControls);
        tree.control(m_size).hint = texts.text(kSizeText);
        const auto addShape = [&](int x, std::int32_t sprite, std::uint32_t hint) {
            const ui::ControlId button =
                tree.addFlatButton({x, kSizeY, kShapeSize, kShapeSize}, tree.gui(sprite), m_kindControls);
            tree.control(button).hint = texts.text(hint);
            return button;
        };
        m_circle = addShape(kCircleX, kCircleSprite, kCircleText);
        m_square = addShape(kSquareX, kSquareSprite, kSquareText);

        for (int row = 0; row < kSwatchRows; ++row) {
            for (int column = 0; column < kSwatchColumns; ++column) {
                const Kind kind = kPalette[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)];
                if (kind == Kind::Custom) {
                    break;
                }
                const auto number = static_cast<std::uint32_t>(kind);
                Swatch swatch{.kind = kind,
                              .box = {kSwatchX + column * kSwatchStepX, kSwatchY + row * kSwatchStepY,
                                      kSwatchSize, kSwatchSize},
                              .name = texts.text(data::kTextEditorKindBase + number)};
                swatch.button = tree.addFlatButton(swatch.box, tree.picture(number), m_kindControls);
                tree.control(swatch.button).hint = swatch.name;
                m_swatches.push_back(std::move(swatch));
            }
        }
        m_swatchFrame = addSelectionFrame(tree, {}, m_kindControls);
        m_kindName = tree.addLabel({0, kNameY, ui::kSidePageWidth, ui::kSidePageLabelHeight}, {},
                                   ui::FontId::Grey, m_kindControls, ui::TextAlign::Center);
    }

    MapTool* TerrainPage::tool() noexcept {
        switch (m_chosen) {
        case Tool::Kind:
            return &m_kinds;
        case Tool::Trees:
            return &m_trees;
        case Tool::None:
            break;
        }
        return nullptr;
    }

    void TerrainPage::handle(const ui::UiUpdate& update, const platform::Input& input, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_kindButton) {
                m_chosen = Tool::Kind;
            } else if (click.control == m_treesButton) {
                m_chosen = Tool::Trees;
            } else if (click.control == m_circle) {
                m_kinds.setShape(mapdoc::Shape::Circle);
            } else if (click.control == m_square) {
                m_kinds.setShape(mapdoc::Shape::Square);
            } else {
                const auto swatch = std::ranges::find(m_swatches, click.control, &Swatch::button);
                if (swatch != m_swatches.end()) {
                    m_kinds.setKind(swatch->kind);
                }
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_size) {
                m_kinds.setRadius(change.value);
            }
        }
        m_kinds.setPicking(input.isDown(platform::Key::Alt));
        // Over the map only: the wheel over the panel or a box over the map is theirs.
        if (m_chosen == Tool::Kind && !update.captured && input.isDown(platform::Key::Ctrl)) {
            m_wheel += input.scroll().y;
            const float steps = std::trunc(m_wheel);
            m_wheel -= steps;
            m_kinds.setRadius(m_kinds.area().radius + static_cast<std::int32_t>(steps));
        } else {
            m_wheel = 0.0F;
        }
    }

    void TerrainPage::refresh(ui::UiTree& tree, const EditorSession&) {
        const auto choose = [&tree](ui::ControlId button, ui::ControlId frame, bool chosen) {
            tree.control(button).down = chosen;
            tree.control(frame).visible = chosen;
        };
        choose(m_kindButton, m_kindFrame, m_chosen == Tool::Kind);
        choose(m_treesButton, m_treesFrame, m_chosen == Tool::Trees);
        tree.control(m_kindControls).visible = m_chosen == Tool::Kind;

        const mapdoc::BrushArea area = m_kinds.area();
        tree.control(m_size).value = area.radius;
        tree.control(m_circle).down = area.shape == mapdoc::Shape::Circle;
        tree.control(m_square).down = area.shape == mapdoc::Shape::Square;
        const auto chosen = std::ranges::find(m_swatches, m_kinds.kind(), &Swatch::kind);
        if (chosen != m_swatches.end()) {
            // Around the picture, not over its edge.
            const ui::Box box = chosen->box;
            tree.control(m_swatchFrame).box = {box.x - 2, box.y - 2, box.width + 4, box.height + 4};
            tree.control(m_kindName).text = chosen->name;
        }
    }

    bool TerrainPage::escape() {
        const bool had = m_chosen != Tool::None;
        m_chosen = Tool::None;
        return had;
    }

}
