#pragma once

#include <kr/data/color.hpp>
#include <kr/ui/panel_kit.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::ui {

    // The statistics tab of the side panel (docs/research/kam-remake/economy-g5-stats.md Q1): one block per
    // row of the stats plan, house icons then unit icons, each with a "+N" work-in-progress label over a
    // quantity label. Like the build page it knows only a model; `game` fills it from the hand's counters.

    struct StatsHouse {
        std::int32_t icon = 0; // GUI sprite of the house's logo
        std::string name;      // the hint
        std::uint16_t quantity = 0;
        std::uint16_t wip = 0;
        std::uint16_t open = 0; // completed and open for work, for the shortage check
        std::uint8_t type = 0;  // house type id, named by a click on the icon (ST8)
        bool locked = false;    // cannot be built and none owned: the locked sprite and its hint (ST5)
    };

    struct StatsUnit {
        std::int32_t icon = 0;
        std::string name;
        std::uint16_t quantity = 0;
        std::uint16_t training = 0; // shown as the "+N" label
        // Serfs and builders (deviations.md): a double-width tile reading "idle/quantity".
        std::optional<std::uint32_t> idle;
    };

    struct StatsRow {
        std::vector<StatsHouse> houses;
        std::vector<StatsUnit> units;
        // Rows of workshops: the first unit's quantity turns orange when the open houses outnumber its
        // quantity plus training (ST7). Off for the recruit and serf rows.
        bool checksShortage = false;
        bool sectionStart = false; // the first block of a section of the economy chain
    };

    struct StatsPanelModel {
        std::vector<StatsRow> rows;
        std::optional<data::Rgb8> teamColor; // tints the unit icons
    };

    inline constexpr int kStatsPageWidth = kSidePageWidth;
    inline constexpr int kStatsPageHeight = kSidePageHeight;
    inline constexpr int kStatsPad = 4;
    // Deviation 62: 26 px tiles on a six-column grid (6 x 26 + 5 x 4 = 176 of the 180 px page), so the
    // sections of the economy chain fit the 312 px below the content top.
    inline constexpr int kStatsTileWidth = 26; // houses and units alike, so equal tile counts end at one x
    inline constexpr int kStatsBlockHeight = 26;
    // The summary row (serf and builder tiles, the statistics button) keeps Remake's 30 px.
    inline constexpr int kStatsSummaryHeight = 30;
    // Extra space above each section after the summary: the page's spare height split four ways.
    inline constexpr int kStatsSectionGap = 3;
    // Remake's 30 x 30 flat button, on the fifth column of the summary row.
    inline constexpr std::int32_t kStatsShowSprite = 669;
    inline constexpr int kStatsShowSize = 30;
    inline constexpr std::uint32_t kStatsShortageColor = 0xFF0080FFU; // ABGR of RGB FF8000

    struct StatsBlock {
        int width = 0;
        int height = kStatsBlockHeight;
        bool sectionStart = false; // starts a new row and gets kStatsSectionGap above it
    };

    struct StatsSpot {
        int line = 0;
        int x = 0;
        int y = 0; // from the content top
    };

    // Packs blocks left to right with a pad between two on a row; a block starts a new row when it opens a
    // section or would overflow `pageWidth`. A row is as high as its tallest block, rows are a pad apart.
    [[nodiscard]] std::vector<StatsSpot> packStatsBlocks(std::span<const StatsBlock> blocks, int pageWidth);

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class StatsPanel {
    public:
        StatsPanel() = default;
        // Adds the page (hidden) to `tree`.
        explicit StatsPanel(UiTree& tree);

        void place(UiTree& tree, int x, int y) const;

        // Shows `model`; no model hides the page.
        void apply(UiTree& tree, const StatsPanelModel* model) const;

        // The house type whose icon `click` hit, given the model last applied; only icons that can be
        // clicked (quantity + wip > 0) answer. Unit icons and labels do nothing (ST8).
        [[nodiscard]] std::optional<std::uint8_t> houseOf(const UiClick& click,
                                                          const StatsPanelModel& model) const;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }
        // The button that opens the detailed statistics (the results screen) during the match.
        [[nodiscard]] ControlId showButton() const noexcept { return m_showButton; }

    private:
        static constexpr std::size_t kMaxBlocks = 24;
        static constexpr std::size_t kMaxIcons = 48;
        struct Cell {
            ControlId icon = kNoControl;
            ControlId wip = kNoControl;
            ControlId quantity = kNoControl;
        };

        ControlId m_page = kNoControl;
        ControlId m_showButton = kNoControl;
        std::array<ControlId, kMaxBlocks> m_bevels{};
        std::array<Cell, kMaxIcons> m_cells{};
    };

}
