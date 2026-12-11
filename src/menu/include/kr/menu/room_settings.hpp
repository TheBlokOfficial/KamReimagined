#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace kr::menu {

    enum class RoomSettingsEvent : std::uint8_t { None, Saved, ResetBans, AskReady };

    // The host's "Room settings" popup of the lobby: description and password edits, "remember this
    // password", reset bans, use the last password, ask to press Ready, OK and Cancel. It is modal while
    // open; Enter confirms and Esc cancels.
    class RoomSettings {
    public:
        // Builds the popup hidden as the last child of `page`.
        RoomSettings(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // Shows the popup with the description and password in the edits. "Use last known password" is
        // enabled only when `lastPassword` is not blank. No edit is focused and the remember checkbox keeps
        // its state from the previous opening.
        void open(ui::UiTree& tree, std::string_view description, std::string_view password,
                  std::string_view lastPassword);

        [[nodiscard]] bool isOpen() const noexcept { return m_open; }

        // Handles the clicks and the modal key while open. OK or Enter hides the popup and returns Saved (the
        // caller then reads description(), password() and remember()); Cancel or Esc hides it and returns
        // None. Reset bans and Ask to press Ready return their events and keep the popup open. Returns None
        // while closed.
        [[nodiscard]] RoomSettingsEvent update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const std::string& description(const ui::UiTree& tree) const {
            return tree.editText(m_description);
        }
        [[nodiscard]] const std::string& password(const ui::UiTree& tree) const {
            return tree.editText(m_password);
        }
        [[nodiscard]] bool remember(const ui::UiTree& tree) const;

        // Enables the "Ask to press Ready" button; it starts disabled.
        void setCanAskReady(ui::UiTree& tree, bool can) const;

    private:
        ui::ControlId m_root = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        ui::ControlId m_password = ui::kNoControl;
        ui::ControlId m_remember = ui::kNoControl;
        ui::ControlId m_resetBans = ui::kNoControl;
        ui::ControlId m_useLast = ui::kNoControl;
        ui::ControlId m_askReady = ui::kNoControl;
        ui::ControlId m_save = ui::kNoControl;
        ui::ControlId m_cancel = ui::kNoControl;
        std::string m_lastPassword;
        bool m_open = false;
    };

}
