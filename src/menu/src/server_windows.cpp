#include <kr/menu/lobby_chat.hpp>
#include <kr/menu/server_port.hpp>
#include <kr/menu/server_windows.hpp>
#include <kr/ui/popup.hpp>

#include <charconv>
#include <utility>

namespace kr::menu {

    namespace {

        // The three forms share one box on the 1024 x 768 menu page.
        constexpr ui::Box kFormBox{362, 250, 320, 300};
        constexpr int kFieldX = 20;
        constexpr int kFieldWidth = 280;
        constexpr int kRowHeight = 20;
        constexpr int kButtonHeight = 30;

        constexpr const char* kDefaultServerName = "KaM Reimagined Server";
        constexpr const char* kDefaultAddress = "127.0.0.1";
        constexpr const char* kDefaultRoom = "0";

        // Texts of the game's libx.
        constexpr std::uint32_t kCreateHeaderText = 503;
        constexpr std::uint32_t kServerNameText = 504;
        constexpr std::uint32_t kPortText = 505;
        constexpr std::uint32_t kCreateLocalText = 506;
        constexpr std::uint32_t kCreateInternetText = 507;
        constexpr std::uint32_t kCreateCancelText = 508;
        constexpr std::uint32_t kFindHeaderText = 510;
        constexpr std::uint32_t kAddressText = 511;
        constexpr std::uint32_t kFindPortText = 512;
        constexpr std::uint32_t kRoomText = 513;
        constexpr std::uint32_t kConnectText = 514;
        constexpr std::uint32_t kFindCancelText = 515;
        constexpr std::uint32_t kPasswordHeaderText = 516;
        constexpr std::uint32_t kPasswordText = 517;
        constexpr std::uint32_t kJoinText = 525;

        constexpr std::size_t kServerNameMax = 256;

        std::string trimmed(std::string_view text) {
            const std::size_t first = text.find_first_not_of(' ');
            if (first == std::string_view::npos) {
                return {};
            }
            return std::string(text.substr(first, text.find_last_not_of(' ') - first + 1));
        }

    }

    std::string portFieldText(std::string_view typed) {
        return std::to_string(parsePort(typed).value_or(kDefaultServerPort));
    }

    int roomFromText(std::string_view typed) {
        const std::string text = trimmed(typed);
        int room = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), room);
        return error == std::errc() && end == text.data() + text.size() && room >= 0 ? room : -1;
    }

    ServerWindows::ServerWindows(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        const auto label = [&](ui::ControlId parent, ui::Box box, std::uint32_t id, ui::TextAlign align) {
            tree.addLabel(box, texts.text(id), ui::FontId::Outline, parent, align);
        };
        const auto button = [&](ui::ControlId parent, ui::Box box, std::uint32_t id) {
            return tree.addMenuButton(box, texts.text(id), parent);
        };

        m_create = ui::addFormPopup(tree, page, kFormBox);
        label(m_create, {20, 10, kFieldWidth, kRowHeight}, kCreateHeaderText, ui::TextAlign::Center);
        label(m_create, {20, 50, kFieldWidth, kRowHeight}, kServerNameText, ui::TextAlign::Left);
        m_serverName = tree.addEdit({kFieldX, 70, kFieldWidth, kRowHeight}, m_create);
        tree.setEditLimits(m_serverName, kServerNameMax, ui::AllowedChars::Ansi7);
        tree.setEditText(m_serverName, kDefaultServerName);
        label(m_create, {20, 100, 284, kRowHeight}, kPortText, ui::TextAlign::Left);
        m_serverPort = tree.addEdit({kFieldX, 120, 100, kRowHeight}, m_create);
        tree.setEditLimits(m_serverPort, ui::UiTree::kEditDefaultMax, ui::AllowedChars::Digits);
        tree.setEditText(m_serverPort, std::to_string(kDefaultServerPort));
        m_createLocal = button(m_create, {kFieldX, 170, kFieldWidth, kButtonHeight}, kCreateLocalText);
        m_createInternet = button(m_create, {kFieldX, 210, kFieldWidth, kButtonHeight}, kCreateInternetText);
        m_createCancel = button(m_create, {kFieldX, 250, kFieldWidth, kButtonHeight}, kCreateCancelText);

        m_find = ui::addFormPopup(tree, page, kFormBox);
        label(m_find, {20, 10, kFieldWidth, kRowHeight}, kFindHeaderText, ui::TextAlign::Center);
        label(m_find, {20, 50, 156, kRowHeight}, kAddressText, ui::TextAlign::Left);
        m_findAddress = tree.addEdit({kFieldX, 70, 152, kRowHeight}, m_find);
        tree.setEditText(m_findAddress, kDefaultAddress);
        label(m_find, {172, 50, 60, kRowHeight}, kFindPortText, ui::TextAlign::Left);
        m_findPort = tree.addEdit({172, 70, 60, kRowHeight}, m_find);
        tree.setEditLimits(m_findPort, ui::UiTree::kEditDefaultMax, ui::AllowedChars::Digits);
        tree.setEditText(m_findPort, std::to_string(kDefaultServerPort));
        label(m_find, {232, 50, 60, kRowHeight}, kRoomText, ui::TextAlign::Left);
        m_findRoom = tree.addEdit({232, 70, 60, kRowHeight}, m_find);
        tree.setEditLimits(m_findRoom, ui::UiTree::kEditDefaultMax, ui::AllowedChars::Digits);
        tree.setEditText(m_findRoom, kDefaultRoom);
        m_connect = button(m_find, {kFieldX, 110, kFieldWidth, kButtonHeight}, kConnectText);
        m_findCancel = button(m_find, {kFieldX, 150, kFieldWidth, kButtonHeight}, kFindCancelText);

        m_password = ui::addFormPopup(tree, page, kFormBox);
        label(m_password, {20, 10, kFieldWidth, kRowHeight}, kPasswordHeaderText, ui::TextAlign::Center);
        label(m_password, {20, 50, 156, kRowHeight}, kPasswordText, ui::TextAlign::Left);
        // Shown as typed, as in Remake.
        m_passwordEdit = tree.addEdit({kFieldX, 70, 152, kRowHeight}, m_password);
        tree.setEditLimits(m_passwordEdit, kMaxLobbyEditChars, ui::AllowedChars::Ansi7);
        m_passwordOk = button(m_password, {kFieldX, 110, kFieldWidth, kButtonHeight}, kJoinText);
        m_passwordCancel = button(m_password, {kFieldX, 150, kFieldWidth, kButtonHeight}, kFindCancelText);
    }

    ui::ControlId ServerWindows::root(ServerWindow window) const noexcept {
        switch (window) {
        case ServerWindow::Create:
            return m_create;
        case ServerWindow::Find:
            return m_find;
        case ServerWindow::Password:
            return m_password;
        }
        return ui::kNoControl;
    }

    void ServerWindows::open(ui::UiTree& tree, ServerWindow window) {
        close(tree);
        if (window == ServerWindow::Password) {
            tree.setEditText(m_passwordEdit, "");
        }
        m_open = static_cast<int>(window);
        ui::showPopup(tree, root(window));
    }

    void ServerWindows::close(ui::UiTree& tree) {
        if (m_open == kNoWindow) {
            return;
        }
        ui::hidePopup(tree, root(static_cast<ServerWindow>(m_open)));
        m_open = kNoWindow;
    }

    void ServerWindows::setBusy(ui::UiTree& tree, bool busy) {
        for (const ui::ControlId id : {m_createLocal, m_createInternet, m_connect, m_findCancel}) {
            tree.control(id).enabled = !busy;
        }
    }

    WindowEvent ServerWindows::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        if (m_open == kNoWindow) {
            return WindowEvent::None;
        }
        const auto window = static_cast<ServerWindow>(m_open);
        bool confirm = update.modalKey == ui::ModalKey::Confirm;
        bool cancel = update.modalKey == ui::ModalKey::Cancel;
        WindowEvent clicked = WindowEvent::None;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_createLocal) {
                clicked = WindowEvent::HostLocal;
            } else if (click.control == m_createInternet) {
                clicked = WindowEvent::HostInternet;
            } else if (click.control == m_connect) {
                confirm = true;
            } else if (click.control == m_passwordOk) {
                confirm = true;
            } else if (click.control == m_createCancel || click.control == m_findCancel ||
                       click.control == m_passwordCancel) {
                cancel = true;
            }
        }
        if (clicked != WindowEvent::None) {
            return clicked;
        }
        if (confirm) {
            if (window == ServerWindow::Find) {
                return WindowEvent::Connect;
            }
            if (window == ServerWindow::Password) {
                close(tree);
                return WindowEvent::PasswordOk;
            }
            return WindowEvent::None; // Enter in the Create window does nothing
        }
        if (cancel) {
            close(tree);
            return window == ServerWindow::Password ? WindowEvent::PasswordCancel : WindowEvent::Closed;
        }
        return WindowEvent::None;
    }

    const std::string& ServerWindows::serverName(const ui::UiTree& tree) const {
        return tree.editText(m_serverName);
    }

    const std::string& ServerWindows::serverPort(const ui::UiTree& tree) const {
        return tree.editText(m_serverPort);
    }

    const std::string& ServerWindows::findAddress(const ui::UiTree& tree) const {
        return tree.editText(m_findAddress);
    }

    const std::string& ServerWindows::findPort(const ui::UiTree& tree) const {
        return tree.editText(m_findPort);
    }

    const std::string& ServerWindows::findRoom(const ui::UiTree& tree) const {
        return tree.editText(m_findRoom);
    }

    const std::string& ServerWindows::password(const ui::UiTree& tree) const {
        return tree.editText(m_passwordEdit);
    }

    void ServerWindows::setFields(ui::UiTree& tree, const data::MenuMemory& memory) {
        tree.setEditText(m_serverName, memory.serverName);
        tree.setEditText(m_serverPort, memory.serverPort);
        tree.setEditText(m_findAddress, memory.findAddress);
        tree.setEditText(m_findPort, memory.findPort);
        tree.setEditText(m_findRoom, memory.findRoom);
    }

    void ServerWindows::setServerPort(ui::UiTree& tree, std::string text) {
        tree.setEditText(m_serverPort, std::move(text));
    }

    void ServerWindows::setFindPort(ui::UiTree& tree, std::string text) {
        tree.setEditText(m_findPort, std::move(text));
    }

}
