#pragma once

#include <kr/content/match_request.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/maturity.hpp>
#include <kr/menu/lobby_request.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::menu {

    // What the map editor opens.
    struct EditorSource {
        std::filesystem::path mapPath; // empty: a new map of width x height tiles
        bool multiplayer = false;      // the list the file came from
        int width = 64;
        int height = 64;
    };

    // What a page asks of the application. StartMission carries the match to build; its seed is left for the
    // shell to fill. SettingsClosed: a stored choice is complete (the options page was left, or a favourite
    // map was toggled), so the shell stores the settings.
    // LoadSave carries the file of the save to continue. OpenEditor carries what to edit.
    struct MenuRequest {
        // DeveloperModeChanged: settings.developerMode changed; the shell rebuilds the menu.
        // LobbyRequests: the lobby page in external mode asks the room for `lobby`, in the order asked.
        // LobbyOpened / LobbyLeft: an external lobby was entered as its host (Menu::lobbyPlayers() holds the
        // host's own row; `serverName` and `port` are from the Create window) / left by Back; the shell
        // opens and drops the room.
        // JoinRequested: the server list asks to join the room at address, port, roomId (-1 any room).
        // JoinPassword: the Password window's Join, password may be empty. JoinCancelled: its Cancel.
        // RefreshServers: the server list cleared its rows and asks the discovery source to refresh.
        // MapsChanged: the map editor page renamed or deleted a map; the shell reads the maps again.
        enum class Kind : std::uint8_t {
            None,
            StartMission,
            Quit,
            SettingsClosed,
            LanguageChosen,
            LoadSave,
            DeveloperModeChanged,
            LobbyRequests,
            LobbyOpened,
            LobbyLeft,
            JoinRequested,
            JoinPassword,
            JoinCancelled,
            RefreshServers,
            OpenEditor,
            MapsChanged
        };

        Kind kind = Kind::None;
        content::MatchRequest match;
        std::string language;              // the code, for LanguageChosen
        std::filesystem::path savePath;    // for LoadSave
        std::vector<LobbyRequest> lobby{}; // for LobbyRequests
        std::string address;               // for JoinRequested
        int port = 0;                      // for JoinRequested and LobbyOpened
        int roomId = 0;                    // for JoinRequested
        std::string playerName;            // for JoinRequested: the name typed on the server list
        int flagSprite = 0;                // for JoinRequested: the player's flag, guiMain sprite
        std::string password;              // for JoinPassword
        std::string serverName;            // for LobbyOpened
        EditorSource editor{};             // for OpenEditor
    };

    inline constexpr int kPageWidth = 1024;
    inline constexpr int kPageHeight = 768;

    // Adds a page panel of kPageWidth x kPageHeight with the stone frame around it, a little larger than
    // the page. The frame is the page's first child, so the controls added to the page draw over it.
    [[nodiscard]] ui::ControlId addFramedPage(ui::UiTree& tree);

    // Adds the logo, the side decorations and the "Reimagined" label that the main and single player pages
    // share.
    void addPageDecor(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);

    // Only the helmet on the right, as the options page has it; add it first so the sections draw over it.
    ui::ControlId addHelmetDecor(ui::UiTree& tree, ui::ControlId page);

    enum class MainAction : std::uint8_t { None, SinglePlayer, Multiplayer, Options, Quit, MapEditor };

    // The main page: logo, decorations and the seven buttons, on a page panel of the tree.
    class MainPage {
    public:
        // Adds the controls under `page`; the version label hangs from the window corner, so it is a root.
        // Positions are relative to the page's top-left corner.
        // `access` greys out Single Player when no area behind it is open and Multiplayer when it is closed.
        // Map Editor is enabled only with `developerMode`.
        MainPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                 const data::AreaAccess& access, bool developerMode);

        [[nodiscard]] MainAction update(const ui::UiUpdate& update) const;

        // The root version label; it belongs to the shared background, so every menu page shows it.
        [[nodiscard]] ui::ControlId version() const noexcept { return m_version; }

    private:
        static constexpr std::size_t kButtonCount = 7;

        ui::ControlId m_version = ui::kNoControl;
        ui::ControlId m_single = ui::kNoControl;
        ui::ControlId m_multiplayer = ui::kNoControl;
        ui::ControlId m_editor = ui::kNoControl;
        ui::ControlId m_options = ui::kNoControl;
        ui::ControlId m_exit = ui::kNoControl;
    };

}
