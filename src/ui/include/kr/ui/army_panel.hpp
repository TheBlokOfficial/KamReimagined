#pragma once

#include <kr/data/color.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/platform/input.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace kr::ui {

    // The group (army) page of the side panel (ADR-0010 points 1 and 8, docs/research/kam-remake/
    // gui-unit-panel.md Q1-Q2). The page knows only a model of what to show and returns the actions the
    // player asks for; `game` fills the model from the world and turns actions into commands.

    // The buttons of the page; the order is the order they are created in.
    enum class ArmyButton : std::uint8_t {
        Stop,
        RotateLeft,
        Storm,
        RotateRight,
        FewerRows,
        MoreRows,
        Split,
        Join,
        Feed,
        Count
    };
    inline constexpr std::size_t kArmyButtonCount = static_cast<std::size_t>(ArmyButton::Count);

    // A button asked for: a click, or a key press (a key counts as the left button).
    struct ArmyAction {
        ArmyButton kind = ArmyButton::Stop;
        platform::MouseButton button = platform::MouseButton::Left;
        platform::Modifiers modifiers;
    };

    // What the page shows. Texts are ids of the localized texts, resolved by the page.
    struct GroupPanelModel {
        std::optional<data::Rgb8> teamColor; // the owner's flag colour: the flag and the scroll
        std::uint32_t unitNameText = 0;      // type of the shown member
        std::int32_t scrollSprite = 0;       // GUI.rxx number of that type's scroll; 0: no picture
        std::uint32_t activityText = 0;
        std::string ownerName;        // composed by the caller; the flag's hint is "Owner: <ownerName>"
        float condition = 0.0F;       // 0..1 of the shown member
        std::string conditionCaption; // written in the condition bar, none when empty
        std::int32_t memberCount = 0;
        std::int32_t unitsPerRow = 1;
        // The group belongs to the local hand and takes the player's orders (acceptsGroupOrder).
        bool acceptsOrders = false;
        // acceptsOrders and the group may storm now (acceptsStorm: a type that may storm, not in a fight, not
        // within the run time of the last storm order).
        bool acceptsStorm = false;
        // False for a single citizen: only the flag, name, scroll and condition show (Remake's unit page).
        bool showArmy = true;
        // False: no order buttons and no activity; the formation and member count of a group still show.
        bool showOrders = true;
        // False: no condition label and bar.
        bool showCondition = true;
        // The join mode: the army controls give way to the "Select group" label and Cancel (Remake's join
        // page).
        bool joining = false;
        // The editor's controls; a match leaves them out.
        // The editor's arrangement, packed from the top: the flag beside the name, the picture with the
        // condition beside it, then the turn and column buttons around the formation and the member count.
        // A panel shown once this way keeps it, so it serves no match afterwards.
        bool editorLayout = false;
        // Minus, default and plus under the condition bar; atDefault disables the default button.
        bool editCondition = false;
        bool atDefault = false;
        // The turn and column buttons, enabled although showOrders is false.
        bool editFormation = false;
        // Set: a caption over a minus button, this number and a plus button (a group's size, a shoal's
        // fish). Shown in the editor's arrangement only.
        std::optional<std::int32_t> amount{};
        std::uint32_t amountText = 0;  // the caption
        std::uint32_t defaultText = 0; // the default button's caption
    };

    // Where a button sits on the page (relative to the page's origin), its icon, hint text and key.
    struct ArmyButtonSpec {
        ArmyButton kind;
        Box box;
        std::int32_t sprite;    // GUI.rxx number
        std::uint32_t hintText; // Remake text id
        platform::Key key;      // the shortcut
        char keyName;           // as the hint shows it: H , . = - X S L F
    };

    // The page is 180 px wide. The army panel starts 160 px below its top; its grid is 56 x 40 with a
    // 62 x 46 step and the last row 34 px tall. GoTo and Attack are hidden in Remake, so Stop is alone in
    // the top row.
    inline constexpr int kArmyPageWidth = 180;
    inline constexpr int kArmyPanelY = 160;
    inline constexpr std::array<ArmyButtonSpec, kArmyButtonCount> kArmyButtons{{
        {ArmyButton::Stop, {62, kArmyPanelY, 56, 40}, 26, 622, platform::Key::H, 'H'},
        {ArmyButton::RotateLeft, {0, kArmyPanelY + 46, 56, 40}, 23, 158, platform::Key::Comma, ','},
        {ArmyButton::Storm, {62, kArmyPanelY + 46, 56, 40}, 28, 163, platform::Key::X, 'X'},
        {ArmyButton::RotateRight, {124, kArmyPanelY + 46, 56, 40}, 24, 159, platform::Key::Period, '.'},
        {ArmyButton::FewerRows, {0, kArmyPanelY + 92, 56, 40}, 33, 165, platform::Key::Minus, '-'},
        {ArmyButton::MoreRows, {124, kArmyPanelY + 92, 56, 40}, 32, 164, platform::Key::Equal, '='},
        {ArmyButton::Split, {0, kArmyPanelY + 138, 56, 34}, 31, 624, platform::Key::S, 'S'},
        {ArmyButton::Join, {62, kArmyPanelY + 138, 56, 34}, 30, 623, platform::Key::L, 'L'},
        {ArmyButton::Feed, {124, kArmyPanelY + 138, 56, 34}, 29, 162, platform::Key::F, 'F'},
    }};

    [[nodiscard]] constexpr const ArmyButtonSpec& armyButtonSpec(ArmyButton button) noexcept {
        return kArmyButtons[static_cast<std::size_t>(button)];
    }

    // The unit name label's offset in the 180 px page for a text `textWidth` wide in fntOutline: it keeps
    // the text off the flag (gui-unit-panel.md Q1).
    [[nodiscard]] constexpr int unitNameOffset(int textWidth) noexcept {
        if (textWidth <= 140) {
            return 0;
        }
        if (textWidth <= 160) {
            return 20;
        }
        return 180 - textWidth > 0 ? 180 - textWidth : 0;
    }

    // Units per row added or removed per click (Remake's GetMultiplicator with step 5): Ctrl is ignored and
    // Alt + left is the right button and Alt + right stays right; then left 1, right 5, Shift + left 25,
    // Shift + right 125, the middle button 0.
    [[nodiscard]] int armyMultiplier(platform::MouseButton button,
                                     const platform::Modifiers& modifiers) noexcept;

    // Rotation steps of 45 degrees per click: 4 with Shift, else 2 with the right button or Alt + left,
    // else 1.
    [[nodiscard]] int armyRotationSteps(platform::MouseButton button,
                                        const platform::Modifiers& modifiers) noexcept;

    // Every army button but Storm follows acceptsOrders (Split and the rows also need more than one member).
    [[nodiscard]] bool armyButtonEnabled(ArmyButton button, const GroupPanelModel& model) noexcept;

    // The shortcut pressed this frame whose button is enabled, as a left-button action with the modifiers
    // of the key press (Shift = Shift + left, Alt = right). The main-block `=` and `-` only: the keypad's
    // are other keys.
    [[nodiscard]] std::optional<ArmyAction> armyKeyAction(const platform::Input& input,
                                                          const GroupPanelModel& model);

    // The controls of the page in a UiTree. Holds only control ids, so the tree may be moved.
    class ArmyPanel {
    public:
        // An empty page, to be replaced by one built when its place in the tree's draw order comes.
        ArmyPanel() = default;
        // Adds the page (hidden) to `tree`, inside `parent` when one is given (see addSidePage). Hints are
        // the button's text and ` ('<key>')`, or the text with the key in place of its %s (split's hint
        // names the key twice).
        ArmyPanel(UiTree& tree, const data::LocalizedTexts& texts, ControlId parent = kNoControl);

        // Puts the page's origin at (x, y) of the window.
        void place(UiTree& tree, int x, int y) const;

        // Shows `model` with flag frame `flagFrame` (0..kUiFlagCount - 1); no model hides the page.
        void apply(UiTree& tree, const data::LocalizedTexts& texts, const GroupPanelModel* model,
                   int flagFrame) const;

        [[nodiscard]] std::optional<ArmyAction> actionOf(const UiClick& click) const noexcept;
        // The click is on the join page's Cancel button.
        [[nodiscard]] bool isJoinCancel(const UiClick& click) const noexcept;

        [[nodiscard]] ControlId page() const noexcept { return m_page; }
        [[nodiscard]] ControlId button(ArmyButton kind) const noexcept {
            return m_buttons[static_cast<std::size_t>(kind)];
        }
        [[nodiscard]] ControlId unitName() const noexcept { return m_name; }
        // The unit picture: a click on it centres the camera on the shown unit (TX_UNIT_SCROLL_HINT).
        [[nodiscard]] ControlId scroll() const noexcept { return m_scroll; }
        [[nodiscard]] ControlId flag() const noexcept { return m_flag; }

        [[nodiscard]] ControlId conditionMinus() const noexcept { return m_conditionMinus; }
        [[nodiscard]] ControlId conditionDefault() const noexcept { return m_conditionDefault; }
        [[nodiscard]] ControlId conditionPlus() const noexcept { return m_conditionPlus; }
        [[nodiscard]] ControlId amountMinus() const noexcept { return m_amountMinus; }
        [[nodiscard]] ControlId amountPlus() const noexcept { return m_amountPlus; }

    private:
        // Moves the shown controls to the editor's places; `nameWidth` is the unit name's, in pixels.
        void arrangeForEditor(UiTree& tree, const GroupPanelModel& model, int nameWidth) const;

        ControlId m_conditionMinus = kNoControl;
        ControlId m_conditionDefault = kNoControl;
        ControlId m_conditionPlus = kNoControl;
        ControlId m_amountLabel = kNoControl;
        ControlId m_amountNumber = kNoControl;
        ControlId m_amountMinus = kNoControl;
        ControlId m_amountPlus = kNoControl;
        ControlId m_page = kNoControl;
        ControlId m_flag = kNoControl;
        ControlId m_name = kNoControl;
        ControlId m_scroll = kNoControl;
        ControlId m_conditionLabel = kNoControl;
        ControlId m_bar = kNoControl;
        ControlId m_activity = kNoControl;
        ControlId m_stack = kNoControl;
        ControlId m_count = kNoControl;
        ControlId m_joinLabel = kNoControl;
        ControlId m_joinCancel = kNoControl;
        std::array<ControlId, kArmyButtonCount> m_buttons{};
    };

}
