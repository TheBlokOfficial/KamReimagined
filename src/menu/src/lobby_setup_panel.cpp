#include <kr/menu/lobby_setup_panel.hpp>

#include <array>
#include <utility>

namespace kr::menu {

    namespace {

        // Remake's layout inside the 270 x 723 Setup panel.
        constexpr int kMargin = 10;
        constexpr int kRadioY = 9;
        constexpr int kRadioWidth = 250;
        constexpr int kRadioHeight = 96;
        constexpr int kDropY = 110;
        constexpr int kDropHeight = 20;
        constexpr int kDropRows = 19;
        constexpr int kDropWidth = 460;
        constexpr std::array<int, 4> kColumnOffsets = {0, 20, 320, 350};

        // Texts of the game's libx.
        constexpr std::array<std::uint32_t, kLobbyMapTypeCount> kTypeTexts = {569, 570, 571, 572, 1369, 541};
        constexpr std::uint32_t kSelectMapText = 542;
        constexpr std::uint32_t kTitleText = 287;
        constexpr std::uint32_t kSizeText = 288;
        constexpr std::uint32_t kLocationText = 561;

        // The colour of the map rows, as Remake paints them (ABGR).
        constexpr std::uint32_t kRowColor = 0xFF9CF6FF;

        // The options area of the panel.
        constexpr int kOptionsY = 574;
        constexpr int kOptionsHeight = 144;
        constexpr int kPeacetimeY = 0;
        constexpr int kSpeedPtY = 46;
        constexpr int kSpeedY = 90;
        constexpr int kTrackHeight = 40;
        constexpr int kSpeedThumbWidth = 45;
        constexpr int kPeacetimeSteps = 24; // 0..120 minutes in steps of 5
        constexpr std::uint32_t kPeacetimeText = 574;
        constexpr std::uint32_t kSpeedPtText = 548;
        constexpr std::uint32_t kSpeedText = 549;

    }

    LobbySetupPanel::LobbySetupPanel(ui::UiTree& tree, ui::ControlId panel, const data::LocalizedTexts& texts,
                                     const content::MapCatalog& mpMaps)
        : m_maps(mpMaps.maps()), m_locationFormat(texts.text(kLocationText)) {
        m_radio = tree.addRadioGroup({kMargin, kRadioY, kRadioWidth, kRadioHeight}, panel);
        tree.control(m_radio).font = ui::FontId::Metal;
        std::vector<std::string> items;
        for (const std::uint32_t text : kTypeTexts) {
            items.push_back(texts.text(text));
        }
        tree.setRadioItems(m_radio, std::move(items));

        m_drop = tree.addDropColumns({kMargin, kDropY, kRadioWidth, kDropHeight}, panel);
        ui::DropColumnsState& drop = tree.dropColumns(m_drop);
        drop.listFont = ui::FontId::Outline;
        drop.dropCount = kDropRows;
        drop.dropWidth = kDropWidth;
        drop.defaultCaption = texts.text(kSelectMapText);
        drop.showWhenClosed = {false, true, true, true};
        const std::array<std::string, 4> headers = {"", texts.text(kTitleText), "#", texts.text(kSizeText)};
        for (std::size_t i = 0; i < headers.size(); ++i) {
            drop.list.columns.push_back(
                {kColumnOffsets[i], headers[i], render::kNoUiSprite, ui::TextAlign::Left});
        }
        refill(tree);
        buildOptions(tree, panel, texts);
    }

    void LobbySetupPanel::setHost(ui::UiTree& tree, bool host) {
        m_host = host;
        tree.control(m_radio).enabled = host;
        tree.control(m_drop).enabled = host;
        refreshOptions(tree);
    }

    void LobbySetupPanel::buildOptions(ui::UiTree& tree, ui::ControlId panel,
                                       const data::LocalizedTexts& texts) {
        const ui::ControlId options =
            tree.addPanel({0, kOptionsY, kRadioWidth + 2 * kMargin, kOptionsHeight}, panel);
        const auto addBar = [&](int top, int steps, std::uint32_t text) {
            const ui::ControlId id =
                tree.addTrackBar({kMargin, top, kRadioWidth, kTrackHeight}, steps, options);
            tree.control(id).text = texts.text(text);
            return id;
        };
        m_peacetime = addBar(kPeacetimeY, kPeacetimeSteps, kPeacetimeText);
        m_speedPt = addBar(kSpeedPtY, kLobbySpeedSteps, kSpeedPtText);
        m_speedAfterPt = addBar(kSpeedY, kLobbySpeedSteps, kSpeedText);
        for (const ui::ControlId id : {m_speedPt, m_speedAfterPt}) {
            tree.control(id).thumbWidth = kSpeedThumbWidth;
        }
        refreshOptions(tree);
    }

    void LobbySetupPanel::refreshOptions(ui::UiTree& tree) {
        // No peacetime in the game: its bar and the peacetime speed bar are shown but never enabled.
        ui::Control& peacetime = tree.control(m_peacetime);
        peacetime.value = 0;
        peacetime.enabled = false;
        ui::Control& speedPt = tree.control(m_speedPt);
        speedPt.value = m_setup.speedPt;
        speedPt.thumbText = lobbySpeedText(m_setup.speedPt);
        speedPt.enabled = false;
        ui::Control& speed = tree.control(m_speedAfterPt);
        speed.value = m_setup.speedAfterPt;
        speed.thumbText = lobbySpeedText(m_setup.speedAfterPt);
        speed.enabled = m_host && m_setup.mapIndex >= 0;
    }

    bool LobbySetupPanel::updateOptions(ui::UiTree& tree, const ui::UiUpdate& update) {
        bool changed = false;
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_speedAfterPt) {
                m_setup.speedAfterPt = change.value;
                changed = true;
            }
        }
        if (changed) {
            refreshOptions(tree);
        }
        return changed;
    }

    const content::MapEntry* LobbySetupPanel::selectedMap() const noexcept {
        return m_setup.mapIndex >= 0 ? &m_maps[static_cast<std::size_t>(m_setup.mapIndex)] : nullptr;
    }

    void LobbySetupPanel::chooseMap(int index) {
        m_setup.mapIndex = index;
        m_setup.locationNames.clear();
        if (const content::MapEntry* map = selectedMap(); map != nullptr) {
            for (std::size_t i = 0; i < map->locations.locations.size(); ++i) {
                if (!map->locations.locations[i].canBeHuman) {
                    continue;
                }
                std::string name = m_locationFormat;
                if (const std::size_t at = name.find("%d"); at != std::string::npos) {
                    name.replace(at, 2, std::to_string(i + 1));
                }
                m_setup.locationNames.push_back(std::move(name));
            }
        }
    }

    void LobbySetupPanel::refill(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.dropColumns(m_drop).list;
        const std::vector<int> order = lobbyMapOrder(m_maps, m_setup.mapType, m_sortColumn, m_sortDescending);
        list.clear();
        for (const int index : order) {
            const content::MapEntry& map = m_maps[static_cast<std::size_t>(index)];
            list.addRow(index,
                        {"", map.name, std::to_string(humanLocationCount(map)),
                         content::mapSizeText(map.sizeX, map.sizeY)},
                        {}, {}, {kRowColor, kRowColor, kRowColor, kRowColor});
        }
        list.sortColumn = m_sortColumn;
        list.sortDescending = m_sortDescending;
        list.setSelectedKey(m_setup.mapIndex);
    }

    SetupEvent LobbySetupPanel::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        SetupEvent event = SetupEvent::None;
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_radio) {
                m_setup.mapType = change.index;
                chooseMap(-1);
                refill(tree);
                event = SetupEvent::MapChanged;
            }
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control == m_drop && click.column != static_cast<int>(LobbySortColumn::Favourite)) {
                m_sortDescending = click.column == m_sortColumn && !m_sortDescending;
                m_sortColumn = click.column;
                refill(tree);
            }
        }
        for (const ui::UiDropChange& change : update.dropChanges) {
            if (change.control == m_drop) {
                const ui::ColumnListState& list = tree.dropColumns(m_drop).list;
                chooseMap(list.rows()[static_cast<std::size_t>(change.index)].key);
                event = SetupEvent::MapChanged;
            }
        }
        if (event == SetupEvent::MapChanged) {
            refreshOptions(tree);
        }
        if (updateOptions(tree, update) && event == SetupEvent::None) {
            event = SetupEvent::OptionsChanged;
        }
        return event;
    }

}
