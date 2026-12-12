#pragma once

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/menu/lobby_setup.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace kr::menu {

    enum class SetupEvent : std::uint8_t { None, MapChanged, OptionsChanged };

    // The map type radio and the map list of the lobby's Setup panel, over a copy of the multiplayer
    // catalogue. Both are the host's; a guest sees them disabled. The panel keeps a LobbySetup model.
    class LobbySetupPanel {
    public:
        // Builds the controls inside `panel`, the Setup panel of the lobby page.
        LobbySetupPanel(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts,
                        const content::MapCatalog& mpMaps);

        // Enables the controls for the host and disables them for a guest.
        void setHost(ui::UiTree& tree, bool host);

        // A radio change refills the list and clears the chosen map; a row choice stores the map in the
        // model. Both report MapChanged; a header click only re-sorts. A change of the game speed reports
        // OptionsChanged.
        [[nodiscard]] SetupEvent update(ui::UiTree& tree, const ui::UiUpdate& update);

        [[nodiscard]] const LobbySetup& setup() const noexcept { return m_setup; }

        // The chosen map, nullptr when none.
        [[nodiscard]] const content::MapEntry* selectedMap() const noexcept;

    private:
        void refill(ui::UiTree& tree);
        void chooseMap(int index);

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
        LobbySetup m_setup;
        int m_sortColumn = static_cast<int>(LobbySortColumn::Name);
        bool m_sortDescending = false;
    };

}
