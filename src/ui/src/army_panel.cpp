#include <kr/ui/army_panel.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace kr::ui {

    namespace {

        // The common part of the page (gui-unit-panel.md Q1), relative to the page.
        constexpr Box kFlagBox{0, 19, 20, 13};
        constexpr Box kNameBox{0, 16, kArmyPageWidth, 30};
        constexpr Box kScrollBox{0, 38, 54, 100};
        constexpr Box kConditionLabelBox{65, 40, 116, 30};
        constexpr Box kConditionBarBox{65, 55, 116, 15};
        constexpr Box kActivityBox{65, 80, 116, 60};
        // The formation preview and the member count over it, in the army panel's middle row.
        constexpr Box kStackBox{62, kArmyPanelY + 92, 56, 40};
        constexpr Box kCountBox{62, kArmyPanelY + 106, 56, 20};

        constexpr std::uint32_t kConditionText = 157;       // TX_UNIT_CONDITION
        constexpr std::uint32_t kPlayerFlagHintText = 1113; // TX_PLAYER_FLAG_HINT, "Owner: %s"
        constexpr std::int32_t kStackSprite = 43;
        constexpr std::int32_t kStackHighlightedSprite = 50;

        bool isRightButton(platform::MouseButton button, const platform::Modifiers& modifiers) noexcept {
            return button == platform::MouseButton::Right ||
                   (button == platform::MouseButton::Left && modifiers.alt);
        }

        // A text that names its key itself (split's "Separate troop (%s) ... (Ctrl + %s)") gets the key in
        // place of every %s; any other gets the ` ('<key>')` suffix.
        std::string hintWithKey(std::string text, char key) {
            constexpr std::string_view kSlot = "%s";
            bool named = false;
            for (std::size_t at = text.find(kSlot); at != std::string::npos; at = text.find(kSlot, at + 1)) {
                text.replace(at, kSlot.size(), 1, key);
                named = true;
            }
            if (!named) {
                text += std::string(" ('") + key + "')";
            }
            return text;
        }

    }

    int armyMultiplier(platform::MouseButton button, const platform::Modifiers& modifiers) noexcept {
        if (button != platform::MouseButton::Left && button != platform::MouseButton::Right) {
            return 0;
        }
        // Alt + left becomes the right button, and with the right button Remake drops Alt.
        const bool right = isRightButton(button, modifiers);
        if (modifiers.shift) {
            return right ? 125 : 25;
        }
        return right ? 5 : 1;
    }

    int armyRotationSteps(platform::MouseButton button, const platform::Modifiers& modifiers) noexcept {
        if (modifiers.shift) {
            return 4;
        }
        return isRightButton(button, modifiers) ? 2 : 1;
    }

    bool armyButtonEnabled(ArmyButton button, const GroupPanelModel& model) noexcept {
        switch (button) {
        case ArmyButton::Stop:
        case ArmyButton::RotateLeft:
        case ArmyButton::RotateRight:
            return model.acceptsOrders;
        case ArmyButton::FewerRows:
        case ArmyButton::MoreRows:
            return model.acceptsOrders && model.memberCount > 1;
        case ArmyButton::Storm:
            return model.acceptsStorm;
        case ArmyButton::Split:
        case ArmyButton::Join:
        case ArmyButton::Feed:
        case ArmyButton::Count:
            break;
        }
        return false;
    }

    std::optional<ArmyAction> armyKeyAction(const platform::Input& input, const GroupPanelModel& model) {
        for (const ArmyButtonSpec& spec : kArmyButtons) {
            if (input.wasPressed(spec.key) && armyButtonEnabled(spec.kind, model)) {
                return ArmyAction{spec.kind, platform::MouseButton::Left, input.modifiersAtPress(spec.key)};
            }
        }
        return std::nullopt;
    }

    ArmyPanel::ArmyPanel(UiTree& tree, const data::LocalizedTexts& texts) {
        m_page = tree.addPanel({0, 0, kArmyPageWidth, kArmyPanelY + 172});
        tree.control(m_page).visible = false;
        m_flag = tree.addImage(kFlagBox, render::kNoUiSprite, m_page);
        m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page);
        tree.control(m_name).align = TextAlign::Center;
        m_scroll = tree.addImage(kScrollBox, render::kNoUiSprite, m_page);
        const ControlId conditionLabel =
            tree.addLabel(kConditionLabelBox, texts.text(kConditionText), FontId::Grey, m_page);
        tree.control(conditionLabel).align = TextAlign::Center;
        m_bar = tree.addPercentBar(kConditionBarBox, m_page);
        m_activity = tree.addLabel(kActivityBox, {}, FontId::Grey, m_page);
        tree.control(m_activity).wrap = true;
        for (const ArmyButtonSpec& spec : kArmyButtons) {
            const ControlId id = tree.addButton(spec.box, tree.gui(spec.sprite), m_page);
            tree.control(id).hint = hintWithKey(texts.text(spec.hintText), spec.keyName);
            m_buttons[static_cast<std::size_t>(spec.kind)] = id;
        }
        m_stack =
            tree.addImageStack(kStackBox, tree.gui(kStackSprite), tree.gui(kStackHighlightedSprite), m_page);
        m_count = tree.addLabel(kCountBox, {}, FontId::Outline, m_page);
        tree.control(m_count).align = TextAlign::Center;
    }

    void ArmyPanel::place(UiTree& tree, int x, int y) const {
        Box& box = tree.control(m_page).box;
        box.x = x;
        box.y = y;
    }

    void ArmyPanel::apply(UiTree& tree, const data::LocalizedTexts& texts, const GroupPanelModel* model,
                          int flagFrame) const {
        tree.control(m_page).visible = model != nullptr;
        if (model == nullptr) {
            return;
        }
        Control& flag = tree.control(m_flag);
        flag.sprite = tree.assets().atlas.flag(flagFrame);
        flag.teamColor = model->teamColor;
        flag.interactive = true; // the hint needs the pointer
        flag.hint = texts.text(kPlayerFlagHintText);
        if (const std::size_t at = flag.hint.find("%s"); at != std::string::npos) {
            flag.hint.replace(at, 2, model->ownerName);
        }

        const std::string name = texts.text(model->unitNameText);
        Control& nameLabel = tree.control(m_name);
        nameLabel.text = name;
        const UiFont& font = tree.assets().fonts[static_cast<std::size_t>(FontId::Outline)];
        const int width = font.font != nullptr ? measureText(*font.font, font.atlasSet, name).width : 0;
        nameLabel.box.x = unitNameOffset(width);

        Control& scroll = tree.control(m_scroll);
        scroll.sprite = tree.gui(model->scrollSprite);
        scroll.teamColor = model->teamColor;
        tree.control(m_bar).percent = model->condition;
        tree.control(m_activity).text = texts.text(model->activityText);

        for (const ArmyButtonSpec& spec : kArmyButtons) {
            tree.control(button(spec.kind)).enabled = armyButtonEnabled(spec.kind, *model);
        }
        Control& stack = tree.control(m_stack);
        stack.count = model->memberCount;
        stack.columns = std::max(1, model->unitsPerRow);
        stack.highlight = stack.columns / 2;
        tree.control(m_count).text = std::to_string(model->memberCount);
    }

    std::optional<ArmyAction> ArmyPanel::actionOf(const UiClick& click) const noexcept {
        for (const ArmyButtonSpec& spec : kArmyButtons) {
            if (click.control == button(spec.kind)) {
                return ArmyAction{spec.kind, click.button, click.modifiers};
            }
        }
        return std::nullopt;
    }

}
