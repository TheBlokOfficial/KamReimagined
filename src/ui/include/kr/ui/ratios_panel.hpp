#pragma once

#include <kr/data/ware_distribution.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::ui {

    // The ratios (ware distribution) tab of the side panel (docs/design/economy-g5-market-panel.md section
    // 3): four ware tabs, and per house that takes the shown ware an icon and a 0..5 track bar captioned with
    // the house name. Like the stats page it knows only a model; `game` fills it from the hand's
    // distribution.

    struct RatiosSlot {
        std::int32_t icon = 0; // GUI sprite of the house's logo
        std::string name;
        std::uint8_t value = 0;
        bool locked = false; // Blocked and none built: the locked sprite replaces the logo
    };

    struct RatiosWare {
        std::int32_t icon = 0; // GUI sprite of the ware
        std::string title;
        std::vector<RatiosSlot> slots; // in table order
    };

    struct RatiosPanelModel {
        std::vector<RatiosWare> wares; // in table order, one tab each
        std::size_t selected = 0;      // the shown ware tab
    };

    // A track bar the mouse moved: row and slot index into the distribution table.
    struct RatioChange {
        std::size_t row = 0;
        std::size_t slot = 0;
        int value = 0;
    };

    inline constexpr int kRatiosPageWidth = kSidePageWidth;
    inline constexpr int kRatiosPageHeight = kSidePageHeight;
    inline constexpr int kRatiosTabY = kSidePageTop;
    inline constexpr int kRatiosTabSize = kSidePageIconSize;
    inline constexpr int kRatiosTabStep = kSidePageIconStepX;
    inline constexpr int kRatiosHeaderY = 72;
    inline constexpr int kRatiosHeaderIconHeight = 18;
    inline constexpr int kRatiosHeaderTextX = 36;
    inline constexpr int kRatiosHeaderTextWidth = 148;
    inline constexpr int kRatiosRowIconY = 122;
    inline constexpr int kRatiosBarX = 36;
    inline constexpr int kRatiosBarY = 116;
    inline constexpr int kRatiosBarWidth = 140;
    inline constexpr int kRatiosBarHeight = 40; // 20 px caption, 20 px bar strip
    inline constexpr int kRatiosRowStep = 50;

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class RatiosPanel {
    public:
        RatiosPanel() = default;
        // Adds the page (hidden) to `tree`.
        explicit RatiosPanel(UiTree& tree);

        void place(UiTree& tree, int x, int y) const;

        // Shows `model`; no model hides the page. A bar the mouse holds keeps its value, so a drag is not
        // pulled back by the world until the command has run.
        void apply(UiTree& tree, const RatiosPanelModel* model) const;

        // The ware tab `click` hit.
        [[nodiscard]] std::optional<std::size_t> tabOf(const UiClick& click) const;

        // The distribution slot a track bar change belongs to, given the model last applied.
        [[nodiscard]] std::optional<RatioChange> changeOf(const UiChange& change,
                                                          const RatiosPanelModel& model) const;

    private:
        struct Row {
            ControlId icon = kNoControl;
            ControlId bar = kNoControl;
        };

        ControlId m_page = kNoControl;
        std::array<ControlId, data::kDistributionRows> m_tabs{};
        ControlId m_headerIcon = kNoControl;
        ControlId m_headerTitle = kNoControl;
        std::array<Row, data::kDistributionSlots> m_rows{};
    };

}
