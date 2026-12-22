#include <kr/ui/army_panel.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <string>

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

        // The join page replaces the army controls from y = kArmyPanelY (Remake: panel at (0, 160)).
        constexpr Box kJoinLabelBox{0, kArmyPanelY + 30, kArmyPageWidth, 65};
        constexpr Box kJoinCancelBox{0, kArmyPanelY + 95, kArmyPageWidth, 30};
        constexpr std::uint32_t kJoinSelectText = 166;  // TX_ARMY_JOIN_SELECT
        constexpr std::uint32_t kJoinCancelText = 167;  // TX_ARMY_JOIN_CANCEL
        constexpr std::uint32_t kConditionText = 157;   // TX_UNIT_CONDITION
        constexpr std::uint32_t kScrollHintText = 1186; // TX_UNIT_SCROLL_HINT
        constexpr std::int32_t kStackSprite = 43;
        constexpr std::int32_t kStackHighlightedSprite = 50;
        // The editor's controls.
        constexpr Box kConditionMinusBox{65, 76, 18, 22};
        constexpr Box kConditionDefaultBox{84, 76, 78, 22};
        constexpr Box kConditionPlusBox{163, 76, 18, 22};
        constexpr int kGroupAmountY = kArmyPanelY + 138;
        constexpr int kUnitAmountY = 145; // under the unit picture

        bool isRightButton(platform::MouseButton button, const platform::Modifiers& modifiers) noexcept {
            return button == platform::MouseButton::Right ||
                   (button == platform::MouseButton::Left && modifiers.alt);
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
        case ArmyButton::Feed:
            return model.acceptsOrders;
        case ArmyButton::FewerRows:
        case ArmyButton::MoreRows:
            return model.acceptsOrders && model.memberCount > 1;
        case ArmyButton::Storm:
            return model.acceptsStorm;
        case ArmyButton::Split:
            return model.acceptsOrders && model.memberCount > 1;
        case ArmyButton::Join:
            return model.acceptsOrders; // the sim refuses a link that does not fit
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

    ArmyPanel::ArmyPanel(UiTree& tree, const data::LocalizedTexts& texts, ControlId parent) {
        m_page = addSidePage(tree, {0, 0, kArmyPageWidth, kArmyPanelY + 172}, parent);
        m_flag = tree.addImage(kFlagBox, render::kNoUiSprite, m_page);
        m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
        m_scroll = tree.addImage(kScrollBox, render::kNoUiSprite, m_page);
        tree.control(m_scroll).interactive = true; // hover lift and the click that centres the camera
        tree.control(m_scroll).hoverLift = 0.1F;   // Remake lights the unit portrait only a little
        tree.control(m_scroll).hint = texts.text(kScrollHintText);
        m_conditionLabel = tree.addLabel(kConditionLabelBox, texts.text(kConditionText), FontId::Grey, m_page,
                                         TextAlign::Center);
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
        m_count = tree.addLabel(kCountBox, {}, FontId::Outline, m_page, TextAlign::Center);
        m_joinLabel = tree.addLabel(kJoinLabelBox, texts.text(kJoinSelectText), FontId::Outline, m_page,
                                    TextAlign::Center);
        m_joinCancel = tree.addButton(kJoinCancelBox, render::kNoUiSprite, m_page);
        tree.control(m_joinCancel).text = texts.text(kJoinCancelText);
        const auto addStep = [&tree, this](const Box& box, const char* sign) {
            const ControlId id = tree.addButton(box, render::kNoUiSprite, m_page);
            tree.control(id).text = sign;
            return id;
        };
        m_conditionMinus = addStep(kConditionMinusBox, "-");
        m_conditionDefault = addStep(kConditionDefaultBox, "");
        m_conditionPlus = addStep(kConditionPlusBox, "+");
        m_amountLabel =
            tree.addLabel({0, 0, kArmyPageWidth, 15}, {}, FontId::Grey, m_page, TextAlign::Center);
        m_amountNumber = tree.addLabel({60, 0, 60, 15}, {}, FontId::Grey, m_page, TextAlign::Center);
        m_amountMinus = addStep({30, 0, 28, 20}, "-");
        m_amountPlus = addStep({122, 0, 28, 20}, "+");
    }

    void ArmyPanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void ArmyPanel::apply(UiTree& tree, const data::LocalizedTexts& texts, const GroupPanelModel* model,
                          int flagFrame) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        Control& flag = tree.control(m_flag);
        flag.sprite = tree.assets().atlas.flag(flagFrame);
        flag.teamColor = model->teamColor;
        flag.interactive = true; // the hint needs the pointer
        flag.hint = ownerHint(texts, model->ownerName);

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
            Control& control = tree.control(button(spec.kind));
            const bool shapes = spec.kind == ArmyButton::RotateLeft || spec.kind == ArmyButton::RotateRight ||
                                spec.kind == ArmyButton::FewerRows || spec.kind == ArmyButton::MoreRows;
            const bool edited = model->editFormation && shapes;
            control.enabled = edited || armyButtonEnabled(spec.kind, *model);
            control.visible = model->showArmy && (model->showOrders || edited) && !model->joining;
        }
        tree.control(m_conditionLabel).visible = model->showCondition;
        tree.control(m_bar).visible = model->showCondition;
        tree.control(m_activity).visible = model->showArmy && model->showOrders;
        tree.control(m_stack).visible = model->showArmy && !model->joining;
        tree.control(m_count).visible = model->showArmy && !model->joining;
        tree.control(m_joinLabel).visible = model->showArmy && model->joining;
        tree.control(m_joinCancel).visible = model->showArmy && model->joining;
        Control& stack = tree.control(m_stack);
        stack.count = model->memberCount;
        stack.columns = std::max(1, model->unitsPerRow);
        stack.highlight = stack.columns / 2;
        tree.control(m_count).text = std::to_string(model->memberCount);
        for (const ControlId id : {m_conditionMinus, m_conditionDefault, m_conditionPlus}) {
            tree.control(id).visible = model->editCondition;
        }
        if (model->editCondition) {
            Control& reset = tree.control(m_conditionDefault);
            reset.text = texts.text(model->defaultText);
            reset.enabled = !model->atDefault;
        }
        for (const ControlId id : {m_amountLabel, m_amountNumber, m_amountMinus, m_amountPlus}) {
            tree.control(id).visible = model->amount.has_value();
        }
        if (model->amount) {
            const int y = model->showArmy ? kGroupAmountY : kUnitAmountY;
            Control& caption = tree.control(m_amountLabel);
            caption.text = texts.text(model->amountText);
            caption.box.y = y;
            Control& number = tree.control(m_amountNumber);
            number.text = std::to_string(*model->amount);
            number.box.y = y + 21;
            tree.control(m_amountMinus).box.y = y + 18;
            tree.control(m_amountPlus).box.y = y + 18;
        }
    }

    std::optional<ArmyAction> ArmyPanel::actionOf(const UiClick& click) const noexcept {
        for (const ArmyButtonSpec& spec : kArmyButtons) {
            if (click.control == button(spec.kind)) {
                return ArmyAction{spec.kind, click.button, click.modifiers};
            }
        }
        return std::nullopt;
    }

    bool ArmyPanel::isJoinCancel(const UiClick& click) const noexcept {
        return click.control == m_joinCancel;
    }

}
