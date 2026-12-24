#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/content/map_preview.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_setup.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::menu {

    // DownloadRequested: the "Download" button of a missing map was clicked.
    enum class SetupEvent : std::uint8_t {
        None,
        MapChanged,
        SaveRequested,
        OptionsChanged,
        DownloadRequested
    };

    // A player's edit to setup or request to the room. saveName is set only for SaveRequested.
    struct SetupChange {
        SetupEvent event = SetupEvent::None;
        std::string saveName;
    };

    // The map type radio, the map list, the map preview, the map description and the match options of the
    // lobby's Setup panel, over a copy of the multiplayer catalogue. The radio and the list are the host's; a
    // guest sees the radio disabled and the map name in place of the list. The panel keeps a LobbySetup
    // model.
    class LobbySetupPanel {
    public:
        // Builds the controls inside `panel`, the Setup panel of the lobby page.
        LobbySetupPanel(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts,
                        const content::MapCatalog& mpMaps, const content::ImportData& importData,
                        const content::MapPreviewRules& previewRules);

        // Enables the controls for the host and disables them for a guest.
        void setHost(ui::UiTree& tree, bool host);

        // Adds `map` to the list the panel was built with, replacing the one of the same name; the chosen
        // map stays chosen.
        void addMap(ui::UiTree& tree, const content::MapEntry& map);

        // Choosing Saved refills the picker without changing the map. A save row emits SaveRequested and
        // keeps the current selection until the room responds. Map and option edits report their own events.
        [[nodiscard]] SetupChange update(ui::UiTree& tree, const ui::UiUpdate& update);

        // Shows the room's map, save, speed and fog mode, refreshing changed controls without reporting
        // edits.
        void showRoom(ui::UiTree& tree, const LobbyPlayers& players);

        // Shows the transfer panel in place of the map preview while the viewer lacks the chosen map
        // (`total` bytes, `done` received so far; 0 = he has it, which restores the map's own view). The
        // panel shows the map's name and an empty description, and what `view` says: the "Download" button,
        // the progress bar or neither. Call it every frame; it changes controls only when they differ.
        void showDownload(ui::UiTree& tree, const std::string& mapName, std::uint32_t done,
                          std::uint32_t total, MapDownloadView view);

        [[nodiscard]] const LobbySetup& setup() const noexcept { return m_setup; }

        // The chosen map, nullptr when none.
        [[nodiscard]] const content::MapEntry* selectedMap() const noexcept;

        // Sets the fog to the chosen map's value, else to the owner's last choice, as a room does on a map
        // change; for a panel without a room.
        void applyMapFog(ui::UiTree& tree);

        // The map preview, fully revealed whatever the map allows, with a marker on every location a player
        // can take, drawn since the last call, once; empty while it is unchanged. It is hidden, not
        // replaced, when no map is chosen or its files cannot be read.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview() noexcept {
            return std::exchange(m_pendingPreview, std::nullopt);
        }

        // Colours the preview's markers by who holds each location (a free one is half-transparent black) and
        // sets the team of each held one; queues the preview again when anything changed. Call it after every
        // change of the room.
        void showOccupants(const LobbyPlayers& players);

        // The 1-based number of the location whose marker the update clicked, nullopt when none.
        [[nodiscard]] std::optional<int> clickedLocation(ui::UiTree& tree, const ui::UiUpdate& update) const;

    private:
        void refill(ui::UiTree& tree);
        void chooseMap(int index);
        // Shows the chosen map's preview, description and, for a guest, its name; hides them without one.
        void showMap(ui::UiTree& tree);
        void showPreview(ui::UiTree& tree);
        // Sets the button and the bar of the transfer panel for `done` of `total` bytes.
        void layoutTransfer(ui::UiTree& tree, std::uint32_t done, std::uint32_t total, MapDownloadView view);

        // The match options at the bottom of the panel: peacetime (shown disabled at 0, the game has none),
        // the peacetime game speed (disabled with it) and the game speed. The speed and the "Dynamic fog"
        // checkbox above the options are the host's once a map is chosen, and fixed by a save; a map that
        // locks its fog fixes the checkbox.
        void buildOptions(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts);
        void refreshOptions(ui::UiTree& tree);
        [[nodiscard]] bool updateOptions(ui::UiTree& tree, const ui::UiUpdate& update);

        ui::ControlId m_peacetime = ui::kNoControl;
        ui::ControlId m_speedPt = ui::kNoControl;
        ui::ControlId m_speedAfterPt = ui::kNoControl;
        ui::ControlId m_dynamicFog = ui::kNoControl;
        bool m_host = false;
        bool m_ownerFog = true; // the host's last click on the fog checkbox

        ui::ControlId m_radio = ui::kNoControl;
        ui::ControlId m_drop = ui::kNoControl;
        std::vector<content::MapEntry> m_maps;
        std::string m_locationFormat;
        std::string m_noMapText;
        std::string m_selectMapText;
        std::string m_selectSaveText;
        std::vector<std::string> m_offeredSaves;
        ui::ControlId m_mapName = ui::kNoControl; // the guest's stand-in for the list
        ui::ControlId m_previewPanel = ui::kNoControl;
        ui::ControlId m_previewView = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        ui::ControlId m_transferPanel = ui::kNoControl;
        ui::ControlId m_downloadButton = ui::kNoControl;
        ui::ControlId m_downloadBar = ui::kNoControl;
        std::string m_downloadingText;
        bool m_missing = false; // the transfer panel is shown
        std::string m_missingName;
        std::string m_roomName; // the room's name for its map, which a downloaded copy's own name extends
        std::array<data::Rgb8, content::kMaxPlayers> m_defaultColors;
        std::optional<data::Palette> m_palette;
        content::MapPreviewRules m_previewRules;
        std::optional<content::MapPreviewImage> m_pendingPreview;
        content::MapPreviewImage m_preview;       // the shown preview with its current markers; empty: none
        std::vector<data::Rgb8> m_locationColors; // the map's own flag colours of the shown preview
        LobbySetup m_setup;
        int m_sortColumn = static_cast<int>(LobbySortColumn::Name);
        bool m_sortDescending = false;
    };

}
