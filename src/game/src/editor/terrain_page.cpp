#include "terrain_page.hpp"

#include "player_selector.hpp"
#include "tile_line.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <string>
#include <vector>

namespace kr::game {

    namespace {

        // An odd size, so it is centred on the tile under the pointer.
        constexpr mapdoc::BrushArea kTreeArea{.shape = mapdoc::Shape::Circle, .size = 5};
        constexpr std::uint8_t kTreeDensityPercent = 50;

        constexpr std::uint32_t kTitleText = 368; // "Terrain editing", with no tool in hand
        constexpr std::uint32_t kSizeText = 376;  // "Slide to change brush size"
        constexpr std::uint32_t kCircleText = 381;
        constexpr std::uint32_t kSquareText = 382;
        constexpr std::uint32_t kSlopeText = 378;      // "Slide to change elevation slope: 1 = plateau ..."
        constexpr std::uint32_t kSpeedText = 379;      // "Speed"
        constexpr std::uint32_t kRaiseLowerText = 385; // "Elevate (left click) / Lower (right click)"
        constexpr std::uint32_t kRoughenText = 386;    // "Unequalize (left click) / Flatten (right click)"

        // The sub-tabs, in Tool's order: their pictures, names and titles.
        constexpr int kTwoTitleLines = 40;
        constexpr int kToolCount = 3;
        // GUI.rxx sprites: the brushes, the elevation and a tree for the objects.
        constexpr std::array<std::int32_t, kToolCount> kToolSprites{383, 388, 385};
        constexpr std::int32_t kCircleSprite = 592;
        constexpr std::int32_t kSquareSprite = 593;
        constexpr std::array<std::uint32_t, kToolCount> kToolHints{
            data::kTextEditorToolGround, data::kTextEditorHeight, data::kTextEditorToolObjects};
        constexpr std::array<std::uint32_t, kToolCount> kToolTitles{
            data::kTextEditorTitleGround, data::kTextEditorTitleHeight, data::kTextEditorTitleObjects};
        // From the content's top: the brush size with the shape, then the swatches.
        constexpr int kSliderHeight = 40; // with its caption
        // The shape's fields are as large as the player squares, at the right and level with the bar's foot;
        // the size bar takes the rest of the row.
        constexpr int kShapeSize = PlayerSelector::kSquareSize;
        constexpr int kShapeY = kSliderHeight - kShapeSize;
        constexpr int kSquareX = ui::kSidePageWidth - kShapeSize;
        constexpr int kCircleX = kSquareX - kShapeSize - 2;
        constexpr int kSliderWidth = kCircleX - ui::kSidePageGap;
        // The ground page: the ore's slope under the brush, the swatches edge to edge, then a row for each
        // checkbox.
        constexpr int kKindSlopeY = kSliderHeight;
        constexpr int kSwatchY = kKindSlopeY + kSliderHeight + ui::kSidePageGap;
        // The ground's tile, shrunk into one pixel of the button's bevel.
        constexpr int kSwatchSize = 30;
        constexpr int kSwatchColumns = 6;
        constexpr int kSwatchRows = 5;
        constexpr int kCheckHeight = 20;
        constexpr int kChecksY = kSwatchY + kSwatchRows * kSwatchSize + 4;
        // The first row is kept for another checkbox of the page.
        constexpr int kVariantsY = kChecksY + kCheckHeight;
        constexpr int kRandomTurnY = kChecksY + 2 * kCheckHeight;
        constexpr int kMaskY = kChecksY + 3 * kCheckHeight;
        // The height tool's controls under the brush; the radio rows are in HeightMode's order, Raise and
        // Lower sharing the first.
        constexpr int kSlopeY = 46;
        constexpr int kSpeedY = 92;
        constexpr int kModesY = 142;
        constexpr int kModesHeight = 80;
        constexpr int kLevelY = 228;
        constexpr std::array<mapdoc::HeightMode, 4> kModes{
            mapdoc::HeightMode::Raise, mapdoc::HeightMode::Flatten, mapdoc::HeightMode::Smooth,
            mapdoc::HeightMode::Constant};
        constexpr std::int32_t kSpeedWheelStep = 5; // height units a second for a notch with Shift

        using Kind = sim::TerrainKind;
        // The kinds offered, in the order of their swatches, a family after another. The last three are
        // what lies in the ground to be mined besides stone.
        constexpr std::array kPalette{
            Kind::Grass,      Kind::Moss,        Kind::PaleGrass,  Kind::CoastSand, Kind::Sand,
            Kind::GrassSand1, Kind::GrassSand2,  Kind::GrassSand3, Kind::GrassDirt, Kind::Dirt,
            Kind::Gravel,     Kind::CobbleStone, Kind::Water,      Kind::FastWater, Kind::GrassyWater,
            Kind::Swamp,      Kind::SnowOnGrass, Kind::SnowOnDirt, Kind::Snow,      Kind::DeepSnow,
            Kind::Ice,        Kind::Stone,       Kind::Abyss,      Kind::Lava,      Kind::Coal,
            Kind::Iron,       Kind::Gold};
        static_assert(kPalette.size() <= kSwatchColumns * kSwatchRows);

        bool isOffered(Kind kind) noexcept {
            return std::ranges::find(kPalette, kind) != kPalette.end();
        }

        constexpr render::Rgba8 kOutline{255, 255, 255, 255};
        constexpr std::int32_t kPoint = render::kMapPointsPerTile;
        constexpr std::int32_t kHalfTile = kPoint / 2;
        constexpr std::uint16_t kDotSize = kPoint / 10;
        constexpr int kCircleSegments = 64;

        render::MapPoint tileCentre(sim::TilePos tile) {
            return {tile.x * kPoint + kHalfTile, tile.y * kPoint + kHalfTile};
        }

        render::MapPoint vertexPoint(sim::TilePos vertex) {
            return {vertex.x * kPoint, vertex.y * kPoint};
        }

        // The brush's whole shape as one line over the ground: a circle of radius `half` or a square of side
        // 2 * `half`, in map points. Where it reaches past the map it runs along the map's edge.
        void addBrushOutline(render::MapDrawList& out, const sim::TerrainView& terrain, mapdoc::Shape shape,
                             render::MapPoint centre, std::int32_t half) {
            const auto onMap = [&](std::int32_t x, std::int32_t y) {
                return render::MapPoint{std::clamp(centre.x + x, 0, terrain.width * kPoint),
                                        std::clamp(centre.y + y, 0, terrain.height * kPoint)};
            };
            std::vector<render::MapPoint> corners;
            if (shape == mapdoc::Shape::Square) {
                corners = {onMap(-half, -half), onMap(half, -half), onMap(half, half), onMap(-half, half)};
            } else {
                for (int i = 0; i < kCircleSegments; ++i) {
                    const double angle = 2.0 * std::numbers::pi * i / kCircleSegments;
                    corners.push_back(onMap(static_cast<std::int32_t>(std::lround(half * std::cos(angle))),
                                            static_cast<std::int32_t>(std::lround(half * std::sin(angle)))));
                }
            }
            render::MapPoint from = corners.back();
            for (const render::MapPoint to : corners) {
                out.lines.push_back({from, to, kOutline});
                from = to;
            }
        }

    }

    sim::TilePos KindTool::centreOf(const EditorSession& session, sim::TilePos tile) const noexcept {
        return onVertex() ? session.vertex : tile;
    }

    void KindTool::press(EditorSession& session, sim::TilePos, platform::MouseButton) {
        m_painting = !m_picking && m_kind.has_value();
        m_mask = maskHere(session);
        m_lastSample.reset();
        if (m_picking) {
            const sim::TerrainView terrain = session.display.world().terrainView();
            const auto kind =
                static_cast<Kind>(terrain.kinds[terrain.vertexIndex(session.vertex.x, session.vertex.y)]);
            if (isOffered(kind)) {
                m_kind = kind;
            }
        }
    }

    void KindTool::drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) {
        // The kind may be let go of in the middle of a stroke.
        if (!m_painting || !m_kind) {
            return;
        }
        const sim::TilePos to = centreOf(session, tile);
        const mapdoc::Brush brush{mapdoc::KindBrush{
            .kind = *m_kind, .amount = amount(*m_kind), .slope = m_slope, .mask = m_mask, .style = style()}};
        // The wheel may resize the brush mid-stroke; a line cannot run from a tile to a vertex.
        if (m_lastOnVertex != onVertex()) {
            m_lastSample.reset();
            m_lastOnVertex = onVertex();
        }
        forEachOnLine(m_lastSample, to, [&](sim::TilePos centre) {
            mapdoc::paint(session.document.openStroke(), session.display.world(), brush, m_area, centre,
                          elapsedMs, false);
        });
        m_lastSample = to;
    }

    std::optional<PaintAim> KindTool::paintAim(const EditorSession& session, sim::TilePos tile) const {
        if (m_picking || !m_kind) {
            return std::nullopt;
        }
        return PaintAim{.kind = *m_kind,
                        .amount = amount(*m_kind),
                        .slope = m_slope,
                        .mask = maskHere(session),
                        .style = style(),
                        .shape = m_area.shape,
                        .size = m_area.size,
                        .centre = centreOf(session, tile)};
    }

    std::optional<sim::TerrainKind> KindTool::maskHere(const EditorSession& session) const {
        if (!m_masked) {
            return std::nullopt;
        }
        const sim::TerrainView terrain = session.display.world().terrainView();
        return static_cast<Kind>(terrain.kinds[terrain.vertexIndex(session.vertex.x, session.vertex.y)]);
    }

    bool KindTool::randomTurn(sim::TerrainKind kind) const noexcept {
        return (m_fixedTurns >> static_cast<unsigned>(kind) & 1U) == 0;
    }

    void KindTool::setRandomTurn(sim::TerrainKind kind, bool random) noexcept {
        const std::uint32_t bit = 1U << static_cast<unsigned>(kind);
        m_fixedTurns = random ? m_fixedTurns & ~bit : m_fixedTurns | bit;
    }

    std::uint8_t KindTool::style() const noexcept {
        return data::makeTileStyle(randomTurn(*m_kind) ? std::nullopt : std::optional(m_turn), m_variants);
    }

    void KindTool::setSlope(std::int32_t slope) noexcept {
        m_slope = static_cast<std::uint8_t>(std::clamp<std::int32_t>(slope, 0, mapdoc::kMaxDepositSlope));
    }

    std::uint8_t KindTool::amount(sim::TerrainKind kind) const noexcept {
        const auto ore = std::ranges::find(kOreKinds, kind);
        return ore == kOreKinds.end() ? mapdoc::kMaxDepositAmount
                                      : m_amounts[static_cast<std::size_t>(ore - kOreKinds.begin())];
    }

    void KindTool::stepAmount(sim::TerrainKind kind, int steps) noexcept {
        const auto ore = std::ranges::find(kOreKinds, kind);
        if (ore == kOreKinds.end()) {
            return;
        }
        std::uint8_t& amount = m_amounts[static_cast<std::size_t>(ore - kOreKinds.begin())];
        constexpr int count = mapdoc::kMaxDepositAmount - mapdoc::kMinDepositAmount + 1;
        const int from = amount - mapdoc::kMinDepositAmount;
        amount =
            static_cast<std::uint8_t>(mapdoc::kMinDepositAmount + ((from + steps) % count + count) % count);
    }

    void HeightTool::setSlope(std::int32_t slope) noexcept {
        m_brush.slope = std::clamp(slope, mapdoc::kMinHeightSlope, mapdoc::kMaxHeightSlope);
    }

    void HeightTool::setSpeed(std::int32_t unitsPerSecond) noexcept {
        m_brush.unitsPerSecond = std::clamp(unitsPerSecond, mapdoc::kMinHeightSpeed, mapdoc::kMaxHeightSpeed);
    }

    void HeightTool::setLevel(std::int32_t level) noexcept {
        m_brush.level =
            static_cast<std::uint8_t>(std::clamp<std::int32_t>(level, 0, sim::Terrain::kMaxHeight));
    }

    void HeightTool::press(EditorSession& session, sim::TilePos, platform::MouseButton button) {
        m_erase = button == platform::MouseButton::Right;
        m_painting = m_erase || !m_picking;
        m_held = true;
        m_brush.seed = ++m_strokeSeed;
        if (!m_painting) {
            const sim::TerrainView terrain = session.display.world().terrainView();
            setLevel(terrain.heights[terrain.vertexIndex(session.vertex.x, session.vertex.y)]);
        }
    }

    void HeightTool::drag(EditorSession& session, sim::TilePos, std::int32_t elapsedMs) {
        if (m_painting) {
            mapdoc::paint(session.document.openStroke(), session.display.world(), mapdoc::Brush{m_brush},
                          m_area, session.vertex, elapsedMs, erasing());
        }
    }

    void HeightTool::drawCursor(const EditorSession& session, render::TerrainRenderer&,
                                const render::TerrainCamera&, render::Viewport, sim::TilePos,
                                render::MapDrawList& overlay) const {
        // A square's corners are its outermost vertices; a circle needs half a tile more to go round its
        // vertices. A single vertex gets half a tile either way.
        std::int32_t half = m_area.radius * kPoint;
        if (m_area.shape == mapdoc::Shape::Circle || m_area.radius == 0) {
            half += kHalfTile;
        }
        addBrushOutline(overlay, session.display.world().terrainView(), m_area.shape,
                        vertexPoint(session.vertex), half);
        // A dot on each vertex the brush changes, fainter where it changes less. Which button comes next
        // is unknown until it is down.
        for (const mapdoc::HeightDab& dab : mapdoc::heightBrushDabs(
                 session.document.data().map.terrain, m_brush, m_area, session.vertex, m_held && erasing())) {
            const auto alpha = static_cast<std::uint8_t>(std::min<std::int64_t>(
                255, std::int64_t{dab.weight} * 255 * 5 / 2 / mapdoc::kFullHeightWeight));
            overlay.marks.push_back(
                {.at = vertexPoint(dab.at), .size = kDotSize, .colour = {255, 0, 0, alpha}});
        }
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

    void TreeTool::drawCursor(const EditorSession& session, render::TerrainRenderer&,
                              const render::TerrainCamera&, render::Viewport, sim::TilePos tile,
                              render::MapDrawList& overlay) const {
        addBrushOutline(overlay, session.display.world().terrainView(), kTreeArea.shape, tileCentre(tile),
                        kTreeArea.size * kHalfTile);
    }

    bool isPaletteKind(std::uint8_t number) noexcept {
        return isOffered(static_cast<Kind>(number));
    }

    void TerrainPage::preset(const EditorShow& show) noexcept {
        if (show.page && *show.page <= EditorShow::Page::Objects) {
            m_chosen = static_cast<Tool>(*show.page);
            m_inHand = true;
        }
        if (show.kind) {
            m_kinds.setKind(static_cast<Kind>(*show.kind));
        }
        if (show.size) {
            setBrushSize(*show.size);
        }
        if (show.squareBrush) {
            m_area.shape = *show.squareBrush ? mapdoc::Shape::Square : mapdoc::Shape::Circle;
        }
    }

    TerrainPage::TerrainPage(ui::UiTree& tree, const data::LocalizedTexts& texts) : EditorPage(tree) {
        m_noToolTitle = texts.text(kTitleText);
        m_amountNote = texts.text(data::kTextEditorDepositAmount);
        m_title = addTitle(tree, m_noToolTitle);
        // With no tool in hand the page is empty, so a title too long for a line may take two.
        tree.control(m_title).wrap = true;
        tree.control(m_title).box.height = kTwoTitleLines;
        for (int i = 0; i < kToolCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            m_toolButtons[index] = tree.addButton(subTabBox(i), tree.gui(kToolSprites[index]), root());
            tree.control(m_toolButtons[index]).hint = texts.text(kToolHints[index]);
            m_toolTitles[index] = texts.text(kToolTitles[index]);
        }

        m_brushControls = tree.addPanel({0, 0, ui::kSidePageWidth, kSliderHeight}, root());
        m_kindControls = tree.addPanel({0, 0, ui::kSidePageWidth, ui::kSidePageHeight}, root());
        m_size =
            tree.addTrackBar({0, 0, kSliderWidth, kSliderHeight}, mapdoc::kMaxBrushSize, m_brushControls);
        tree.control(m_size).text = texts.text(data::kTextEditorBrush);
        tree.control(m_size).hint = texts.text(kSizeText);
        const auto addShape = [&](int x, std::int32_t sprite, std::uint32_t hint) {
            const ui::ControlId button =
                tree.addFlatButton({x, kShapeY, kShapeSize, kShapeSize}, tree.gui(sprite), m_brushControls);
            tree.control(button).hint = texts.text(hint);
            return button;
        };
        m_circle = addShape(kCircleX, kCircleSprite, kCircleText);
        m_square = addShape(kSquareX, kSquareSprite, kSquareText);
        m_kindSlope = tree.addTrackBar({0, kKindSlopeY, ui::kSidePageWidth, kSliderHeight},
                                       mapdoc::kMaxDepositSlope, m_kindControls);
        tree.control(m_kindSlope).text = texts.text(data::kTextEditorSlope);
        tree.control(m_kindSlope).hint = texts.text(data::kTextEditorDepositSlopeHint);
        for (int i = 0; i < static_cast<int>(kPalette.size()); ++i) {
            const Kind kind = kPalette[static_cast<std::size_t>(i)];
            const int x = i % kSwatchColumns * kSwatchSize;
            const int y = kSwatchY + i / kSwatchColumns * kSwatchSize;
            const auto number = static_cast<std::uint32_t>(kind);
            Swatch swatch{.kind = kind};
            swatch.button =
                tree.addFlatButton({x, y, kSwatchSize, kSwatchSize}, tree.picture(number), m_kindControls);
            tree.control(swatch.button).fitIcon = true;
            tree.control(swatch.button).hint = texts.text(data::kTextEditorKindBase + number);
            if (std::ranges::find(kOreKinds, kind) != kOreKinds.end()) {
                // The amount sits in the button's lower right, over it.
                swatch.number = tree.addLabel({x, y + kSwatchSize - ui::kSidePageTitleHeight, kSwatchSize - 2,
                                               ui::kSidePageTitleHeight},
                                              {}, ui::FontId::Outline, m_kindControls, ui::TextAlign::Right);
                swatch.name = texts.text(data::kTextEditorKindBase + number);
            }
            m_swatches.push_back(swatch);
        }
        const auto addCheck = [&](int y, std::uint32_t caption, std::uint32_t hint) {
            const ui::ControlId box = tree.addCheckbox({0, y, ui::kSidePageWidth, kCheckHeight},
                                                       texts.text(caption), m_kindControls);
            tree.control(box).hint = texts.text(hint);
            return box;
        };
        m_variants = addCheck(kVariantsY, data::kTextEditorVariants, data::kTextEditorVariantsHint);
        m_randomTurn = addCheck(kRandomTurnY, data::kTextEditorRandomTurn, data::kTextEditorRandomTurnHint);
        m_mask = tree.addCheckbox({0, kMaskY, ui::kSidePageWidth, kCheckHeight},
                                  texts.text(data::kTextEditorMask), m_kindControls);
        tree.control(m_mask).hint = texts.text(data::kTextEditorMaskHint);

        m_heightControls = tree.addPanel({0, 0, ui::kSidePageWidth, ui::kSidePageHeight}, root());
        const auto addSlider = [&](int y, std::int32_t max, std::string caption) {
            const ui::ControlId bar = tree.addTrackBar({0, y, ui::kSidePageWidth, kSliderHeight},
                                                       static_cast<int>(max), m_heightControls);
            tree.control(bar).text = std::move(caption);
            return bar;
        };
        m_slope = addSlider(kSlopeY, mapdoc::kMaxHeightSlope, texts.text(data::kTextEditorSlope));
        tree.control(m_slope).hint = texts.text(kSlopeText);
        m_speed = addSlider(kSpeedY, mapdoc::kMaxHeightSpeed, texts.text(kSpeedText));
        m_modes = tree.addRadioGroup({0, kModesY, ui::kSidePageWidth, kModesHeight}, m_heightControls);
        tree.control(m_modes).wrap = true;
        tree.setRadioItems(m_modes,
                           {texts.text(data::kTextEditorRaiseLower), texts.text(data::kTextEditorFlatten),
                            texts.text(data::kTextEditorSmooth), texts.text(data::kTextEditorFixedHeight)});
        // What each button does; smoothing and the fixed height have no such line.
        tree.setRadioItemHints(m_modes, {texts.text(kRaiseLowerText), texts.text(kRoughenText)});
        m_level = addSlider(kLevelY, sim::Terrain::kMaxHeight, texts.text(data::kTextEditorLevel));
    }

    MapTool* TerrainPage::tool() noexcept {
        if (!m_inHand) {
            return nullptr;
        }
        switch (m_chosen) {
        case Tool::Kind:
            return &m_kinds;
        case Tool::Height:
            return &m_heights;
        case Tool::Object:
            return &m_trees;
        }
        return nullptr;
    }

    void TerrainPage::handle(const ui::UiUpdate& update, const platform::Input& input, EditorSession&) {
        for (const ui::UiClick& click : update.clicks) {
            const bool left = click.button == platform::MouseButton::Left;
            const auto swatch = std::ranges::find(m_swatches, click.control, &Swatch::button);
            if (swatch != m_swatches.end() && swatch->number != ui::kNoControl) {
                // The first click takes the kind; later ones step the amount it lays.
                if (swatch->kind == m_kinds.kind()) {
                    m_kinds.stepAmount(swatch->kind, left ? 1 : -1);
                } else {
                    m_kinds.setKind(swatch->kind);
                }
                continue;
            }
            if (!left) {
                continue;
            }
            const auto picked = std::ranges::find(m_toolButtons, click.control);
            if (picked != m_toolButtons.end()) {
                m_chosen = static_cast<Tool>(picked - m_toolButtons.begin());
                m_inHand = true;
            } else if (click.control == m_circle) {
                m_area.shape = mapdoc::Shape::Circle;
            } else if (click.control == m_square) {
                m_area.shape = mapdoc::Shape::Square;
            } else if (swatch != m_swatches.end()) {
                if (swatch->kind == m_kinds.kind()) {
                    m_kinds.letGo();
                } else {
                    m_kinds.setKind(swatch->kind);
                }
            }
        }
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_size) {
                setBrushSize(change.value);
            } else if (change.control == m_kindSlope) {
                m_kinds.setSlope(change.value);
            } else if (change.control == m_slope) {
                m_heights.setSlope(change.value);
            } else if (change.control == m_speed) {
                m_heights.setSpeed(change.value);
            } else if (change.control == m_level) {
                m_heights.setLevel(change.value);
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_mask) {
                m_kinds.setMasked(change.checked);
            } else if (change.control == m_variants) {
                m_kinds.setVariants(change.checked);
            } else if (change.control == m_randomTurn && m_kinds.kind()) {
                m_kinds.setRandomTurn(*m_kinds.kind(), change.checked);
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_modes && change.index >= 0) {
                m_heights.setMode(kModes[static_cast<std::size_t>(change.index)]);
            }
        }
        if (m_inHand && m_chosen == Tool::Kind && m_kinds.kind() && !m_kinds.randomTurn(*m_kinds.kind()) &&
            input.wasPressed(platform::Key::R) && !input.isDown(platform::Key::Ctrl)) {
            m_kinds.turn();
        }
        const bool picking = input.isDown(platform::Key::Alt);
        m_kinds.setPicking(picking);
        m_heights.setPicking(picking);
        // Over the map only: the wheel over the panel or a box over the map is theirs.
        const bool sized = m_chosen == Tool::Kind || m_chosen == Tool::Height;
        const bool ctrl = input.isDown(platform::Key::Ctrl);
        const bool shift = m_chosen == Tool::Height && input.isDown(platform::Key::Shift);
        if (m_inHand && sized && !update.captured && (ctrl || shift)) {
            m_wheel += input.scroll().y;
            const float steps = std::trunc(m_wheel);
            m_wheel -= steps;
            const auto notches = static_cast<std::int32_t>(steps);
            if (ctrl) {
                setBrushSize(brushSize() + notches);
            } else {
                m_heights.setSpeed(m_heights.brush().unitsPerSecond + notches * kSpeedWheelStep);
            }
        } else {
            m_wheel = 0.0F;
        }
    }

    std::int32_t TerrainPage::brushSize() const noexcept {
        return m_chosen == Tool::Height ? m_area.radius : m_area.size;
    }

    void TerrainPage::setBrushSize(std::int32_t size) noexcept {
        if (m_chosen == Tool::Height) {
            m_area.radius = std::clamp(size, 0, mapdoc::kMaxBrushRadius);
        } else {
            m_area.size = std::clamp(size, 0, mapdoc::kMaxBrushSize);
        }
    }

    void TerrainPage::refresh(ui::UiTree& tree, const EditorSession&) {
        for (std::size_t i = 0; i < m_toolButtons.size(); ++i) {
            tree.control(m_toolButtons[i]).down = m_inHand && i == static_cast<std::size_t>(m_chosen);
        }
        tree.control(m_title).text =
            m_inHand ? m_toolTitles[static_cast<std::size_t>(m_chosen)] : m_noToolTitle;
        tree.control(m_brushControls).visible =
            m_inHand && (m_chosen == Tool::Kind || m_chosen == Tool::Height);
        tree.control(m_kindControls).visible = m_inHand && m_chosen == Tool::Kind;
        tree.control(m_heightControls).visible = m_inHand && m_chosen == Tool::Height;

        tree.control(m_size).maxValue =
            m_chosen == Tool::Height ? mapdoc::kMaxBrushRadius : mapdoc::kMaxBrushSize;
        tree.control(m_size).value = brushSize();
        tree.control(m_circle).down = m_area.shape == mapdoc::Shape::Circle;
        tree.control(m_square).down = m_area.shape == mapdoc::Shape::Square;
        tree.control(m_kindSlope).value = m_kinds.slope();
        tree.control(m_mask).value = m_kinds.masked() ? 1 : 0;
        tree.control(m_variants).value = m_kinds.variants() ? 1 : 0;
        // With no kind in hand there is nothing to remember the choice for.
        tree.control(m_randomTurn).enabled = m_kinds.kind().has_value();
        tree.control(m_randomTurn).value = !m_kinds.kind() || m_kinds.randomTurn(*m_kinds.kind()) ? 1 : 0;
        const mapdoc::HeightBrush& heights = m_heights.brush();
        tree.control(m_slope).value = heights.slope;
        tree.control(m_speed).value = heights.unitsPerSecond;
        tree.setRadioSelected(m_modes,
                              static_cast<int>(std::ranges::find(kModes, heights.mode) - kModes.begin()));
        tree.control(m_level).value = heights.level;
        tree.control(m_level).enabled = heights.mode == mapdoc::HeightMode::Constant;
        for (const Swatch& swatch : m_swatches) {
            tree.control(swatch.button).down = swatch.kind == m_kinds.kind();
            if (swatch.number == ui::kNoControl) {
                continue;
            }
            const std::string amount = std::to_string(m_kinds.amount(swatch.kind));
            tree.control(swatch.number).text = amount;
            std::string note = m_amountNote;
            // The amount comes first in every language, then the largest one.
            for (const std::string& value : {amount, std::to_string(mapdoc::kMaxDepositAmount)}) {
                if (const std::size_t at = note.find("%d"); at != std::string::npos) {
                    note.replace(at, 2, value);
                }
            }
            tree.control(swatch.button).hint = swatch.name + note;
        }
    }

    bool TerrainPage::escape() {
        // A sub-tab without a tool has nothing to put away.
        const bool had = tool() != nullptr;
        m_inHand = false;
        return had;
    }

}
