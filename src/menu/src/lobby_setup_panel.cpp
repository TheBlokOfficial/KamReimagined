#include <kr/data/map_file.hpp>
#include <kr/data/mission_script.hpp>
#include <kr/menu/lobby_setup_panel.hpp>
#include <kr/menu/location_color.hpp>

#include <array>
#include <filesystem>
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
        constexpr int kPreviewPanelY = 135;
        constexpr int kPreviewPanelWidth = 270;
        constexpr int kPreviewPanelHeight = 200;
        constexpr int kPreviewBevelX = 35;
        constexpr int kPreviewBevelSize = 199;
        constexpr int kPreviewViewX = 39;
        constexpr int kPreviewViewY = 4;
        constexpr int kPreviewSize = 191;
        constexpr int kDescriptionY = 339;
        constexpr int kDescriptionHeight = 218;
        constexpr int kDescriptionRowHeight = 16;

        // Texts of the game's libx.
        constexpr std::array<std::uint32_t, kLobbyMapTypeCount> kTypeTexts = {569, 570, 571, 572, 1369, 541};
        constexpr std::uint32_t kSelectMapText = 542;
        constexpr std::uint32_t kTitleText = 287;
        constexpr std::uint32_t kSizeText = 288;
        constexpr std::uint32_t kLocationText = 561;
        constexpr std::uint32_t kNoMapText = 540;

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
                                     const content::MapCatalog& mpMaps, const content::ImportData& importData,
                                     const content::MapPreviewRules& previewRules)
        : m_maps(mpMaps.maps()), m_locationFormat(texts.text(kLocationText)),
          m_noMapText(texts.text(kNoMapText)), m_defaultColors(content::defaultPlayerColors(importData)),
          m_palette(importData.palette), m_previewRules(previewRules) {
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
        m_mapName = tree.addLabel({kMargin, kDropY, kRadioWidth, kDropHeight}, "", ui::FontId::Metal, panel);
        tree.control(m_mapName).textColor = kRowColor;
        tree.control(m_mapName).visible = false;
        refill(tree);

        m_previewPanel = tree.addPanel({0, kPreviewPanelY, kPreviewPanelWidth, kPreviewPanelHeight}, panel);
        tree.addBevel({kPreviewBevelX, 0, kPreviewBevelSize, kPreviewBevelSize}, m_previewPanel);
        m_previewView =
            tree.addMinimap({kPreviewViewX, kPreviewViewY, kPreviewSize, kPreviewSize}, m_previewPanel);
        m_description = tree.addMemo({kMargin, kDescriptionY, kRadioWidth, kDescriptionHeight},
                                     ui::FontId::Game, panel, kDescriptionRowHeight);
        buildOptions(tree, panel, texts);
        showMap(tree);
    }

    void LobbySetupPanel::setHost(ui::UiTree& tree, bool host) {
        m_host = host;
        tree.control(m_radio).enabled = host;
        tree.control(m_drop).enabled = host;
        showMap(tree);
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
        m_setup.locationNumbers.clear();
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
                m_setup.locationNumbers.push_back(static_cast<int>(i) + 1);
            }
        }
    }

    void LobbySetupPanel::showMap(ui::UiTree& tree) {
        const content::MapEntry* map = selectedMap();
        tree.control(m_drop).visible = m_host;
        ui::Control& name = tree.control(m_mapName);
        name.visible = !m_host;
        name.text = map != nullptr ? map->name : m_noMapText;
        tree.setMemoText(m_description, map != nullptr ? map->texts.bigDesc : std::string{});
        showPreview(tree);
    }

    void LobbySetupPanel::showPreview(ui::UiTree& tree) {
        tree.control(m_previewPanel).visible = false;
        tree.control(m_previewView).visible = false;
        const content::MapEntry* entry = selectedMap();
        if (entry == nullptr) {
            return;
        }
        const data::MapReadResult map = data::readMap(entry->mapPath);
        std::filesystem::path datPath = entry->mapPath;
        datPath.replace_extension(".dat");
        const data::MissionReadResult mission = data::readMission(datPath);
        if (!map.ok() || !mission.ok()) {
            return;
        }
        const std::vector<content::LocationInfo>& locations = entry->locations.locations;
        std::vector<data::Rgb8> colors;
        for (std::size_t loc = 0; loc < locations.size(); ++loc) {
            colors.push_back(locationColor(locations[loc].color, loc, m_defaultColors, m_palette));
        }
        content::MapPreview preview = content::renderMapPreview(map.file, mission.script.commands,
                                                                m_previewRules, std::nullopt, colors);
        if (preview.image.rgba.empty()) {
            return;
        }
        for (std::size_t loc = 0; loc < locations.size() && loc < preview.starts.size(); ++loc) {
            const std::optional<content::MapPreviewTile>& start = preview.starts[loc];
            if (locations[loc].canBeHuman && start && (start->x != 0 || start->y != 0)) {
                preview.image.markers.push_back({*start, colors[loc], static_cast<int>(loc)});
            }
        }
        m_pendingPreview = std::move(preview.image);
        tree.control(m_previewPanel).visible = true;
        tree.control(m_previewView).visible = true;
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
            showMap(tree);
            refreshOptions(tree);
        }
        if (updateOptions(tree, update) && event == SetupEvent::None) {
            event = SetupEvent::OptionsChanged;
        }
        return event;
    }

}
