#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"
#include "generator_view.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/data/object_groups.hpp>
#include <kr/game/application.hpp>
#include <kr/mapdoc/brush.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // The ground kinds that lay ore, each with an amount of its own.
    inline constexpr std::array<sim::TerrainKind, 4> kOreKinds{
        sim::TerrainKind::Stone, sim::TerrainKind::Coal, sim::TerrainKind::Iron, sim::TerrainKind::Gold};

    // The categories of the object page, in button order: trees, the mix, then the groups of
    // data::ObjectGroups.
    inline constexpr int kObjectCategories = 2 + static_cast<int>(data::kObjectGroupCount);
    inline constexpr int kTreeCategory = 0;
    inline constexpr int kMixedCategory = 1;
    // The densities a category can be scattered at, numbered from 1.
    inline constexpr int kObjectDensities = 5;
    // The cells of the object page's grid.
    inline constexpr int kObjectCells = 20;

    // Scatters the chosen category of map objects along the drag with the left button, or stamps the picked
    // object on the tile under the pointer; with the trees, a picked species is scattered like the category.
    // The right button removes objects. A press while picking takes the category and object or species under
    // the pointer instead of painting.
    class ObjectTool final : public MapTool {
    public:
        // All four must outlive the tool; `area` is the brush the page's tools share.
        ObjectTool(const mapdoc::BrushArea& area, const data::ObjectGroups& groups,
                   const data::MapElements& elements, const sim::TreeRules& trees);
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_lastSample.reset(); }
        void release(EditorSession&) override { m_erase = false; }
        [[nodiscard]] bool takesWheel() const noexcept override { return true; }
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                        render::MapDrawList& overlay) const override;

        [[nodiscard]] int category() const noexcept { return m_category; }
        // A click on the button of `category`: takes it, and lets go of the picked object.
        void chooseCategory(int category) noexcept;
        // 1..kObjectDensities.
        [[nodiscard]] int density(int category) const noexcept {
            return m_densities[static_cast<std::size_t>(category)];
        }
        // Of the chosen category; `density` is 1..kObjectDensities.
        void setDensity(int density) noexcept { m_densities[static_cast<std::size_t>(m_category)] = density; }
        // The objects the category offers one by one, each once; for the trees the species, each as its
        // age1 object.
        [[nodiscard]] const std::vector<std::uint8_t>& objects(int category) const noexcept {
            return m_objects[static_cast<std::size_t>(category)];
        }
        // The object whose picture stands for `listed`, an entry of objects(category()): for a species its
        // tree at the chosen age.
        [[nodiscard]] std::uint8_t shownObject(std::uint8_t listed) const noexcept;
        [[nodiscard]] std::optional<std::uint8_t> picked() const noexcept { return m_picked; }
        // Picks `object` of the chosen category, or lets go of it when it is the picked one.
        void togglePicked(std::uint8_t object) noexcept;
        // Which part of objects(category()) the grid shows, from 0.
        [[nodiscard]] int gridPage() const noexcept { return m_gridPage; }
        void nextGridPage() noexcept;
        [[nodiscard]] mapdoc::TreeStage stage() const noexcept { return m_stage; }
        void setStage(mapdoc::TreeStage stage) noexcept { m_stage = stage; }
        [[nodiscard]] bool replace() const noexcept { return m_replace; }
        void setReplace(bool replace) noexcept { m_replace = replace; }
        // Whether a left press picks what is under the pointer; read at the press.
        void setPicking(bool picking) noexcept { m_picking = picking; }
        [[nodiscard]] bool writesObjects(platform::MouseButton button) const noexcept override {
            return button == platform::MouseButton::Right || !m_picking;
        }
        // What a ground painting stroke with `seed` strews, at the chosen category's density, the trees' age
        // and the picked species.
        [[nodiscard]] mapdoc::KindScatter kindScatter(std::uint32_t seed) const noexcept;

    private:
        [[nodiscard]] std::uint8_t densityPercent() const noexcept;
        [[nodiscard]] mapdoc::Brush brush() const noexcept;
        // Whether the left button stamps one object rather than using the brush area.
        [[nodiscard]] bool stamping() const noexcept {
            return m_picked.has_value() && m_category != kTreeCategory && !m_erase;
        }
        [[nodiscard]] std::optional<std::uint8_t> species() const noexcept {
            return m_category == kTreeCategory ? m_picked : std::nullopt;
        }
        // Whether the brush is centred on a vertex, which an even size is; else on a tile.
        [[nodiscard]] bool onVertex() const noexcept {
            return !stamping() && m_area.size > 0 && m_area.size % 2 == 0;
        }
        void pickAt(const EditorSession& session, sim::TilePos tile) noexcept;

        const mapdoc::BrushArea& m_area;
        const data::ObjectGroups& m_groups;
        const sim::TreeRules& m_trees;
        std::array<std::vector<std::uint8_t>, kObjectCategories> m_objects;
        std::array<int, kObjectCategories> m_densities{};
        int m_category = kTreeCategory;
        std::optional<std::uint8_t> m_picked;
        int m_gridPage = 0;
        mapdoc::TreeStage m_stage = mapdoc::TreeStage::Mixed;
        bool m_replace = false;
        bool m_picking = false;
        bool m_painting = false; // the running stroke paints; not the one that picks
        bool m_erase = false;
        std::optional<sim::TilePos> m_lastSample; // the centre the drag painted last
        bool m_lastOnVertex = false;              // whether m_lastSample is a vertex
        std::uint32_t m_strokeSeed = 0;           // new for every stroke
    };

    // Paints a terrain kind along the drag with the left button; the right one lets go of the kind, and with
    // none the tool shows and paints nothing and leaves the left button to selecting. A press while picking
    // takes the kind under the pointer instead of painting.
    class KindTool final : public MapTool {
    public:
        // `area` is the brush the page's tools share, `objects` the tool whose choices decide what is
        // scattered over the painted ground; both must outlive the tool.
        KindTool(const mapdoc::BrushArea& area, const ObjectTool& objects) noexcept
            : m_area(area), m_objects(objects) {}
        [[nodiscard]] bool usesLeftButton() const noexcept override {
            return m_kind.has_value() || m_picking;
        }
        [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
        [[nodiscard]] bool writesObjects(platform::MouseButton) const noexcept override {
            return m_scatter && m_kind.has_value() && !m_picking;
        }
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_lastSample.reset(); }
        void release(EditorSession&) override {}
        [[nodiscard]] bool takesWheel() const noexcept override { return true; }
        void rightClick() override { letGo(); }
        // None without a kind and while picking, when a press paints nothing.
        [[nodiscard]] std::optional<PaintAim> paintAim(const EditorSession& session,
                                                       sim::TilePos tile) const override;

        // None once it was let go of.
        [[nodiscard]] std::optional<sim::TerrainKind> kind() const noexcept { return m_kind; }
        void setKind(sim::TerrainKind kind) noexcept { m_kind = kind; }
        void letGo() noexcept { m_kind.reset(); }
        // The ore the brush lays in its middle with `kind`; the largest for a kind outside kOreKinds.
        [[nodiscard]] std::uint8_t amount(sim::TerrainKind kind) const noexcept;
        // Moves that amount by `steps`, wrapping; nothing for a kind outside kOreKinds.
        void stepAmount(sim::TerrainKind kind, int steps) noexcept;
        // Whether painting also scatters objects over the painted ground.
        [[nodiscard]] bool scatter() const noexcept { return m_scatter; }
        void setScatter(bool scatter) noexcept { m_scatter = scatter; }
        // How steeply the ore falls towards the rim of the brush, 0..mapdoc::kMaxDepositSlope.
        [[nodiscard]] std::uint8_t slope() const noexcept { return m_slope; }
        void setSlope(std::int32_t slope) noexcept;
        // Whether a stroke paints only over the kind under the pointer at its press.
        [[nodiscard]] bool masked() const noexcept { return m_masked; }
        void setMasked(bool masked) noexcept { m_masked = masked; }
        // Whether a left press picks the kind under the pointer; read at the press.
        void setPicking(bool picking) noexcept { m_picking = picking; }
        // Whether the painted tiles may take variants of the kind's picture.
        [[nodiscard]] bool variants() const noexcept { return m_variants; }
        void setVariants(bool variants) noexcept { m_variants = variants; }
        // Whether each tile painted with `kind` is turned by its place; remembered for every kind.
        [[nodiscard]] bool randomTurn(sim::TerrainKind kind) const noexcept;
        void setRandomTurn(sim::TerrainKind kind, bool random) noexcept;
        // Turns by a quarter clockwise the direction tiles are laid in while the turn is not random.
        void turn() noexcept { m_turn = static_cast<std::uint8_t>((m_turn + 1U) % 4U); }

    private:
        // The style a stroke of the chosen kind lays. Precondition: a kind is chosen.
        [[nodiscard]] std::uint8_t style() const noexcept;
        // Whether the brush is centred on a vertex, which an even size is; else on a tile.
        [[nodiscard]] bool onVertex() const noexcept { return m_area.size % 2 == 0; }
        [[nodiscard]] sim::TilePos centreOf(const EditorSession& session, sim::TilePos tile) const noexcept;
        // The mask a stroke pressed now would have.
        [[nodiscard]] std::optional<sim::TerrainKind> maskHere(const EditorSession& session) const;

        std::optional<sim::TerrainKind> m_kind = sim::TerrainKind::Grass;
        const mapdoc::BrushArea& m_area; // size 0 paints single vertices
        const ObjectTool& m_objects;
        bool m_scatter = false;
        std::uint32_t m_scatterSeed = 0; // new for every stroke
        bool m_picking = false;
        bool m_painting = false; // the running stroke paints; not the one that picks
        bool m_masked = false;
        std::optional<sim::TerrainKind> m_mask; // of the running stroke
        bool m_variants = true;
        // Bit n: the kind of number n is laid in one direction. Water starts so, so that a river flows one
        // way without the author doing anything.
        std::uint32_t m_fixedTurns = 1U << static_cast<unsigned>(sim::TerrainKind::Water) |
                                     1U << static_cast<unsigned>(sim::TerrainKind::FastWater) |
                                     1U << static_cast<unsigned>(sim::TerrainKind::GrassyWater);
        std::uint8_t m_turn = 0; // quarter turns clockwise
        std::uint8_t m_slope = mapdoc::kMaxDepositSlope;
        std::optional<sim::TilePos> m_lastSample; // the centre the drag painted last
        bool m_lastOnVertex = false;              // whether m_lastSample is a vertex
        // In the order of kOreKinds.
        std::array<std::uint8_t, kOreKinds.size()> m_amounts{
            mapdoc::kMaxDepositAmount, mapdoc::kMaxDepositAmount, mapdoc::kMaxDepositAmount,
            mapdoc::kMaxDepositAmount};
    };

    // Shapes the ground around the vertex nearest the pointer for as long as a button is held; the right
    // button turns raising into lowering and back. Flattening is the other way round: the left button
    // roughens and the right one flattens. A press while picking takes the height under the pointer as the
    // fixed height instead.
    class HeightTool final : public MapTool {
    public:
        // `area` is the brush the page's tools share; it must outlive the tool.
        explicit HeightTool(const mapdoc::BrushArea& area) noexcept : m_area(area) {}
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        // Applies `elapsedMs` of the brush at `session.vertex` alone: the time of a frame is not spread
        // over the vertices the pointer crossed in it.
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void release(EditorSession&) override { m_held = false; }
        [[nodiscard]] bool takesWheel() const noexcept override { return true; }
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                        render::MapDrawList& overlay) const override;

        [[nodiscard]] const mapdoc::HeightBrush& brush() const noexcept { return m_brush; }
        void setMode(mapdoc::HeightMode mode) noexcept { m_brush.mode = mode; }
        // Each clamped to the brush's limits.
        void setSlope(std::int32_t slope) noexcept;
        void setSpeed(std::int32_t unitsPerSecond) noexcept;
        void setLevel(std::int32_t level) noexcept;
        // Whether a left press picks the height under the pointer; read at the press.
        void setPicking(bool picking) noexcept { m_picking = picking; }

    private:
        // Whether the brush is told to erase: the right button, except when flattening, where the left one
        // gives the brush's opposite.
        [[nodiscard]] bool erasing() const noexcept {
            return (m_brush.mode == mapdoc::HeightMode::Flatten) != m_erase;
        }

        const mapdoc::BrushArea& m_area;
        mapdoc::HeightBrush m_brush;
        std::uint32_t m_strokeSeed = 0; // new for every stroke
        bool m_held = false;            // a button is down on the map
        bool m_picking = false;
        bool m_painting = false; // the running stroke paints; not the one that picks
        bool m_erase = false;
    };

    // Whether the Painting page has a swatch for the ground kind of this number.
    [[nodiscard]] bool isPaletteKind(std::uint8_t number) noexcept;

    class TerrainPage final : public EditorPage {
    public:
        // `texts`, `groups`, `elements`, `trees` and what `generator` refers to must outlive the page.
        TerrainPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const data::ObjectGroups& groups,
                    const data::MapElements& elements, const sim::TreeRules& trees,
                    const GeneratorSources& generator);

        // Takes the sub-tab, ground kind, brush size and shape that `show` sets, with that tool in hand.
        void preset(const EditorShow& show) noexcept;

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        [[nodiscard]] MapTool* tool() noexcept override;
        bool escape() override;
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const override {
            return m_generator.textFocus(tree);
        }
        // Enter and Esc leave the Generator page's seed field.
        void textKeys(ui::UiTree& tree, const platform::Input& keys) {
            if (textFocus(tree) &&
                (keys.wasPressed(platform::Key::Enter) || keys.wasPressed(platform::Key::Escape))) {
                tree.clearFocus();
            }
        }
        // As GeneratorView::generating and GeneratorView::finish.
        [[nodiscard]] bool generating() const noexcept { return m_generator.generating(); }
        void finishGeneration(EditorSession& session) { m_generator.finish(session); }
        // As GeneratorView::script.
        void scriptGenerator(const EditorShow& show, ui::UiTree& tree, EditorSession& session) {
            m_generator.script(show, tree, session);
        }

    private:
        // The sub-tabs, left to right.
        enum class Tool : std::uint8_t { Kind, Height, Object, Generator };

        struct Swatch {
            sim::TerrainKind kind = sim::TerrainKind::Grass;
            ui::ControlId button = ui::kNoControl;
            ui::ControlId number = ui::kNoControl; // the amount on the button; only for an ore kind
            std::string name{};                    // its hint without the amount, for an ore kind
        };

        // The ages of the trees.
        static constexpr int kAgeButtons = 5;

        void addObjectControls(ui::UiTree& tree, const data::LocalizedTexts& texts,
                               const sim::TreeRules& trees);
        void clickObjects(const ui::UiClick& click);
        void refreshObjects(ui::UiTree& tree);

        // The size of the chosen tool's brush, which the slider and the wheel change: the radius of the
        // height brush, else the side in tiles. Setting it clamps to the brush's limits.
        [[nodiscard]] std::int32_t brushSize() const noexcept;
        void setBrushSize(std::int32_t size) noexcept;

        Tool m_chosen = Tool::Kind;
        bool m_inHand = true; // false once the player put the tool away, so a click on the map selects
        ui::ControlId m_title = ui::kNoControl;
        std::array<ui::ControlId, 4> m_toolButtons{};
        std::array<std::string, 4> m_toolTitles;
        std::string m_noToolTitle;
        std::string m_amountNote; // what an ore button's hint adds after the name, before filling in
        ui::ControlId m_brushControls = ui::kNoControl; // size and shape, for every tool that has them
        ui::ControlId m_size = ui::kNoControl;
        ui::ControlId m_circle = ui::kNoControl;
        ui::ControlId m_square = ui::kNoControl;
        ui::ControlId m_kindControls = ui::kNoControl; // the panel of the kind tool's own controls
        ui::ControlId m_kindSlope = ui::kNoControl;
        ui::ControlId m_variants = ui::kNoControl;
        ui::ControlId m_randomTurn = ui::kNoControl;
        ui::ControlId m_mask = ui::kNoControl;
        std::vector<Swatch> m_swatches;
        ui::ControlId m_heightControls = ui::kNoControl; // the panel of the height tool's own controls
        ui::ControlId m_slope = ui::kNoControl;
        ui::ControlId m_speed = ui::kNoControl;
        ui::ControlId m_modes = ui::kNoControl;
        ui::ControlId m_level = ui::kNoControl;
        float m_wheel = 0.0F; // wheel travel not yet turned into whole steps of the brush size or speed
        mapdoc::BrushArea m_area;
        ObjectTool m_objects;
        KindTool m_kinds{m_area, m_objects};
        HeightTool m_heights{m_area};
        ui::ControlId m_scatter = ui::kNoControl;
        ui::ControlId m_objectControls = ui::kNoControl; // the panel of the object tool's own controls
        ui::ControlId m_replace = ui::kNoControl;
        std::array<ui::ControlId, kObjectCategories> m_categories{};
        std::array<ui::ControlId, kObjectDensities> m_densityButtons{};
        std::array<ui::ControlId, kObjectCells> m_cells{};
        std::array<ui::ControlId, kAgeButtons> m_ages{};
        std::array<std::string, kObjectCategories> m_categoryNames;
        std::string m_densityNote; // what a density button's hint adds to the category, before filling in
        std::string m_speciesNote; // the hint of a species' cell
        GeneratorView m_generator;
        const ui::UiTree& m_tree;
    };

}
