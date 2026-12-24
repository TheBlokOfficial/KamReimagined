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
        std::int32_t ware = -1; // a toggleable input row (armor workshop, D8): the ware id; -1 elsewhere
        bool refused = false;   // that ware is refused: the red triangle
        // A row whose amount the player edits: a minus button, this number and a plus button before the
        // ware row.
        std::optional<std::uint32_t> stock{};
    };

    // The ware chosen among the store's or the barracks' cells to have its amount edited: its cell is framed
    // and a row under the cells holds the name, the amount, a minus and a plus button.
    struct HousePick {
        std::optional<std::uint8_t> ware; // none: the barracks' recruit cell
        std::string title;
        std::uint32_t amount = 0;
    };

    // The two buttons that lower and raise one value.
    struct StepButtons {
        ControlId minus = kNoControl;
        ControlId plus = kNoControl;
    };

    // One ware cell of the store, market and barracks pages.
    struct WareCell {
        std::int32_t icon = 0;   // GUI sprite; 0: no cell
        std::string counter;     // '-', the number, or n/1000 and 'k'
        std::string hint;        // "N Title", empty at 0
        bool pressed = false;    // the barracks' chosen warrior type needs this ware
        std::uint8_t ware = 0;   // a barracks cell: the ware id, the click's slot
        bool notAccept = false;  // a house refusing the ware: the red triangle (D8); a market cell never
        bool notTakeOut = false; // the house does not evacuate the ware to other stores: the orange triangle
        bool blocked = false;    // a market cell the player may not trade: disabled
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

    // One ware order row of an order house (economy-g3-production.md O8): the output slot's ware row with the
    // ordered count between a minus and a plus button. The row's slot is its index in the model's array.
    struct HouseOrderRow {
        bool visible = false;
        std::int32_t icon = 0;
        std::string title;
        std::int32_t count = 0; // wares held, at most kHouseLineMaxCount icons
        std::int32_t order = 0; // pieces ordered
    };

    inline constexpr std::size_t kHouseOrderRows = 4;     // kHouseWareSlots
    inline constexpr std::size_t kSchoolWaitingSlots = 5; // sim::kSchoolQueueSlots less the one in training

    // One row of the "Cost:" block of an order house: the output ware and its recipe's ingredient icons.
    struct HouseCostRow {
        bool visible = false;
        std::string title;
        std::array<std::int32_t, 2> icons{}; // GUI sprites of the ingredients; 0: none
    };

    // The unit chooser of the school and the barracks (economy-g4-people-ui.md 1): the chosen unit's name and
    // the scrolls of the previous, chosen and next unit in the house's list; the side buttons are disabled at
    // the list's ends.
    struct UnitChooser {
        std::string unitName;
        std::array<std::int32_t, 3> scrolls{}; // GUI sprites: previous, chosen, next; 0: none
        bool canPrevious = false;
        bool canNext = false;
        bool canAct = false; // the middle button: the school's queue has a free slot; the barracks can equip
        bool locked = false; // the chosen unit is locked for the player: its scroll is dimmed
    };

    // The school page's chooser, and above it the training (economy-g4-people-ui.md 1): the unit in
    // training, its bar and the waiting units.
    struct SchoolPage {
        UnitChooser chooser;
        std::int32_t traineeIcon = 0; // GUI sprite of the unit in training; 0: none (a question mark)
        float progress = 0.0F;        // 0..1 of the training bar
        std::array<std::int32_t, kSchoolWaitingSlots> waitingIcons{}; // GUI sprites; 0: an empty slot
        std::array<std::string, kSchoolWaitingSlots> waitingHints{};  // the units' names
    };

    inline constexpr std::size_t kBarracksWareSlots =
        11; // the arms grid: two rows of six, the last cell empty

    // The barracks page (economy-g4-barracks.md 2): the arms grid with the recruits, and the chooser of the
    // warrior type to equip, built like the school's.
    struct BarracksPage {
        std::vector<WareCell> wares;  // at most kBarracksWareSlots
        std::int32_t recruitIcon = 0; // GUI sprite of the recruit citizen; 0: none
        std::string recruitCounter;
        std::string recruitHint;
        bool recruitRefused = false; // recruits may not enter: the red triangle on the recruit cell (D7)
        UnitChooser chooser;         // canAct: a recruit and every ware of the chosen type's equipment
        bool training = true;        // false: no chooser, the arms and recruits only
    };

    // The market page (economy-g5-market-panel.md Panel): the 28 ware cells in ware id order, the chosen From
    // and To wares with their ratios and the amount of trades left. Cells hold the ware's In + Out count.
    struct MarketPage {
        std::vector<WareCell> cells; // kStoreCellCount, ware id order
        std::int32_t from = -1;      // ware id of the From side; -1: none
        std::int32_t to = -1;
        std::int32_t fromIcon = 0; // GUI sprites of the chosen wares; 0: none
        std::int32_t toIcon = 0;
        std::string fromCounter; // the slot's full In + Out count, "-" when no ware is chosen
        std::string toCounter;
        std::string fromRatio;  // "From xN"
        std::string toRatio;    // "To xN"
        std::string fromAmount; // wares consumed by the trades left
        std::string toAmount;
        bool locked = false;    // trades are left: only the From and To cells stay enabled
        bool canAmount = false; // both wares are set
    };

    // The woodcutter page (economy-g5-market-panel.md P10): the mode button and the three-entry mode group.
    struct WoodcutterPage {
        std::uint8_t mode = 0; // sim::WoodcutterMode: 0 plant and fell, 1 fell only, 2 plant only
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
        std::string workerName;              // the worker type's name: the hint of the worker image
        bool hasWorker = false;              // inside or away: the closable worker button is grey without one
        std::int32_t hungryIcon = 0;  // set: the worker is hungry; the inn's GUI sprite replaces the icon
        std::vector<HouseLine> lines; // at most kHouseLineSlots
        // The visible order rows are drawn in line slots from `orderLine` on, in slot order.
        std::array<HouseOrderRow, kHouseOrderRows> orders{};
        std::size_t orderLine = 0;
        // The "Cost:" block under the order rows; an empty caption hides it.
        std::string costsCaption;
        std::array<HouseCostRow, kHouseOrderRows> costs{};
        std::string exhaustedText;        // why the house cannot work, under the last line; empty hides it
        std::vector<WareCell> store;      // kStoreCellCount cells; not empty: the page is a store's
        std::optional<SitePage> site;     // set: the page is a construction site's, lines and store unused
        std::optional<SchoolPage> school; // set: the page has the school's unit chooser
        std::optional<BarracksPage> barracks;     // set: the page is the barracks', lines unused
        std::optional<MarketPage> market;         // set: the page is the market's, lines unused
        std::optional<WoodcutterPage> woodcutter; // set: the mode controls sit under the output lines
        std::optional<bool> repair;               // the repair button's state; none: no button (a site)
        bool repairEnabled = false;               // false: shown dimmed and without a click (a foreign house)
        // The delivery button's pending mode (sim::DeliveryMode: 0 Delivery, 1 Closed, 2 TakeOut); none: no
        // button.
        std::optional<std::uint8_t> delivery;
        bool deliveryEnabled = false; // false: shown dimmed (a foreign house, one that accepts no wares)
        // economy-g5-market-panel.md D9: whether the house is closed for its worker; set: the worker icon is
        // a button with `workerHint` (a complete house whose type has a worker, not the barracks).
        std::optional<bool> closedForWorker;
        bool workerButtonEnabled = false; // false: shown dimmed (a foreign house, a hungry worker)
        std::string workerHint;
        bool confirmDemolish =
            false; // the demolish confirmation replaces the body (economy-g2-build-ui.md H4)
        // The editor's controls; a match leaves them out.
        bool healthSteps = false;       // a minus and a plus button over the health bar
        std::optional<HousePick> pick;  // set: the store's or the barracks' amount controls
        std::optional<bool> flagButton; // set: the barracks' flag point button, drawn down while true
        std::string flagText;           // its caption
    };

    // What a click on the page asked for.
    enum class HouseAction : std::uint8_t {
        ToggleRepair,
        CycleDelivery, // the mouse button says the direction
        ConfirmDemolish,
        CancelDemolish,
        OrderMinus,
        OrderPlus,
        ChooserPrevious, // the school's (slot 0) or the barracks' (slot 1) chooser button
        ChooserAct,      // train or equip
        ChooserNext,
        SchoolSlot, // the trainee (slot 0) or a waiting unit (slot 1..kSchoolWaitingSlots)
        MarketWare, // a ware cell (slot: the ware id); the button says the side
        MarketMinus,
        MarketPlus,
        WareCell,        // a store or barracks cell (slot: the ware id); Shift says all wares
        InputWare,       // an input row of a house with the per-ware toggle (slot: the ware id)
        BarracksRecruit, // the recruit cell
        ToggleClosed,    // the worker button (D9)
        CentreHouse,     // the house's logo: the camera goes to the house
        CycleWoodcutter, // the woodcutter's mode button; the mouse button says the direction
        WoodcutterMode,  // a mode entry (slot: the mode)
        FlagPoint        // the flag point button
    };

    // A completed click: the order buttons also say which row's (the output slot).
    struct HousePanelAction {
        HouseAction action = HouseAction::ToggleRepair;
        std::uint8_t slot = 0;
    };

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class HousePanel {
    public:
        // An empty page, to be replaced by one built when its place in the tree's draw order comes.
        HousePanel() = default;
        // Adds the page (hidden) to `tree`, inside `parent` when one is given (see addSidePage).
        explicit HousePanel(UiTree& tree, ControlId parent = kNoControl);

        // Puts the page's origin at (x, y) of the window.
        void place(UiTree& tree, int x, int y) const;

        // Shows `model` with flag frame `flagFrame` (0..kUiFlagCount - 1); no model hides the page. The
        // flag's hint is TX_PLAYER_FLAG_HINT (1113) with the owner's name in place of its %s.
        void apply(UiTree& tree, const data::LocalizedTexts& texts, const HousePanelModel* model,
                   int flagFrame) const;

        // The action of a completed click on the repair, Destroy, Cancel or an order button.
        [[nodiscard]] std::optional<HousePanelAction> actionOf(const UiClick& click) const;

        // The action of wheel notches over an order row: OrderPlus of its slot, the sign of the notches
        // saying which way the order goes.
        [[nodiscard]] std::optional<HousePanelAction> wheelActionOf(const UiWheel& wheel) const;

        // The action of a radio selection the mouse made: the woodcutter's mode (slot: the mode).
        [[nodiscard]] std::optional<HousePanelAction> radioActionOf(const UiRadioChange& change) const;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }
        [[nodiscard]] ControlId flag() const noexcept { return m_flag; }
        [[nodiscard]] ControlId healthBar() const noexcept { return m_bar; }

        [[nodiscard]] StepButtons healthSteps() const noexcept { return m_healthSteps; }
        // Those of line index (0..kHouseLineSlots - 1) of the model, and of its pick.
        [[nodiscard]] StepButtons lineSteps(std::size_t index) const noexcept {
            return {m_stockRows[index].minus, m_stockRows[index].plus};
        }
        [[nodiscard]] StepButtons pickSteps() const noexcept { return m_pickSteps; }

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
        ControlId m_delivery = kNoControl;
        ControlId m_closeWorker = kNoControl;
        ControlId m_closedMark = kNoControl;
        ControlId m_woodcutterMode = kNoControl;
        ControlId m_woodcutterRadio = kNoControl;
        ControlId m_confirmLabel = kNoControl;
        ControlId m_destroy = kNoControl;
        ControlId m_cancel = kNoControl;
        struct Chooser {
            ControlId name = kNoControl;
            std::array<ControlId, 3> scrolls{};
            std::array<ControlId, 3> buttons{}; // previous, act, next
        };
        std::array<Chooser, 2> m_choosers{}; // the school's, the barracks'
        ControlId m_schoolTrainee = kNoControl;
        ControlId m_schoolProgress = kNoControl;
        std::array<ControlId, kSchoolWaitingSlots> m_schoolWaiting{};
        struct Line;
        struct Line {
            ControlId panel = kNoControl;
            ControlId bevel = kNoControl;
            ControlId toggle = kNoControl; // a flat button over the bevel of a row the player clicks
            ControlId label = kNoControl;
            std::array<ControlId, kHouseLineMaxCount> icons{};
            ControlId refused = kNoControl; // the red triangle of a refused input
        };
        // A ware row filling `box` in a panel of its own under `parent`, hidden.
        static Line buildLine(UiTree& tree, ControlId parent, const Box& box);
        static void applyLine(UiTree& tree, const Line& line, const HouseLine& data, int index);
        // The texts and icons of a ware row (not a caption), without placing it.
        static void fillRow(UiTree& tree, const Line& line, const std::string& title, std::int32_t icon,
                            std::int32_t count);
        struct Cell {
            ControlId panel = kNoControl;
            ControlId bevel = kNoControl;
            ControlId image = kNoControl;
            ControlId label = kNoControl;
            ControlId refused = kNoControl;   // a store cell's red triangle
            ControlId noTakeOut = kNoControl; // a store cell's orange triangle
        };
        struct OrderRow {
            ControlId panel = kNoControl;
            ControlId minus = kNoControl;
            ControlId plus = kNoControl;
            ControlId number = kNoControl;
            Line ware;
        };
        struct CostRow {
            ControlId panel = kNoControl;
            ControlId label = kNoControl;
            std::array<ControlId, 2> icons{};
        };
        StepButtons m_healthSteps;
        std::array<OrderRow, kHouseLineSlots> m_stockRows{}; // the edited ware rows
        ControlId m_pickFrame = kNoControl;
        ControlId m_pickTitle = kNoControl;
        ControlId m_pickNumber = kNoControl;
        StepButtons m_pickSteps;
        ControlId m_flagButton = kNoControl;
        ControlId m_costsCaption = kNoControl;
        ControlId m_exhausted = kNoControl;
        std::array<CostRow, kHouseOrderRows> m_costs{};
        std::array<Line, kHouseLineSlots> m_lines{};
        mutable std::array<std::int32_t, kHouseLineSlots> m_lineWares{}; // HouseLine::ware of the shown lines
        std::array<OrderRow, kHouseOrderRows> m_orders{};
        std::array<Cell, kStoreCellCount> m_cells{};
        std::array<Cell, kBarracksWareSlots> m_barracksWares{}; // Cell::image is the icon, `bevel` the button
        // Of the shown cells, written by the const apply like the control tree it mirrors.
        mutable std::array<std::uint8_t, kBarracksWareSlots> m_barracksWareIds{};
        Cell m_barracksRecruitCell;
        std::array<Cell, kStoreCellCount> m_marketWares{};
        Cell m_marketFromSlot;
        Cell m_marketToSlot;
        ControlId m_marketFromFrame = kNoControl;
        ControlId m_marketToFrame = kNoControl;
        ControlId m_marketFromSlotFrame = kNoControl; // permanent outlines over the two slots
        ControlId m_marketToSlotFrame = kNoControl;
        ControlId m_marketFromRatio = kNoControl;
        ControlId m_marketToRatio = kNoControl;
        ControlId m_marketFromAmount = kNoControl;
        ControlId m_marketToAmount = kNoControl;
        ControlId m_marketMinus = kNoControl;
        ControlId m_marketPlus = kNoControl;
    };

}
