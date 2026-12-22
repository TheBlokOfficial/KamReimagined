#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"

#include <array>
#include <vector>

namespace kr::game {

    // Sets the active player's start to the tile the left button goes down on. Either button ends the pick.
    class StartTool final : public MapTool {
    public:
        // `picking` must outlive the tool; release() clears it.
        explicit StartTool(bool& picking) noexcept : m_picking(&picking) {}

        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession&, sim::TilePos, std::int32_t) override {}
        void release(EditorSession&) override { *m_picking = false; }
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                        render::MapDrawList& overlay) const override;

    private:
        bool* m_picking;
    };

    // The Players tab: what the active player is (who may take them, team, colour, start) and their removal,
    // under the title naming them. A map without players shows the title alone.
    class PlayersPage final : public EditorPage {
    public:
        static constexpr int kTeams = 4;
        static constexpr int kColors = 24;

        PlayersPage(ui::UiTree& tree, const EditorContext& context);

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        // The tool only while a start is being picked.
        [[nodiscard]] MapTool* tool() noexcept override { return m_picking ? &m_startTool : nullptr; }
        // Gives up picking a start.
        bool escape() override;

        // Adds to the sprites of the frame a flag in each player's colour on their start tile, over the
        // world. Players without a start have none.
        void addStartFlags(const EditorSession& session, const sim::TerrainView& terrain,
                           render::WorldSpriteLayer& sprites) const;

    private:
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_body = ui::kNoControl;
        ui::ControlId m_human = ui::kNoControl;
        ui::ControlId m_computer = ui::kNoControl;
        std::array<ui::ControlId, kTeams + 1> m_teams{}; // index = team number, 0 for none
        std::array<ui::ControlId, kColors> m_colors{};
        ui::ControlId m_chosenColor = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_remove = ui::kNoControl;
        ui::ControlId m_owned = ui::kNoControl; // what goes with the player
        std::vector<data::Rgb8> m_palette;
        bool m_picking = false;
        StartTool m_startTool{m_picking};

        std::string m_playerTitle; // with %d for the player's number
        std::string m_noPlayers;   // the title of a map without players
        std::string m_setStart;
        std::string m_setStartAt;  // with %d for x, then y
        std::string m_removeText;  // with %d for the player's number
        std::string m_also;        // with %s for what goes too
        std::string m_houseForms;  // "one;few;many"
        std::string m_peopleForms; // as m_houseForms
    };

}
