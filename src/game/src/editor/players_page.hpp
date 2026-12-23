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
#include <utility>
#include <vector>

namespace kr::game {

    // While chosen, a left press sets the active player's start to the tile under it. A right click lets
    // the tool go and leaves the start as it was.
    class StartTool final : public MapTool {
    public:
        // `picking` must outlive the tool; rightClick() clears it.
        explicit StartTool(bool& picking) noexcept : m_picking(&picking) {}

        [[nodiscard]] bool usesRightButton() const noexcept override { return false; }
        void rightClick() override { *m_picking = false; }
        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession&, sim::TilePos, std::int32_t) override {}
        void release(EditorSession&) override {}

    private:
        bool* m_picking;
    };

    // What circles cut into the ground are made of: equal values give the same triangles and lines, as the
    // heights are applied when they are drawn.
    struct RevealCircles {
        std::int32_t width = 0; // of the map, in tiles
        std::int32_t height = 0;
        render::Rgba8 colour;
        std::vector<std::pair<sim::TilePos, std::int32_t>> discs; // centre and radius in tiles

        friend bool operator==(const RevealCircles&, const RevealCircles&) = default;
    };

    // While chosen, a left press gives the active player a disc uncovered from the start on the tile, and
    // the right button, pressed or dragged, removes their discs under the pointer.
    class RevealTool final : public MapTool {
    public:
        // In tiles; kept within 1..mapdoc::kMaxRevealRadius.
        void setRadius(std::int32_t radius) noexcept;
        [[nodiscard]] std::int32_t radius() const noexcept { return m_radius; }

        void press(EditorSession& session, sim::TilePos tile, platform::MouseButton button) override;
        void drag(EditorSession& session, sim::TilePos tile, std::int32_t) override;
        void release(EditorSession&) override {}
        [[nodiscard]] bool takesWheel() const noexcept override { return true; }
        void drawCursor(const EditorSession& session, render::TerrainRenderer& terrain,
                        const render::TerrainCamera& camera, render::Viewport view, sim::TilePos tile,
                        render::MapDrawList&) const override;
        void cursorSprites(const EditorSession& session, sim::TilePos tile, bool stroking,
                           render::WorldSpriteLayer& sprites) const override;

    private:
        std::int32_t m_radius = mapdoc::kDefaultRevealRadius;
        platform::MouseButton m_button = platform::MouseButton::Left; // of the running stroke
        // The circle under the pointer as last cut, with what it was cut from.
        mutable RevealCircles m_cut;
        mutable render::MapDrawList m_circle;
    };

    // The Players tab, for the active player: the sub-tabs of their settings (who may take them, team,
    // colour, start, what is uncovered for them and their removal) and of their house, unit and trade
    // locks, under a title.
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
        // A tool only while a start is being picked or discs are being placed.
        [[nodiscard]] MapTool* tool() noexcept override {
            if (m_picking) {
                return &m_startTool;
            }
            return m_revealing ? &m_revealTool : nullptr;
        }
        // Gives up picking a start or placing discs.
        bool escape() override;
        // The tile to centre the camera on after a click on the start's coordinates; once per click.
        [[nodiscard]] std::optional<sim::TilePos> takeCentre() noexcept {
            return std::exchange(m_centre, std::nullopt);
        }

        // Adds to the sprites of the frame, over the world, a house on the active player's start tile, if
        // they have one, and a sun in their colour on the centre of each of their discs. While a start is
        // being picked, the house is drawn on `pointed` too, the tile under the pointer.
        void addMarks(const EditorSession& session, const sim::TerrainView& terrain,
                      std::optional<sim::TilePos> pointed, render::WorldSpriteLayer& sprites) const;
        // Keeps `overlay`, to be drawn on the ground, holding a circle of its radius for each of the active
        // player's discs, tinted and outlined in their colour; empty unless `shown`. `overlay` must be the
        // same list on every call and changed by nothing else. True when it was rebuilt by this call.
        [[nodiscard]] bool updateRevealAreas(const EditorSession& session, bool shown,
                                             render::MapDrawList& overlay);

    private:
        // The sub-tabs, left to right: the settings, then the locks in LockKind's order.
        enum class Sub : std::uint8_t { Settings, HouseLocks, UnitLocks, TradeLocks };

        // Puts the reveal tool's radius on its bar.
        void showRadius(ui::UiTree& tree) const;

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
        ui::ControlId m_jump = ui::kNoControl; // the start's coordinates
        std::optional<sim::TilePos> m_centre;
        ui::ControlId m_reveal = ui::kNoControl;
        ui::ControlId m_radius = ui::kNoControl;
        ui::ControlId m_revealAll = ui::kNoControl;
        ui::ControlId m_remove = ui::kNoControl;
        bool m_picking = false;
        bool m_revealing = false; // never together with m_picking
        StartTool m_startTool{m_picking};
        RevealTool m_revealTool;
        float m_wheel = 0.0F; // wheel travel short of a whole step

        RevealCircles m_drawnAreas; // what the ground overlay holds
        std::string m_also;         // with %s for what goes too
        std::string m_houseForms;   // "one;few;many"
        std::string m_peopleForms;  // as m_houseForms
    };

}
