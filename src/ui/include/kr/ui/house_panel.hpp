#pragma once

#include <kr/data/color.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kr::ui {

    // The house page of the side panel (docs/research/kam-remake/combat-ui-hp-owner.md 2-3): the house name,
    // the owner's flag with the "Owner" hint and the health bar, then the ware rows, the store's cells or a
    // construction site's page (economy-g2-build-ui.md H1). Like the group page it knows only a model; `game`
    // fills it from the world.

    // One line of the ordinary page, from the top: a caption ("Needs:") or a ware row. Icons are GUI sprite
    // numbers (GUI.rxx).
    struct HouseLine {
        bool caption = false;
        std::string text;       // the caption, or the ware's name (also the row's hint)
        std::int32_t icon = 0;  // a row: the ware's icon, drawn `count` times
        std::int32_t count = 0; // a row: wares held, at most kHouseLineMaxCount icons
    };

    // One cell of the store page.
    struct StoreCell {
        std::int32_t icon = 0;
        std::string counter; // '-', the number, or n/1000 and 'k'
        std::string hint;    // "N Title", empty at 0
    };

    inline constexpr std::int32_t kHouseLineMaxCount = 5; // MAX_WARES_IN_HOUSE
    inline constexpr std::size_t kHouseLineSlots = 10;    // two captions and two times kHouseWareSlots rows
    inline constexpr std::size_t kStoreCellCount = 28;

    // The page of a construction site: the label and "delivered/cost" under the wood and the stone icon.
    struct SitePage {
        std::string label;
        std::string wood;
        std::string stone;
    };

    // What the page shows. The strings are final: `ui` does not resolve them.
    struct HousePanelModel {
        std::string name;
        std::optional<data::Rgb8> teamColor; // the owner's flag colour
        std::string ownerName;               // goes into the flag's hint
        float health = 0.0F;                 // 0..1 of the house's full health
        std::string healthCaption;           // "cur/max" over the bar
        std::int32_t logoIcon = 0;           // GUI sprite of the house's logo; 0: none
        std::int32_t workerIcon = 0;         // GUI sprite of the worker's type; 0: the type has no worker
        bool hasWorker = false;              // inside or away: the icon is grey without one
        std::vector<HouseLine> lines;        // at most kHouseLineSlots
        std::vector<StoreCell> store;        // kStoreCellCount cells; not empty: the page is a store's
        std::optional<SitePage> site;        // set: the page is a construction site's, lines and store unused
        std::optional<bool> repair;          // the repair button's state; none: no button (a site)
        bool confirmDemolish =
            false; // the demolish confirmation replaces the body (economy-g2-build-ui.md H4)
    };

    // What a click on the page asked for.
    enum class HouseAction : std::uint8_t { ToggleRepair, ConfirmDemolish, CancelDemolish };

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class HousePanel {
    public:
        // An empty page, to be replaced by one built when its place in the tree's draw order comes.
        HousePanel() = default;
        // Adds the page (hidden) to `tree`.
        explicit HousePanel(UiTree& tree);

        // Puts the page's origin at (x, y) of the window.
        void place(UiTree& tree, int x, int y) const;

        // Shows `model` with flag frame `flagFrame` (0..kUiFlagCount - 1); no model hides the page. The
        // flag's hint is TX_PLAYER_FLAG_HINT (1113) with the owner's name in place of its %s.
        void apply(UiTree& tree, const data::LocalizedTexts& texts, const HousePanelModel* model,
                   int flagFrame) const;

        // The action of a completed click on the repair, Destroy or Cancel button.
        [[nodiscard]] std::optional<HouseAction> actionOf(const UiClick& click) const;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }
        [[nodiscard]] ControlId flag() const noexcept { return m_flag; }
        [[nodiscard]] ControlId healthBar() const noexcept { return m_bar; }

    private:
        ControlId m_page = kNoControl;
        ControlId m_flag = kNoControl;
        ControlId m_name = kNoControl;
        ControlId m_bar = kNoControl;
        ControlId m_worker = kNoControl;
        ControlId m_logo = kNoControl;
        ControlId m_siteLabel = kNoControl;
        ControlId m_woodIcon = kNoControl;
        ControlId m_stoneIcon = kNoControl;
        ControlId m_woodCount = kNoControl;
        ControlId m_stoneCount = kNoControl;
        ControlId m_repair = kNoControl;
        ControlId m_confirmLabel = kNoControl;
        ControlId m_destroy = kNoControl;
        ControlId m_cancel = kNoControl;
        struct Line;
        static void applyLine(UiTree& tree, const Line& line, const HouseLine& data, int index);
        struct Line {
            ControlId panel = kNoControl;
            ControlId bevel = kNoControl;
            ControlId label = kNoControl;
            std::array<ControlId, kHouseLineMaxCount> icons{};
        };
        struct Cell {
            ControlId panel = kNoControl;
            ControlId bevel = kNoControl;
            ControlId image = kNoControl;
            ControlId label = kNoControl;
        };
        std::array<Line, kHouseLineSlots> m_lines{};
        std::array<Cell, kStoreCellCount> m_cells{};
    };

}
