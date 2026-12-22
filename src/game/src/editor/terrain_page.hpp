#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <kr/mapdoc/brush.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // Paints a terrain kind along the drag with the left button and takes mountains away with the right one.
    // A press while picking takes the kind under the pointer instead of painting.
    class KindTool final : public MapTool {
    public:
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_lastSample.reset(); }
        void release(EditorSession&) override {}
        [[nodiscard]] bool takesWheel() const noexcept override { return true; }
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view,
                        sim::TilePos tile) const override;

        [[nodiscard]] sim::TerrainKind kind() const noexcept { return m_kind; }
        void setKind(sim::TerrainKind kind) noexcept { m_kind = kind; }
        [[nodiscard]] mapdoc::BrushArea area() const noexcept { return m_area; }
        void setShape(mapdoc::Shape shape) noexcept { m_area.shape = shape; }
        // Clamped to 0..mapdoc::kMaxBrushRadius; 0 paints single vertices.
        void setRadius(std::int32_t radius) noexcept;
        // Whether a left press picks the kind under the pointer; read at the press.
        void setPicking(bool picking) noexcept { m_picking = picking; }

    private:
        // What the brush is centred on: a tile, or with radius 0 a vertex.
        [[nodiscard]] sim::TilePos centreOf(const EditorSession& session, sim::TilePos tile) const noexcept;

        sim::TerrainKind m_kind = sim::TerrainKind::Grass;
        mapdoc::BrushArea m_area{.shape = mapdoc::Shape::Circle, .radius = 2};
        bool m_picking = false;
        bool m_painting = false; // the running stroke paints; not the one that picks
        bool m_erase = false;
        std::optional<sim::TilePos> m_lastSample; // the centre the drag painted last
    };

    // Plants full-grown trees along the drag with the left button and removes objects with the right one.
    class TreeTool final : public MapTool {
    public:
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t elapsedMs) override;
        void leave() override { m_lastSample.reset(); }
        void release(EditorSession&) override {}
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view,
                        sim::TilePos tile) const override;

    private:
        bool m_erase = false;
        std::optional<sim::TilePos> m_lastSample; // the tile the drag painted last
        std::uint32_t m_strokeSeed = 0;           // new for every stroke
    };

    class TerrainPage final : public EditorPage {
    public:
        TerrainPage(ui::UiTree& tree, const EditorContext& context);

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }
        [[nodiscard]] MapTool* tool() noexcept override;
        bool escape() override;

    private:
        // The sub-tabs, left to right.
        enum class Tool : std::uint8_t { Kind, Height, Deposit, Trees, Object };

        struct Swatch {
            sim::TerrainKind kind = sim::TerrainKind::Grass;
            ui::ControlId button = ui::kNoControl;
            ui::Box box;
            std::string name;
        };

        Tool m_chosen = Tool::Kind;
        bool m_inHand = true; // false once the player put the tool away, so a click on the map selects
        ui::ControlId m_title = ui::kNoControl;
        std::array<ui::ControlId, 5> m_toolButtons{};
        std::array<std::string, 5> m_toolTitles;
        std::string m_noToolTitle;
        ui::ControlId m_kindControls = ui::kNoControl; // the panel of the kind tool's own controls
        ui::ControlId m_size = ui::kNoControl;
        ui::ControlId m_circle = ui::kNoControl;
        ui::ControlId m_square = ui::kNoControl;
        ui::ControlId m_swatchFrame = ui::kNoControl;
        ui::ControlId m_kindName = ui::kNoControl;
        std::vector<Swatch> m_swatches;
        float m_wheel = 0.0F; // wheel travel not yet turned into whole steps of the brush size
        KindTool m_kinds;
        TreeTool m_trees;
    };

}
