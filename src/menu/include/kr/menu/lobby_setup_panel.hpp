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

    enum class SetupEvent : std::uint8_t { None, MapChanged, OptionsChanged };

    // The map type radio, the map list, the map preview and the map description of the lobby's Setup
    // panel, over a copy of the multiplayer catalogue. The radio and the list are the host's; a guest sees
    // the radio disabled and the map name in place of the list. The panel keeps a LobbySetup model.
    class LobbySetupPanel {
    public:
        // Builds the controls inside `panel`, the Setup panel of the lobby page.
        LobbySetupPanel(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts,
                        const content::MapCatalog& mpMaps, const content::ImportData& importData,
                        const content::MapPreviewRules& previewRules);

        // Enables the controls for the host and disables them for a guest.
        void setHost(ui::UiTree& tree, bool host);

        // A radio change refills the list and clears the chosen map; a row choice stores the map in the
        // model. Both report MapChanged; a header click only re-sorts. A change of the game speed reports
        // OptionsChanged.
        [[nodiscard]] SetupEvent update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const LobbySetup& setup() const noexcept { return m_setup; }

        // The chosen map, nullptr when none.
        [[nodiscard]] const content::MapEntry* selectedMap() const noexcept;

        // The map preview, fully revealed whatever the map allows, with a marker on every location a player
        // can take, drawn since the last call, once; empty while it is unchanged. It is hidden, not
        // replaced, when no map is chosen or its files cannot be read.
        [[nodiscard]] std::optional<content::MapPreviewImage> takePreview() noexcept {
            return std::exchange(m_pendingPreview, std::nullopt);
        }

    private:
        void refill(ui::UiTree& tree);
        void chooseMap(int index);
        // Shows the chosen map's preview, description and, for a guest, its name; hides them without one.
        void showMap(ui::UiTree& tree);
        void showPreview(ui::UiTree& tree);

        // The match options at the bottom of the panel: peacetime (shown disabled at 0, the game has none),
        // the peacetime game speed (disabled with it) and the game speed. The speed is the host's once a map
        // is chosen.
        void buildOptions(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts);
        void refreshOptions(ui::UiTree& tree);
        [[nodiscard]] bool updateOptions(ui::UiTree& tree, const ui::UiUpdate& update);

        ui::ControlId m_peacetime = ui::kNoControl;
        ui::ControlId m_speedPt = ui::kNoControl;
        ui::ControlId m_speedAfterPt = ui::kNoControl;
        bool m_host = false;

        ui::ControlId m_radio = ui::kNoControl;
        ui::ControlId m_drop = ui::kNoControl;
        std::vector<content::MapEntry> m_maps;
        std::string m_locationFormat;
        std::string m_noMapText;
        ui::ControlId m_mapName = ui::kNoControl; // the guest's stand-in for the list
        ui::ControlId m_previewPanel = ui::kNoControl;
        ui::ControlId m_previewView = ui::kNoControl;
        ui::ControlId m_description = ui::kNoControl;
        std::array<data::Rgb8, content::kMaxPlayers> m_defaultColors;
        std::optional<data::Palette> m_palette;
        content::MapPreviewRules m_previewRules;
        std::optional<content::MapPreviewImage> m_pendingPreview;
        LobbySetup m_setup;
        int m_sortColumn = static_cast<int>(LobbySortColumn::Name);
        bool m_sortDescending = false;
    };

}
