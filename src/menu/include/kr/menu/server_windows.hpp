#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace kr::menu {

    // The port field text for what the player typed: the typed port when parsePort accepts it, else the
    // default port, as decimal digits. The page writes it back into the field before using it.
    [[nodiscard]] std::string portFieldText(std::string_view typed);

    // The room number typed in the Find window: decimal digits give the number; empty, non-numeric or too
    // large text gives -1, "any room".
    [[nodiscard]] int roomFromText(std::string_view typed);

    enum class ServerWindow : std::uint8_t { Create, Find, Password };

    // What a window reports for the frame. Closed, PasswordOk and PasswordCancel have already closed the
    // window; the Host events and Connect leave it to the page, which reads the fields.
    enum class WindowEvent : std::uint8_t {
        None,
        HostLocal,
        HostInternet,
        Connect,
        PasswordOk,
        PasswordCancel,
        Closed
    };

    // The three popup windows of the multiplayer server list: Create Server, Find Server (join by address)
    // and Password. Each is a modal form over the page, hidden until opened, and at most one is open.
    class ServerWindows {
    public:
        ServerWindows(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

        // Shows `window` as the tree's modal. The Password window's field starts empty.
        void open(ui::UiTree& tree, ServerWindow window);
        // Hides the open window, if any, and releases the modal.
        void close(ui::UiTree& tree);
        [[nodiscard]] bool isOpen() const noexcept { return m_open != kNoWindow; }

        // Greys the buttons that must not be pressed while a connection attempt runs: the Create buttons,
        // Find's Connect and Cancel.
        void setBusy(ui::UiTree& tree, bool busy);

        // Reads this frame's clicks and the modal's Enter and Esc. Enter does the Password window's Join or
        // the Find window's Connect and nothing in the Create window; Esc closes the open window, with the
        // Password window's Cancel meaning. Does nothing while no window is open.
        [[nodiscard]] WindowEvent update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const std::string& serverName(const ui::UiTree& tree) const;
        [[nodiscard]] const std::string& serverPort(const ui::UiTree& tree) const;
        [[nodiscard]] const std::string& findAddress(const ui::UiTree& tree) const;
        [[nodiscard]] const std::string& findPort(const ui::UiTree& tree) const;
        [[nodiscard]] const std::string& findRoom(const ui::UiTree& tree) const;
        [[nodiscard]] const std::string& password(const ui::UiTree& tree) const;
        // Fills the Create and Find fields from the remembered values; the player name is not one of them.
        void setFields(ui::UiTree& tree, const data::MenuMemory& memory);
        void setServerPort(ui::UiTree& tree, std::string text);
        void setFindPort(ui::UiTree& tree, std::string text);

    private:
        static constexpr int kNoWindow = -1; // m_open when no window is shown

        [[nodiscard]] ui::ControlId root(ServerWindow window) const noexcept;

        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_find = ui::kNoControl;
        ui::ControlId m_password = ui::kNoControl;
        ui::ControlId m_serverName = ui::kNoControl;
        ui::ControlId m_serverPort = ui::kNoControl;
        ui::ControlId m_createLocal = ui::kNoControl;
        ui::ControlId m_createInternet = ui::kNoControl;
        ui::ControlId m_createCancel = ui::kNoControl;
        ui::ControlId m_findAddress = ui::kNoControl;
        ui::ControlId m_findPort = ui::kNoControl;
        ui::ControlId m_findRoom = ui::kNoControl;
        ui::ControlId m_connect = ui::kNoControl;
        ui::ControlId m_findCancel = ui::kNoControl;
        ui::ControlId m_passwordEdit = ui::kNoControl;
        ui::ControlId m_passwordOk = ui::kNoControl;
        ui::ControlId m_passwordCancel = ui::kNoControl;
        int m_open = kNoWindow; // a ServerWindow, or kNoWindow
    };

}
