#pragma once

#include <kr/data/color.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_atlas.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/column_list.hpp>
#include <kr/ui/edit_box.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::ui {

    // The widget tree of the in-game UI (ADR-0010 points 1, 3, 5, 6; docs/research/kam-remake/gui-widgets.md
    // 1-2). Everything is in pixels, y down. The tree knows nothing of GL or `sim`: it keeps the
    // state of the controls, turns the mouse into hover, press and click values and fills a
    // render::UiDrawList.

    struct Box {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;

        [[nodiscard]] constexpr bool contains(int px, int py) const noexcept {
            return px >= x && py >= y && px < x + width && py < y + height;
        }
    };

    // The fonts a control can name; `game` and `mini` are tinted by the text colour, the rest multiplied
    // (ADR-0010 point 7).
    enum class FontId : std::uint8_t { Outline, Grey, Metal, Game, Mini, Antiqua, Arial, Count };
    inline constexpr std::size_t kFontCount = static_cast<std::size_t>(FontId::Count);

    struct UiFont {
        const data::FntxFont* font = nullptr; // must outlive the tree
        data::FntxAtlasSet atlasSet = data::FntxAtlasSet::All;
        std::uint32_t firstPage = 0; // the font's atlas i is page firstPage + i in UiRenderer::setFontPages
        render::UiGlyphMode mode = render::UiGlyphMode::Multiply;
    };

    struct SpriteSize {
        int width = 0;
        int height = 0;
    };

    // What the widgets need from the loaded resources, which UiRenderer does not expose.
    struct UiAssets {
        render::UiAtlasMap atlas{0};
        std::vector<SpriteSize> spriteSizes; // by atlas slot
        std::array<UiFont, kFontCount> fonts{};

        [[nodiscard]] SpriteSize spriteSize(render::UiSpriteId sprite) const noexcept {
            return sprite < spriteSizes.size() ? spriteSizes[sprite] : SpriteSize{};
        }
    };

    // Sizes of the atlas slots in UiAtlasMap's order: all of `gui`, then the kUiFlagCount flag frames of
    // Houses_a.rxx (render::uiFlagSprites), then all of `guiMain`, then the campaign images, then the
    // program's own pictures.
    [[nodiscard]] std::vector<SpriteSize> spriteSizesOf(std::span<const data::RxxSprite> gui,
                                                        std::span<const data::RxxSprite> flags,
                                                        std::span<const data::RxxSprite> guiMain = {},
                                                        std::span<const data::RxxSprite> campaigns = {},
                                                        std::span<const data::RxxSprite> pictures = {});

    using ControlId = std::size_t;
    inline constexpr ControlId kNoControl = static_cast<ControlId>(-1);

    enum class ControlKind : std::uint8_t {
        Panel,
        Image,
        Button,
        Bevel,
        Label,
        PercentBar,
        ImageStack,
        Frame,
        TrackBar,
        ColumnList, // its state is in UiTree::columnList
        Radio,      // its state is in UiTree::radioItems; the caption font is Control::font
        Dropdown,   // its state is in UiTree::m_drops; the caption font is Control::font
        Checkbox,   // checked = Control::value 1; the caption is Control::text in Control::font
        Chart,      // its state is in UiTree::chart
        Memo,       // its text is Control::text in Control::font, its scrolling in UiTree::columnList
        Minimap,    // the renderer's dynamic image over the box, the view edges in UiTree::m_minimapEdges
        Edit,       // a single-line text field, its state in UiTree::m_edits; the font is Control::font
        PopUpMenu,  // a context menu, drawn only while open; its state is in UiTree::m_popups
        DropColumns // a dropdown over a column list, its state is in UiTree::m_dropCols; the caption font is
                    // Control::font
    };

    struct Anchors {
        bool left = true;
        bool top = true;
        bool right = false;
        bool bottom = false;
    };

    // How long a button that repeats is held before its first further click, and the time between the
    // following ones, in milliseconds.
    inline constexpr std::int64_t kHoldDelayMs = 200;
    inline constexpr std::int64_t kHoldRepeatMs = 100;

    // One control; the fields a kind does not use are ignored. `box` is relative to the parent's origin. A
    // control draws and reacts only while it and all its ancestors are visible. References from
    // UiTree::control stay valid until the next control is added.
    struct Control {
        ControlKind kind = ControlKind::Panel;
        Box box;
        ControlId parent = kNoControl;
        bool visible = true;
        bool enabled = true;
        bool down = false; // Button: drawn pressed, as a selected mode button stays
        // Button: while held with the pointer over it, it reports further clicks (kHoldDelayMs,
        // kHoldRepeatMs), and the release after one reports none. A hidden or disabled button ends the hold.
        bool repeats = false;
        bool wheels = false; // reports wheel notches under the pointer; needs to take the pointer
        // Flat button: a colour painted one pixel inside the box, under the icon or caption, the hover veil
        // and the outline; ABGR as `textColor`.
        std::optional<std::uint32_t> fill;
        bool flat =
            false; // Button: TKMButtonFlat, a bevel with the icon centred, no stone and no press shift
        // Flat button: an icon larger than the box inside its one-pixel bevel is shrunk to that box.
        bool fitIcon = false;
        std::string hint; // shown in the hint bar while the pointer is over the control; not while disabled

        // Image, Button (icon), ImageStack (the icons; `sprite2` is the highlighted one).
        render::UiSpriteId sprite = render::kNoUiSprite;
        render::UiSpriteId sprite2 = render::kNoUiSprite;
        // Button: the stone drawn behind the caption or icon; none means the game panel's GUI #402.
        render::UiSpriteId background = render::kNoUiSprite;
        // Root Panel: the stone under its buttons is windowed by their window position, as in Remake, not
        // by the position under this root. For the game's side panel, which no window size moves sideways.
        bool screenStone = false;
        // Image only. A sprite smaller or larger than the box is placed by the anchors (both opposite
        // anchors stretch it, none centre it); a tiled axis fills the box from its top-left corner instead.
        // With tiling on, both anchors on the untiled axis tile that axis too: the renderer ignores the
        // stretched extent of a tiled sprite.
        Anchors anchors;
        bool tileX = false;
        bool tileY = false;
        float lightness = 0.0F; // >= 0
        std::optional<data::Rgb8> teamColor;
        // Image: clickable, and lit by hoverLift under the pointer while enabled. A Button always is. A
        // Minimap reports clicks too when set.
        bool interactive = false;
        // Image: true keeps it clickable without the lift (the language flags, which Remake does not light).
        bool noHoverLift = false;
        // Image: the lightness added under the pointer; Remake's default is 0.4, its unit portrait uses 0.1.
        float hoverLift = 0.4F;
        // Button, Image: false greys the icon while the button stays clickable (Remake's ShowImageEnabled).
        bool imageEnabled = true;

        // Label, and the caption of a Button (drawn when it has no icon).
        std::string text;
        FontId font = FontId::Outline;
        TextAlign align = TextAlign::Left;
        bool wrap = false;   // Label, and Checkbox: the caption wraps at the box width
        bool middle = false; // Label: the text block vertically centred in the box
        bool strike = false; // Label: a 3 px bar through the first line, as for a disconnected player
        int maxLines = 0;    // Label: draw only this many lines, 0 for all
        std::uint32_t textColor = kWhite;
        MarkupMode markup = MarkupMode::Apply; // Edit: Show draws colour tags and colours what follows

        // Bevel (the defaults are TKMBevel's).
        float edgeAlpha = 0.75F;
        float backAlpha = 0.4F;

        // Frame: an outline `frameWidth` pixels thick (inside the box), as an ABGR colour like `textColor`;
        // never takes the pointer.
        std::uint32_t frameColor = kWhite;
        int frameWidth = 1;

        // PercentBar, 0..1; its `text` is the caption over the bar, none when empty, drawn in `font` (Mini
        // from addPercentBar) `textYOffset` pixels lower. `leftText` ends where the centred caption starts
        // and `rightText` starts where it ends.
        float percent = 0.0F;
        int textYOffset = 0;
        std::string leftText;
        std::string rightText;

        // ImageStack: `count` icons in `columns` columns, icon `highlight` drawn with sprite2.
        int count = 0;
        int columns = 1;
        int highlight = -1;

        // TrackBar: the value 0..maxValue, set by the mouse (press, drag, wheel) or by the page. A non-empty
        // `text` is the caption strip (20 px, Metal font) above the 20 px bar strip, so the box is 40 high.
        int value = 0;
        int maxValue = 5;
        // TrackBar: text drawn on the thumb instead of the value (empty: the value), and a thumb width in
        // pixels (0: the width that fits one digit).
        std::string thumbText;
        int thumbWidth = 0;
    };

    // A completed click: the button was pressed and released over the same control; or a repeat of a held
    // button that repeats.
    struct UiClick {
        ControlId control = kNoControl;
        platform::MouseButton button = platform::MouseButton::Left;
        platform::Modifiers modifiers; // as held at the release or the repeat
        int x = 0; // the pointer at the release or repeat, in UI pixels from the window's top left
        int y = 0;
    };

    // Whole wheel notches over a control that reports them, while no press is held.
    struct UiWheel {
        ControlId control = kNoControl;
        int steps = 0;                 // up (away from the user) is positive, never 0
        platform::Modifiers modifiers; // as held now
    };

    // A track bar whose value the mouse changed this frame; reported only when the value really differs.
    struct UiChange {
        ControlId control = kNoControl;
        int value = 0;
    };

    // A column list whose selection the mouse changed this frame, with the key of the row now selected.
    struct UiListSelect {
        ControlId control = kNoControl;
        int key = kNoListKey;
    };

    // A press on a column list's header: the owner sorts and tells the list which column to mark.
    struct UiHeaderClick {
        ControlId control = kNoControl;
        int column = 0;
    };

    // A press on a cell of a column list's action column, with the key of its row.
    struct UiCellAction {
        ControlId control = kNoControl;
        int key = kNoListKey;
        int column = 0;
    };

    // Two presses on the same row within kDoubleClickMs, or Enter on the selected row of the keyed list.
    struct UiListActivate {
        ControlId control = kNoControl;
        int key = kNoListKey;
    };

    // A checkbox the mouse toggled this frame; checked is the new state.
    struct UiCheckChange {
        ControlId control = kNoControl;
        bool checked = false;
    };

    // A radio group whose selection the mouse moved to another item this frame.
    struct UiRadioChange {
        ControlId control = kNoControl;
        int index = 0;
    };

    // A dropdown whose selection the mouse changed this frame (on press or drag over a row).
    struct UiDropChange {
        ControlId control = kNoControl;
        int index = 0;
    };

    // A press on an enabled cell of a DropColumns column that does not trigger a change (Remake's "All"
    // column); row is the row index, column the column index. Reported on every such press, selected or not.
    struct UiDropCellClick {
        ControlId control = kNoControl;
        int row = 0;
        int column = 0;
    };

    // A row chosen in a pop-up menu: its index in the items. In the drag mode every row the held pointer
    // reaches is reported.
    struct UiMenuChoice {
        ControlId control = kNoControl;
        int index = 0;
    };

    // When a pop-up menu reports (Remake's TKMPopUpMenuMode).
    enum class PopUpMode : std::uint8_t {
        ActOnMouseUp,        // the release over a row that a press began on chooses it
        ActOnMouseDownNMove, // every row under the pointer while the left button is down is reported
    };

    // The key a modal popup answers to this frame: Enter confirms, Esc cancels.
    enum class ModalKey : std::uint8_t { None, Confirm, Cancel };

    // The sound a click makes in Remake, decided where the click is detected so no page repeats it: a stone
    // button (TKMButton) plays the Remake button sound, a flat one (TKMButtonFlat) the original click; the
    // rest (radio, checkbox, images, dropdowns) are silent. Heard on the release of a press that began on it.
    enum class ClickSound : std::uint8_t { None, Button, Flat };

    struct UiUpdate {
        // The sound of the clicks this frame; Flat when any flat button was clicked, else Button, else None.
        ClickSound clickSound = ClickSound::None;
        // The mouse belongs to the UI this frame: the pointer is over a control, or a press that began on a
        // control is going on or has just ended; with a modal shown, the pointer anywhere in the window. The
        // world must not see the mouse then.
        bool captured = false;
        // Filled only while a modal is shown, so pages ask it before their own Esc.
        ModalKey modalKey = ModalKey::None;
        std::vector<UiClick> clicks;
        std::vector<UiWheel> wheels;
        std::vector<UiChange> changes;
        std::vector<UiListSelect> selections;
        std::vector<UiHeaderClick> headerClicks;
        std::vector<UiListActivate> activations;
        std::vector<UiCellAction> cellActions;
        std::vector<UiRadioChange> radioChanges;
        std::vector<UiCheckChange> checkChanges;
        std::vector<UiDropChange> dropChanges;
        std::vector<UiDropCellClick> dropCellClicks;
        std::vector<UiMenuChoice> menuChoices;
    };

    // The state of a pop-up menu (TKMPopUpMenu): one text per 20 px row, the row under the pointer (-1 none),
    // and whether the held left press began inside the menu.
    struct PopUpState {
        std::vector<std::string> items;
        PopUpMode mode = PopUpMode::ActOnMouseUp;
        int selected = -1;
        bool pressInside = false;
    };

    // One dropdown row. A `swatch` is drawn as the colour sprite (rxGuiMain 30) tinted by it, at the left of
    // the text. A row that is not `selectable` (the colour dropdown's separator) is skipped by the pointer:
    // moving down it selects the row below, moving up the row above.
    struct DropItem {
        std::string text;
        std::optional<data::Rgb8> swatch;
        bool selectable = true;
        int tag =
            0; // the owner's value for the row, so a pick maps to it without relying on the row's position
    };

    // The state of a dropdown (TKMDropList): the rows, the selected one (-1 with no rows); `topRow` is the
    // first row shown when there are more than `maxRows`.
    struct DropState {
        std::vector<DropItem> items;
        int maxRows = 10; // rows of the open list before it scrolls; UiTree::kDropRows unless set
        int selected = -1;
        std::string emptyCaption; // drawn in the box while nothing is selected
        int topRow = 0;
        int pointerRow = -1;     // the row under the pointer while open (highlighted), -1 outside the list
        int cameFromRow = -1;    // the row the pointer left to reach pointerRow, decides a separator's bounce
        bool rowPressed = false; // the held press began on a row, so its release may choose
        bool onScrollBar = false; // the held press began on the list's scroll bar
        int thumbGrab = -1;       // where on the thumb a drag holds it, -1 when not dragging it
    };

    // The state of a DropColumns (TKMDropColumns). `list` holds the columns, rows, header and selection of
    // the open list (rows 20 px, header 24 px); the owner fills it like a ColumnList.
    struct DropColumnsState {
        ColumnListState list;
        FontId listFont = FontId::Metal; // the cell font of the list and of the selected row in the box
        int dropCount = 10;              // rows shown at most
        int dropWidth = 0;               // the list's width, 0 = the box's
        bool dropUp = false;             // the list opens above the box
        bool autoClose = true;           // see UiTree::addDropColumns
        std::string defaultCaption;      // drawn in the box while nothing is selected
        std::vector<bool>
            showWhenClosed; // per column, shorter = shown: the columns of the selected row in the box
    };

    // The state of a radio group (TKMRadioGroup): the captions, one row each over the box's height.
    struct RadioState {
        std::vector<std::string> items;
        std::vector<bool> enabled; // per item, shorter = enabled
        int selected = 0;          // -1 none
        bool allowUncheck = false;
        std::vector<std::string> hints; // per item; where empty or missing, the group's Control::hint shows

        [[nodiscard]] bool itemEnabled(int index) const noexcept {
            const auto i = static_cast<std::size_t>(index);
            return i >= enabled.size() || enabled[i];
        }
    };

    // One line of a chart: `values` are the samples, evenly spread over the chart's width.
    struct ChartLine {
        std::uint32_t color = kWhite; // ABGR, as Control::textColor
        std::string name;             // its legend entry
        std::vector<std::uint32_t> values;
    };

    // The state of a chart (TKMChart): the lines, the time span the x axis covers, and the texts it can show.
    // `hidden` (by line index, a missing entry means shown) is the legend's toggles: the owner of the state
    // keeps it when it refills `lines`. `hoverLine` is the legend row under the pointer, -1 for none; the
    // tree sets it on every update.
    struct ChartState {
        std::vector<ChartLine> lines;
        std::uint32_t minSeconds = 0;
        std::uint32_t maxSeconds = 0;
        std::uint32_t peaceSeconds = 0; // the end of peacetime marked on the axis, 0 for none
        std::string yTitle;
        std::string noData;    // shown instead of the plot when there is no line
        std::string peaceText; // the label next to the peacetime marker
        std::vector<bool> hidden;
        int hoverLine = -1;

        [[nodiscard]] bool isHidden(std::size_t line) const { return line < hidden.size() && hidden[line]; }
    };

    // The chart's inset of the plot from its left edge, the legend column's width, the legend's row height
    // and the plot's distance from the bottom edge, as in Remake's TKMChart.
    inline constexpr int kChartPlotLeft = 40;
    inline constexpr int kChartLegendWidth = 150;
    inline constexpr int kChartLegendRow = 20;
    inline constexpr int kChartPlotBottom = 20;

    // Cuts the flat start of every line off, as Remake's TKMChart does: finds the earliest sample at which
    // any line first differs from its own first value, keeps 5 % of the remaining length (at least one
    // sample) before it, drops the earlier samples from all lines and moves `minSeconds` to match. Nothing is
    // cut when no line varies or the variation starts at the second sample. `maxSeconds` must already be set.
    void trimChartToFirstVariation(ChartState& chart);

    // The legend row at the point (x, y) of a chart whose box is `abs`, or -1 when the point is outside the
    // legend column or between rows.
    [[nodiscard]] int chartLegendRowAt(const ChartState& chart, Box abs, int x, int y);

    // The box of the hint for the clipped cell (`row`, `column`) of a list drawn in `list` (its whole box),
    // whose text is `textWidth` wide: the cell's column from its left edge, from one pixel above the row, the
    // text plus 4 px each side wide and a row and a pixel high. Empty when the text fits its column (at
    // most the column's width less 4) or is empty.
    [[nodiscard]] std::optional<Box> clippedCellHint(const ColumnListState& state, Box list, int row,
                                                     std::size_t column, int textWidth);

    // How long the pointer rests on a list before its clipped-cell hint shows, in milliseconds.
    inline constexpr std::int64_t kCellHintDelayMs = 1000;

    class UiTree {
    public:
        // The hint bar sits at this x (224 + 35).
        static constexpr int kHintX = 259;

        explicit UiTree(UiAssets assets) : m_assets(std::move(assets)) {}

        [[nodiscard]] const UiAssets& assets() const noexcept { return m_assets; }
        // GUI.rxx sprite `number` as a sprite id for a control.
        [[nodiscard]] render::UiSpriteId gui(std::int32_t number) const noexcept {
            return m_assets.atlas.gui(number);
        }
        // GUIMain.rxx sprite `number` as a sprite id for a control.
        [[nodiscard]] render::UiSpriteId guiMain(std::int32_t number) const noexcept {
            return m_assets.atlas.guiMain(number);
        }

        // Picture `index` of the atlas (UiAtlasMap::picture) as a sprite id for a control.
        [[nodiscard]] render::UiSpriteId picture(std::size_t index) const noexcept {
            return m_assets.atlas.picture(index);
        }

        // The map image of campaign `index` (the order of UiFiles::campaignFolders).
        [[nodiscard]] render::UiSpriteId campaignImage(std::size_t index) const noexcept {
            return m_assets.atlas.campaignImage(index);
        }

        // Controls draw depth-first: a parent, then its children in the order they were added, so a parent
        // must exist before its children. The pointer goes to the topmost, i.e. the last drawn.
        ControlId addPanel(Box box, ControlId parent = kNoControl);
        ControlId addImage(Box box, render::UiSpriteId sprite, ControlId parent = kNoControl);
        ControlId addButton(Box box, render::UiSpriteId icon, ControlId parent = kNoControl);
        // A main-menu button (bsMenu): the caption in Metal over GUIMain #9 instead of the game stone.
        ControlId addMenuButton(Box box, std::string caption, ControlId parent = kNoControl);
        // An in-game text button (bsGame): the caption in Metal over the game stone (GUI #402).
        ControlId addGameButton(Box box, std::string caption, ControlId parent = kNoControl);
        ControlId addFlatButton(Box box, render::UiSpriteId icon, ControlId parent = kNoControl);
        ControlId addBevel(Box box, ControlId parent = kNoControl);
        ControlId addFrame(Box box, ControlId parent = kNoControl);
        ControlId addLabel(Box box, std::string text, FontId font, ControlId parent = kNoControl,
                           TextAlign align = TextAlign::Left);
        ControlId addPercentBar(Box box, ControlId parent = kNoControl);
        // A track bar of range 0..maxValue, step 1; give it a caption through Control::text.
        ControlId addTrackBar(Box box, int maxValue, ControlId parent = kNoControl);
        ControlId addImageStack(Box box, render::UiSpriteId sprite, render::UiSpriteId highlighted,
                                ControlId parent = kNoControl);

        // A column list. A left press selects the row under the pointer and a drag with the button held
        // follows; `selections` and `headerClicks` report. With more rows than fit, a scroll bar on the right
        // and the wheel over the list move `topRow`.
        ControlId addColumnList(Box box, ControlId parent = kNoControl);
        [[nodiscard]] ColumnListState& columnList(ControlId id) { return m_lists.at(id); }
        [[nodiscard]] const ColumnListState& columnList(ControlId id) const { return m_lists.at(id); }

        // A checkbox: a bevel square with an "x" when checked and the caption to its right; the mouse release
        // over it toggles and checkChanges reports. Set the state through Control::value (no report).
        ControlId addCheckbox(Box box, std::string caption, ControlId parent = kNoControl);

        // A radio group: the items stacked in rows of height / count (row tops rounded, halves to even), the
        // mouse release over an item selects it and `radioChanges` reports a different one. The setters do
        // not report.
        ControlId addRadioGroup(Box box, ControlId parent = kNoControl);
        void setRadioItems(ControlId id, std::vector<std::string> items);
        // The hint of each item, shown while the pointer is over its row, instead of the group's.
        void setRadioItemHints(ControlId id, std::vector<std::string> hints) {
            m_radios.at(id).hints = std::move(hints);
        }
        // -1 selects none; other values are clamped to the items.
        void setRadioSelected(ControlId id, int index);
        // Lets a click on the selected item clear the selection, reported as index -1. Off by default.
        void setRadioAllowUncheck(ControlId id, bool allow) { m_radios.at(id).allowUncheck = allow; }
        // A disabled item is drawn grey and ignores the pointer; disabling the selected one selects none
        // without a report. `index` must not be negative.
        void setRadioItemEnabled(ControlId id, int index, bool enabled);
        [[nodiscard]] const std::vector<std::string>& radioItems(ControlId id) const {
            return m_radios.at(id).items;
        }
        [[nodiscard]] int radioSelected(ControlId id) const { return m_radios.at(id).selected; }

        // A dropdown (drop list): a bevel box with the selected item and an arrow button. A left press opens
        // the list under the box (kDropRows rows of 20 px at most, the wheel scrolls); a press or a drag over
        // rows only highlights, the release over a row of a press that began on a row chooses it once,
        // `dropChanges` reports it when it differs, and the list closes. A release elsewhere chooses nothing,
        // and a press elsewhere or Esc closes it without a choice. An open list is drawn and hit last, above
        // the whole tree. A disabled or empty dropdown does not open. The setters do not report. The box is
        // 20 high.
        static constexpr int kDropRows = 10;
        static constexpr int kDropRowHeight = 20;
        ControlId addDropdown(Box box, ControlId parent = kNoControl);
        void setDropdownItems(ControlId id, std::vector<DropItem> items);
        void setDropdownSelected(ControlId id, int index);
        // The text the box shows while no row is selected (Remake's default caption).
        void setDropdownEmptyCaption(ControlId id, std::string text) {
            m_drops.at(id).emptyCaption = std::move(text);
        }
        // The rows the open list shows before it scrolls, for this dropdown instead of kDropRows (at least
        // 1).
        void setDropdownMaxRows(ControlId id, int rows) { m_drops.at(id).maxRows = std::max(rows, 1); }
        [[nodiscard]] const std::vector<DropItem>& dropdownItems(ControlId id) const {
            return m_drops.at(id).items;
        }
        [[nodiscard]] int dropdownSelected(ControlId id) const { return m_drops.at(id).selected; }
        [[nodiscard]] bool dropdownOpen(ControlId id) const noexcept { return m_openDrop == id; }

        // A DropColumns (TKMDropColumns): a dropdown whose list is a column list. The box is a bevel with the
        // selected row's columns flagged in `showWhenClosed` (or the default caption) and a Height x Height
        // arrow button; a left press on it opens the list right-aligned under it (above with `dropUp`),
        // `min(dropCount, rows)` rows and the header high. A press on a row of the list selects it and
        // reports `dropChanges` (the row index) when the selection changed and the column triggers a change;
        // a press on a disabled cell selects nothing; a press on an enabled cell of a column that does not
        // trigger a change reports `dropCellClicks` (the row index and column). The wheel and the scroll bar
        // scroll, a press on the header reports `headerClicks`. With `autoClose` a press on a row, on the box
        // or elsewhere, and Esc, close the list, and a press elsewhere is swallowed. Without it the list
        // stays open and the rest of the tree stays live, only a press on the box closes it (the arrow shows
        // GUI 591 meanwhile), and Esc does nothing. Shares the one open-list slot with the dropdown: opening
        // one closes the other. An open list is drawn and hit last, above the whole tree. A disabled or empty
        // one does not open. The box is 20 high.
        ControlId addDropColumns(Box box, ControlId parent = kNoControl);
        [[nodiscard]] DropColumnsState& dropColumns(ControlId id) { return m_dropCols.at(id); }
        [[nodiscard]] const DropColumnsState& dropColumns(ControlId id) const { return m_dropCols.at(id); }
        [[nodiscard]] bool dropColumnsOpen(ControlId id) const noexcept { return m_openDrop == id; }
        void closeDropColumns(ControlId id) noexcept {
            if (m_openDrop == id) {
                m_openDrop = kNoControl;
            }
        }

        // A pop-up menu (TKMPopUpMenu), a short context list: rows of kPopUpRowHeight in Grey over a bevel
        // (back alpha 0.8), no header or scroll bar. The box is the control's own: set the width and the
        // texts with setPopUpMenuItems (the height follows, 20 per item), the position with openPopUpMenu
        // (window pixels of the top-left corner; the parent's offset is taken out). An open menu is drawn
        // and hit last, above the whole tree and the open dropdown list, and takes the pointer. Opening
        // clears the selection. The row under the pointer is selected while the left button is down with the
        // press inside the menu (in the drag mode also when the press began elsewhere, e.g. on the button
        // that opened it, and the pointer reaching a row reports `menuChoices`). ActOnMouseUp reports the row
        // under the pointer at the left release of a press that began inside. Any release closes the menu,
        // and a press outside closes it without a choice; both are swallowed, so no control below is clicked.
        static constexpr int kPopUpRowHeight = 20;
        ControlId addPopUpMenu(ControlId parent = kNoControl, PopUpMode mode = PopUpMode::ActOnMouseUp);
        void setPopUpMenuItems(ControlId id, std::vector<std::string> items, int width);
        void openPopUpMenu(ControlId id, int x, int y);
        void closePopUpMenu() noexcept { m_openPopUp = kNoControl; }
        [[nodiscard]] bool popUpMenuOpen(ControlId id) const noexcept { return m_openPopUp == id; }
        [[nodiscard]] int popUpMenuSelected(ControlId id) const { return m_popups.at(id).selected; }

        // A chart: a bevel with a grid, time and quantity axes, one polyline per line and a legend on the
        // right.
        ControlId addChart(Box box, ControlId parent = kNoControl);
        [[nodiscard]] ChartState& chart(ControlId id) { return m_charts.at(id); }

        // A minimap (TKMMinimapView): draws the renderer's dynamic image stretched over the box, then the
        // view rectangle's edges, and takes the pointer, so a modal above it blocks it by tree order and by
        // the modal rule. The image itself is the renderer's; the tree holds only the edges.
        ControlId addMinimap(Box box, ControlId parent = kNoControl);
        // The view rectangle's edge rectangles in logical pixels relative to the box, drawn in white until
        // the next call.
        void setMinimapEdges(ControlId id, std::vector<Box> edges) {
            m_minimapEdges.at(id) = std::move(edges);
        }

        // An edit field (TKMEdit): a bevel (edge 1, back 0.5) with the text in Control::font (Grey) at (+4,
        // +3), clipped to the box width less 8, in Control::textColor, grey while disabled. At most
        // kEditDefaultMax characters of the Text set until setEditLimits. A left press on an enabled edit
        // focuses it, a left press anywhere else unfocuses it; only one edit is focused. The focused edit
        // takes the frame's typed text, Backspace, Delete, the arrows (Ctrl: by word), Home and End (Shift
        // extends the selection) and Ctrl+A, C, X and V on the clipboard of Input; a press places the caret,
        // a drag selects, Shift+press extends, and the selection is a steel blue bar behind the text; Enter,
        // Esc, Tab and the F keys are left to the page or the modal. Focus ends when the edit is hidden or
        // disabled. The caret is a 3 px bar that blinks every kEditBlinkMs while focused, restarting on focus
        // and on every change of text or caret. The setters do not report; the box is at least 20 high.
        static constexpr std::size_t kEditDefaultMax = 256;
        static constexpr std::int64_t kEditBlinkMs = 500;
        ControlId addEdit(Box box, ControlId parent = kNoControl);
        void setEditLimits(ControlId id, std::size_t maxLength, AllowedChars allowed) {
            m_edits.at(id).setLimits(maxLength, allowed);
        }
        // Replaces the text (cut to the maximum) and puts the caret at its end.
        void setEditText(ControlId id, std::string text) { m_edits.at(id).setText(std::move(text)); }
        [[nodiscard]] const std::string& editText(ControlId id) const { return m_edits.at(id).text(); }
        // Focuses the edit if it is shown and enabled, else clears keyboard focus.
        void focusEdit(ControlId id);
        // Unfocuses the edit and memo and clears the memo selection.
        void clearFocus() noexcept;
        [[nodiscard]] ControlId focusedEdit() const noexcept { return m_focusEdit; }

        // A scrollable text box, wrapped to its width less the scroll bar and 8 px, with rowHeight in pixels.
        // Text selection is off by default.
        static constexpr int kMemoRowHeight = 20;
        ControlId addMemo(Box box, FontId font, ControlId parent = kNoControl,
                          int rowHeight = kMemoRowHeight);
        // Sets the text and scrolls to its top; the lines are counted here, so set the text only through it.
        // Lines made by a wrap start indented by 3 word spacings, not those after "|".
        void setMemoText(ControlId id, std::string text);
        // Appends `line` as a new line after "|" (and "[]" first, unless the text ends with one, so a colour
        // does not run into it). The view jumps to the bottom only when it was within 2 rows of the old end,
        // as Remake's chat memo does.
        void appendMemoLine(ControlId id, std::string_view line);
        // Scrolls the memo to its last rows.
        void scrollMemoDown(ControlId id);
        // Allows read-only text selection and copying. Disabling clears the memo's focus and selection.
        void setMemoSelectable(ControlId id, bool selectable);
        // The visible, enabled memo taking keyboard input, or kNoControl.
        [[nodiscard]] ControlId focusedMemo() const;

        [[nodiscard]] Control& control(ControlId id) { return m_controls[id]; }
        [[nodiscard]] const Control& control(ControlId id) const { return m_controls[id]; }

        // Top-left of the control in the window.
        [[nodiscard]] Box absoluteBox(ControlId id) const;

        // The UI scale of the frame (ui_scale.hpp): the pointer, in framebuffer pixels, is multiplied by 100
        // and divided by it (a percent) to reach the tree's logical pixels. 100 until set.
        void setPointerScale(int scale) noexcept { m_pointerScale = scale; }

        // Reads this frame's mouse. The pointer is in framebuffer pixels, divided by the pointer scale to the
        // UI's pixels (ADR-0010), truncated to whole ones. A click happens on the release of the left or
        // right button over the control the press began on; a disabled control cannot start a press, a lost
        // window focus cancels one. Middle button and presses begun elsewhere are ignored. A track bar is not
        // clicked: a left press in its bar strip sets the value, it follows the pointer while the button is
        // held and the pointer is in the strip, and the wheel over it steps by one (up raises); `changes`
        // lists the new values. The double-click window is measured on the UI's own real-time clock; the
        // overload takes the time in milliseconds so a test can drive it.
        [[nodiscard]] UiUpdate update(const platform::Input& input);
        [[nodiscard]] UiUpdate update(const platform::Input& input, std::int64_t nowMs);

        // Ends the hold of a button that repeats: no further clicks, and none at the release. For an owner
        // whose held button now acts on something else than at the press.
        void cancelHeldRepeat() noexcept { m_holdCancelled = m_pressed != kNoControl; }

        // The clock of the last update() in milliseconds; 0 before the first.
        [[nodiscard]] std::int64_t nowMs() const noexcept { return m_nowMs; }

        // The list the keyboard drives (Up, Down, PgUp, PgDn, Home, End move the selection, Enter activates
        // it); kNoControl for none. The owner sets it while its page is shown; pressing a memo clears it, as
        // the memo takes the focus.
        void setKeyList(ControlId id) noexcept { m_keyList = id; }

        // A modal popup: `root` is a panel. While it is set and shown, only its subtree is hit-tested, the
        // pointer is captured over the whole window, the key list is silent and `modalKey` reports Enter and
        // Esc; the subtree is drawn above the tree (under the open dropdown list and the hint bar). The owner
        // shows and hides `root` and clears the modal with it.
        void setModal(ControlId root) noexcept { m_modal = root; }
        void clearModal() noexcept { m_modal = kNoControl; }
        [[nodiscard]] ControlId modal() const noexcept { return m_modal; }
        // Whether a modal is set and shown, so only its subtree takes the pointer.
        [[nodiscard]] bool modalActive() const { return m_modal != kNoControl && shown(m_modal); }

        // Appends the tree to `list` in tree order and the hint bar last; `windowHeight` is the window's
        // height in pixels.
        void draw(render::UiDrawList& list, int windowHeight) const;

        // The control under the pointer after the last update, kNoControl if none; a press's control.
        [[nodiscard]] ControlId hovered() const noexcept { return m_hovered; }
        [[nodiscard]] ControlId pressed() const noexcept { return m_pressed; }

        // The hint bar's text: the hint of the hovered control while it is shown, empty when there is none or
        // hints are off. Off, hovering still highlights; only the bar stays empty.
        [[nodiscard]] std::string_view hintText() const noexcept;
        void setHintsEnabled(bool enabled) noexcept { m_hintsEnabled = enabled; }

    private:
        ControlId add(ControlKind kind, Box box, ControlId parent);
        void rebuildOrder();
        [[nodiscard]] bool shown(ControlId id) const;
        [[nodiscard]] bool inModal(ControlId id) const;
        [[nodiscard]] ControlId hitTest(int x, int y) const;
        [[nodiscard]] bool clickable(ControlId id) const;
        [[nodiscard]] int trackThumbWidth(const Control& c) const;
        [[nodiscard]] int trackValueAt(const Control& c, Box abs, int x) const;
        [[nodiscard]] static Box trackStrip(const Control& c, Box abs);
        void setTrackValue(ControlId id, int value, UiUpdate& result);
        void pointColumnList(ControlId id, int x, int y, bool press, UiUpdate& result);
        // The scroll bar part of a press or a drag on a list in `abs`; true while the held press is on the
        // bar.
        static bool pointListBar(ColumnListState& list, Box abs, int x, int y, bool press);
        void keyColumnList(ControlId id, const platform::Input& input, UiUpdate& result);
        void drawColumnList(render::UiDrawList& list, const ColumnListState& state, FontId font, Box abs,
                            bool focused, float backAlpha, bool headerHover = false) const;
        // One row's cells at (x, rowY) over `width`; only the columns `only` flags when it is given.
        // `hoverColumn` is the column under the pointer in this row, -1 none: its text takes the column's
        // hoverColor.
        void drawListCells(render::UiDrawList& list, const ColumnListState& state, FontId font,
                           const ListRow& row, int x, int rowY, int width, const std::vector<bool>* only,
                           int hoverColumn = -1, bool enabled = true) const;
        [[nodiscard]] int centredTextY(FontId font, std::string_view text, int top, int height) const;
        void drawDropColumns(render::UiDrawList& list, const Control& c, const DropColumnsState& state,
                             bool open, Box abs) const;
        void drawDropArrow(render::UiDrawList& list, bool enabled, render::UiSpriteId sprite, Box abs) const;
        [[nodiscard]] Box dropColumnsListBox(ControlId id) const;
        // Opens, scrolls, selects in and closes a DropColumns; called while one is open or hovered.
        void updateDropColumns(const platform::Input& input, int x, int y, UiUpdate& result);
        void drawRadio(render::UiDrawList& list, const Control& c, const RadioState& state, Box abs) const;
        // Whether (x, y) is on an item of a radio group: its row, up to the end of its caption.
        [[nodiscard]] bool radioContains(const Control& c, const RadioState& state, Box abs, int x,
                                         int y) const;
        void drawCheckbox(render::UiDrawList& list, const Control& c, Box abs) const;
        // One bevel square with its caption, the look radio items and checkboxes share.
        void drawCheckItem(render::UiDrawList& list, const Control& c, int x, int y, int width, bool checked,
                           const std::string& caption, bool enabled) const;
        void drawSwatch(render::UiDrawList& list, const data::Rgb8& color, Box box) const;
        void drawDropdown(render::UiDrawList& list, const Control& c, const DropState& state, Box abs) const;
        void drawChart(render::UiDrawList& list, const ChartState& state, Box abs) const;
        void drawMemo(render::UiDrawList& list, ControlId id, Box abs) const;
        [[nodiscard]] std::optional<TextLayout> memoLayout(const Control& c, Box abs,
                                                           bool trackCarets = false) const;
        void updateMemo(const platform::Input& input, bool listPress);
        void clearMemoFocus() noexcept;
        void keyMemo(const platform::Input& input, const TextLayout& layout, ControlId id);
        void recountMemoRows(const Control& c, ColumnListState& state) const;
        void drawDropList(render::UiDrawList& list) const;
        [[nodiscard]] Box dropListBox(ControlId id) const;
        void closeStaleDropdown();
        void updateEdit(const platform::Input& input);
        [[nodiscard]] std::size_t editCaretAt(ControlId id, int x) const;
        void drawEdit(render::UiDrawList& list, const Control& c, const EditBox& edit, bool focused,
                      Box abs) const;
        void updatePopUp(const platform::Input& input, int x, int y, UiUpdate& result);
        void drawPopUp(render::UiDrawList& list) const;
        void updateDropdown(const platform::Input& input, int x, int y, UiUpdate& result);
        void drawListScrollBar(render::UiDrawList& list, const ColumnListState& state, Box abs) const;

        // The clipped-cell hint of the list the pointer rests on, over everything else.
        void drawCellHint(render::UiDrawList& list) const;
        void drawControl(render::UiDrawList& list, ControlId id) const;
        void setDrawOrigin(ControlId id) const;
        // Top left of the page (root control) being drawn: button textures are anchored to it.
        mutable int m_drawOriginX = 0;
        mutable int m_drawOriginY = 0;
        void drawImage(render::UiDrawList& list, const Control& c, Box abs, bool hover) const;
        void drawButton(render::UiDrawList& list, const Control& c, Box abs, bool hover, bool down) const;
        void drawFlatButton(render::UiDrawList& list, const Control& c, Box abs, bool hover, bool down) const;
        void drawImageStack(render::UiDrawList& list, const Control& c, Box abs) const;
        void drawTrackBar(render::UiDrawList& list, const Control& c, Box abs) const;
        void drawBarCaption(render::UiDrawList& list, const Control& c, Box abs) const;
        void drawText(render::UiDrawList& list, FontId font, std::string_view text, int x, int y,
                      const TextOptions& options, int clipWidth = 0) const;

        UiAssets m_assets;
        std::vector<Control> m_controls;
        std::vector<ControlId> m_order; // draw order; hit-testing walks it backwards
        std::map<ControlId, ColumnListState> m_lists;
        std::map<ControlId, RadioState> m_radios;
        std::map<ControlId, DropState> m_drops;
        std::map<ControlId, DropColumnsState> m_dropCols;
        std::map<ControlId, ChartState> m_charts;
        std::map<ControlId, std::vector<Box>> m_minimapEdges;
        std::map<ControlId, EditBox> m_edits;
        ControlId m_focusEdit = kNoControl;
        struct MemoSelection {
            std::size_t anchor = 0;
            std::size_t caret = 0;
            bool dragging = false;
        };
        std::map<ControlId, MemoSelection> m_memoSelections;
        ControlId m_focusMemo = kNoControl;
        ControlId m_dragEdit = kNoControl; // the edit whose text a held left button is selecting
        std::int64_t m_blinkStartMs = 0;   // the caret is on at the start of every blink cycle
        std::map<ControlId, PopUpState> m_popups;
        ControlId m_openDrop = kNoControl;  // at most one list is open
        ControlId m_openPopUp = kNoControl; // at most one pop-up menu is open
        ControlId m_hovered = kNoControl;
        std::int64_t m_hoverSinceMs = 0; // when m_hovered last changed
        int m_pointerX = 0;              // the pointer in the tree's pixels at the last update
        int m_pointerY = 0;
        ControlId m_pressed = kNoControl;
        std::int64_t m_repeatAtMs = 0;         // when the held button that repeats clicks next
        bool m_repeated = false;               // the held press has already clicked by repeating
        bool m_holdCancelled = false;          // the held press of a button that repeats is to click no more
        ControlId m_wheelControl = kNoControl; // the control m_wheelCarry was collected over
        float m_wheelCarry = 0.0F;             // wheel movement short of a whole notch
        ControlId m_keyList = kNoControl;
        ControlId m_modal = kNoControl;
        platform::Clock m_clock;
        std::int64_t m_nowMs = 0;
        int m_pointerScale = 100;
        ControlId m_lastClickList = kNoControl; // the last row press, for the double-click
        int m_lastClickKey = kNoListKey;
        std::int64_t m_lastClickMs = 0;
        bool m_hintsEnabled = true;
        platform::MouseButton m_pressedButton = platform::MouseButton::Left;
    };

}
