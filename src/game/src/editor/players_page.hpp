#pragma once

#include "editor_context.hpp"
#include "editor_page.hpp"
#include "lock_pages.hpp"

#include <kr/content/mp_colors.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/game/application.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    // Sets the active player's start to the tile the left button goes down on, which ends the pick. A right
    // click ends it and leaves the start as it was.
    class StartTool final : public MapTool {
    public:
        // `picking` must outlive the tool; release() and rightClick() clear it.
        explicit StartTool(bool& picking) noexcept : m_picking(&picking) {}

        [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
        void rightClick() override { *m_picking = false; }
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession&, sim::TilePos, std::int32_t) override {}
        void release(EditorSession&) override { *m_picking = false; }

    private:
        bool* m_picking;
    };

    // The Players tab, for the active player: the sub-tabs of their settings (who may take them, team,
    // colour, start and their removal) and of their house, unit and trade locks, under a title.
    class PlayersPage final : public EditorPage {
    public:
        static constexpr int kTeams = 7;
        static constexpr int kColors = static_cast<int>(content::kMpColorCount);
        static constexpr std::size_t kSubCount = 4; // sub-tabs, at most five to the row

        PlayersPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const LockData& locks);

        // Takes the sub-tab that `show` sets.
        void preset(const EditorShow& show) noexcept;
        // Whether the settings sub-tab is the chosen one.
        [[nodiscard]] bool showsSettings() const noexcept { return m_chosen == Sub::Settings; }
        [[nodiscard]] int contentStep() const noexcept override { return kContentStep; }

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        // The tool only while a start is being picked.
        [[nodiscard]] MapTool* tool() noexcept override { return m_picking ? &m_startTool : nullptr; }
        // Gives up picking a start.
        bool escape() override;

        // Adds to the sprites of the frame a house in each player's colour on their start tile, over the
        // world; players without a start have none. While a start is being picked, the active player's house
        // is drawn on `pointed` too, the tile under the pointer.
        void addStartMarks(const EditorSession& session, const sim::TerrainView& terrain,
                           std::optional<sim::TilePos> pointed, render::WorldSpriteLayer& sprites) const;

    private:
        // The sub-tabs, left to right: the settings, then the locks in LockKind's order.
        enum class Sub : std::uint8_t { Settings, HouseLocks, UnitLocks, TradeLocks };

        ui::ControlId m_title = ui::kNoControl;
        std::array<ui::ControlId, kSubCount> m_subButtons{};
        std::array<std::string, kSubCount> m_titles;
        Sub m_chosen = Sub::Settings;
        std::optional<LockPages> m_locks; // made after the title and the sub-tabs
        ui::ControlId m_body = ui::kNoControl;
        ui::ControlId m_human = ui::kNoControl;
        ui::ControlId m_computer = ui::kNoControl;
        std::array<ui::ControlId, kTeams + 1> m_teams{}; // index = team number, 0 for none
        std::array<ui::ControlId, kColors> m_colors{};
        ui::ControlId m_start = ui::kNoControl;
        ui::ControlId m_remove = ui::kNoControl;
        bool m_picking = false;
        StartTool m_startTool{m_picking};

        std::string m_startAt;     // with %d for x, then y
        std::string m_also;        // with %s for what goes too
        std::string m_houseForms;  // "one;few;many"
        std::string m_peopleForms; // as m_houseForms
    };

}
