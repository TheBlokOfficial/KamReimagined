#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/room_settings.hpp>
#include <kr/ui/popup.hpp>

#include <algorithm>
#include <cctype>
#include <utility>

namespace kr::menu {

    namespace {

        // Remake's layout: the popup panel sits at (362, 250) of the menu panel, its children are relative.
        constexpr int kPanelX = 362;
        constexpr int kPanelY = 250;
        constexpr int kWidth = 400;
        constexpr int kPanelHeight = 350;
        constexpr int kFormHeight = 343;
        constexpr int kDimExtent = 5000;
        constexpr int kFrameX = -20;
        constexpr int kFrameY = -75;
        constexpr int kFrameSize = 440;
        constexpr int kPad = 20;
        constexpr int kItemWidth = kWidth - 2 * kPad;
        constexpr int kLabelHeight = 20;
        constexpr int kButtonHeight = 30;
        constexpr int kHalfButtonWidth = (kWidth - 50) / 2;
        constexpr int kCancelX = kWidth / 2 + 10;
        constexpr std::size_t kDescriptionMax = 60;

        // Texts of the game's libx.
        constexpr std::uint32_t kResetBansText = 768;
        constexpr std::uint32_t kOkText = 550;
        constexpr std::uint32_t kCancelText = 551;
        constexpr std::uint32_t kDescriptionText = 552;
        constexpr std::uint32_t kPasswordText = 553;
        constexpr std::uint32_t kTitleText = 554;
        constexpr std::uint32_t kRememberText = 1096;
        constexpr std::uint32_t kUseLastText = 1097;
        constexpr std::uint32_t kAskReadyText = 1190;
        constexpr std::uint32_t kRememberHintText = 1592;

        bool isBlank(std::string_view text) {
            return std::all_of(text.begin(), text.end(),
                               [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
        }

    }

    RoomSettings::RoomSettings(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        m_root = tree.addPanel({kPanelX, kPanelY, kWidth, kPanelHeight}, page);
        tree.control(m_root).visible = false;
        tree.addBevel({-kDimExtent, -kDimExtent, 2 * kDimExtent, 2 * kDimExtent}, m_root);
        const ui::ControlId frame =
            tree.addImage({kFrameX, kFrameY, kFrameSize, kFrameSize}, tree.guiMain(15), m_root);
        tree.control(frame).anchors = {true, true, true, true};
        tree.addBevel({0, 0, kWidth, kFormHeight}, m_root);

        const auto label = [&](int y, std::uint32_t text) {
            tree.addLabel({kPad, y, kItemWidth, kLabelHeight}, texts.text(text), ui::FontId::Outline, m_root,
                          ui::TextAlign::Center);
        };
        label(10, kTitleText);
        label(50, kDescriptionText);
        m_description = tree.addEdit({kPad, 70, kItemWidth, kLabelHeight}, m_root);
        tree.setEditLimits(m_description, kDescriptionMax, ui::AllowedChars::Text);
        label(100, kPasswordText);
        m_password = tree.addEdit({kPad, 120, kItemWidth, kLabelHeight}, m_root);
        tree.setEditLimits(m_password, kMaxLobbyEditChars, ui::AllowedChars::Ansi7);

        m_remember =
            tree.addCheckbox({kPad, 153, kWidth - kPad, kButtonHeight}, texts.text(kRememberText), m_root);
        tree.control(m_remember).font = ui::FontId::Grey;
        tree.control(m_remember).hint = texts.text(kRememberHintText);

        m_resetBans =
            tree.addMenuButton({kPad, 180, kItemWidth, kButtonHeight}, texts.text(kResetBansText), m_root);
        m_useLast =
            tree.addMenuButton({kPad, 220, kItemWidth, kButtonHeight}, texts.text(kUseLastText), m_root);
        m_askReady =
            tree.addMenuButton({kPad, 260, kItemWidth, kButtonHeight}, texts.text(kAskReadyText), m_root);
        tree.control(m_askReady).enabled = false;
        m_save =
            tree.addMenuButton({kPad, 300, kHalfButtonWidth, kButtonHeight}, texts.text(kOkText), m_root);
        m_cancel = tree.addMenuButton({kCancelX, 300, kHalfButtonWidth, kButtonHeight},
                                      texts.text(kCancelText), m_root);
    }

    void RoomSettings::open(ui::UiTree& tree, std::string_view description, std::string_view password,
                            std::string_view lastPassword) {
        m_lastPassword = std::string(lastPassword);
        tree.setEditText(m_description, std::string(description));
        tree.setEditText(m_password, std::string(password));
        tree.control(m_useLast).enabled = !isBlank(m_lastPassword);
        ui::showPopup(tree, m_root);
        m_open = true;
    }

    RoomSettingsEvent RoomSettings::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        if (!m_open) {
            return RoomSettingsEvent::None;
        }
        bool save = update.modalKey == ui::ModalKey::Confirm;
        bool cancel = update.modalKey == ui::ModalKey::Cancel;
        RoomSettingsEvent event = RoomSettingsEvent::None;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            save = save || click.control == m_save;
            cancel = cancel || click.control == m_cancel;
            if (click.control == m_useLast) {
                tree.setEditText(m_password, m_lastPassword);
            } else if (click.control == m_resetBans) {
                event = RoomSettingsEvent::ResetBans;
            } else if (click.control == m_askReady) {
                event = RoomSettingsEvent::AskReady;
            }
        }
        if (save || cancel) {
            ui::hidePopup(tree, m_root);
            m_open = false;
            return save ? RoomSettingsEvent::Saved : RoomSettingsEvent::None;
        }
        return event;
    }

    bool RoomSettings::remember(const ui::UiTree& tree) const {
        return tree.control(m_remember).value != 0;
    }

    void RoomSettings::setCanAskReady(ui::UiTree& tree, bool can) const {
        tree.control(m_askReady).enabled = can;
    }

}
