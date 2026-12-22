#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <cstdint>
#include <optional>

namespace kr::game {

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
        [[nodiscard]] MapTool* tool() noexcept override { return m_treesChosen ? &m_trees : nullptr; }
        bool escape() override;

    private:
        ui::ControlId m_treesButton = ui::kNoControl;
        ui::ControlId m_treesFrame = ui::kNoControl;
        bool m_treesChosen = true;
        TreeTool m_trees;
    };

}
