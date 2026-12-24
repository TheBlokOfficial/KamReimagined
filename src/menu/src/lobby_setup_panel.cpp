#include <kr/data/own_texts.hpp>
#include <kr/menu/lobby_setup_panel.hpp>
#include <kr/menu/location_color.hpp>

#include <algorithm>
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
        constexpr std::uint8_t kFreeMarkerAlpha = 0x7F; // Remake paints a free location $7F000000
        // The transfer panel takes the preview panel's place; its button and bar share one spot.
        constexpr int kTransferButtonHeight = 30;
        constexpr int kTransferBarHeight = 24;
        constexpr std::uint32_t kBytesPerKb = 1024;
        constexpr int kDescriptionY = 339;
        constexpr int kDescriptionHeight = 192;
        constexpr int kDescriptionRowHeight = 16;
        constexpr int kFogY = 548; // the "Dynamic fog" checkbox above the options
        constexpr int kFogHeight = 20;

        // Texts of the game's libx.
        constexpr std::array<std::uint32_t, kLobbyMapTypeCount> kTypeTexts = {569, 570, 571, 572, 1369, 541};
        constexpr std::uint32_t kSelectMapText = 542;
        constexpr std::uint32_t kSelectSaveText = 543;
        constexpr std::uint32_t kTitleText = 287;
        constexpr std::uint32_t kSizeText = 288;
        constexpr std::uint32_t kLocationText = 561;
        constexpr std::uint32_t kNoMapText = 540;
        constexpr std::uint32_t kDownloadText = 736;
        constexpr std::uint32_t kDownloadingText = 737;

        // Shown in place of the map list for the Random type; Remake has it as a literal, not a libx text.
        constexpr const char* kRandomMapName = "Randomly generated map";
        constexpr int kSavedType = static_cast<int>(LobbyMapType::Saved);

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
          m_noMapText(texts.text(kNoMapText)), m_selectMapText(texts.text(kSelectMapText)),
          m_selectSaveText(texts.text(kSelectSaveText)), m_downloadingText(texts.text(kDownloadingText)),
          m_defaultColors(content::defaultPlayerColors(importData)), m_palette(importData.palette),
          m_previewRules(previewRules) {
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
        tree.control(m_previewView).interactive = true; // reports the click that picks a location marker
        m_transferPanel = tree.addPanel({0, kPreviewPanelY, kPreviewPanelWidth, kPreviewPanelHeight}, panel);
        tree.control(m_transferPanel).visible = false;
        m_downloadButton = tree.addMenuButton({kMargin, 0, kRadioWidth, kTransferButtonHeight},
                                              texts.text(kDownloadText), m_transferPanel);
        m_downloadBar = tree.addPercentBar({kMargin, 0, kRadioWidth, kTransferBarHeight}, m_transferPanel);
        tree.control(m_downloadBar).font = ui::FontId::Game;
        tree.control(m_downloadBar).visible = false;
        m_description = tree.addMemo({kMargin, kDescriptionY, kRadioWidth, kDescriptionHeight},
                                     ui::FontId::Game, panel, kDescriptionRowHeight);
        m_dynamicFog = tree.addCheckbox({kMargin, kFogY, kRadioWidth, kFogHeight},
                                        texts.text(data::kTextDynamicFog), panel);
        tree.control(m_dynamicFog).font = ui::FontId::Metal;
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
        speed.enabled = m_host && m_setup.mapIndex >= 0 && m_setup.saveName.empty();
        ui::Control& fog = tree.control(m_dynamicFog);
        fog.value = m_setup.dynamicFog ? 1 : 0;
        const content::MapEntry* map = selectedMap();
        fog.enabled = speed.enabled && !(map != nullptr && map->texts.fog && map->texts.fog->locked);
    }

    bool LobbySetupPanel::updateOptions(ui::UiTree& tree, const ui::UiUpdate& update) {
        bool changed = false;
        for (const ui::UiChange& change : update.changes) {
            if (change.control == m_speedAfterPt) {
                m_setup.speedAfterPt = change.value;
                changed = true;
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_dynamicFog) {
                m_setup.dynamicFog = change.checked;
                m_ownerFog = change.checked;
                changed = true;
            }
        }
        if (changed) {
            refreshOptions(tree);
        }
        return changed;
    }

    void LobbySetupPanel::applyMapFog(ui::UiTree& tree) {
        const content::MapEntry* map = selectedMap();
        m_setup.dynamicFog = map != nullptr && map->texts.fog ? map->texts.fog->dynamic : m_ownerFog;
        refreshOptions(tree);
    }

    const content::MapEntry* LobbySetupPanel::selectedMap() const noexcept {
        return m_setup.mapIndex >= 0 ? &m_maps[static_cast<std::size_t>(m_setup.mapIndex)] : nullptr;
    }

    void LobbySetupPanel::showRoom(ui::UiTree& tree, const LobbyPlayers& players) {
        const int mapType = m_setup.mapType == kSavedType ? 0 : m_setup.mapType;
        m_roomName = players.mapName;
        const std::string& own = players.heldMapName.empty() ? players.mapName : players.heldMapName;
        LobbyMapChoice choice = lobbyMapChoice(m_maps, own, mapType);
        if (!players.saveName.empty()) {
            choice.mapType = kSavedType;
        } else if (m_host && m_setup.saveName.empty() &&
                   (m_setup.mapType == kSavedType || choice.mapIndex == m_setup.mapIndex)) {
            choice.mapType = m_setup.mapType; // keep the owner's filter while the room's selection holds
        }
        const bool selectionChanged = choice.mapIndex != m_setup.mapIndex ||
                                      choice.mapType != m_setup.mapType ||
                                      players.saveName != m_setup.saveName;
        if (selectionChanged || players.offeredSaves != m_offeredSaves) {
            m_offeredSaves = players.offeredSaves;
            m_setup.saveName = players.saveName;
            m_setup.mapType = choice.mapType;
            chooseMap(choice.mapIndex);
            refill(tree);
            if (selectionChanged) {
                showMap(tree);
            }
        }
        const int speed = std::clamp(players.speedStep, 0, kLobbySpeedSteps);
        if (selectionChanged || speed != m_setup.speedAfterPt || players.dynamicFog != m_setup.dynamicFog) {
            m_setup.speedAfterPt = speed;
            m_setup.dynamicFog = players.dynamicFog;
            refreshOptions(tree);
        }
    }

    void LobbySetupPanel::addMap(ui::UiTree& tree, const content::MapEntry& map) {
        content::putMapEntry(m_maps, map);
        refill(tree);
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

    void LobbySetupPanel::showDownload(ui::UiTree& tree, const std::string& mapName, std::uint32_t done,
                                       std::uint32_t total, MapDownloadView view) {
        if (total == 0) {
            if (m_missing) {
                m_missing = false;
                m_missingName.clear();
                tree.control(m_transferPanel).visible = false;
                showMap(tree);
            }
            return;
        }
        if (!m_missing || m_missingName != mapName) {
            m_missing = true;
            m_missingName = mapName;
            tree.control(m_previewPanel).visible = false;
            tree.control(m_previewView).visible = false;
            tree.control(m_transferPanel).visible = true;
            showMap(tree);
        }
        layoutTransfer(tree, done, total, view);
    }

    void LobbySetupPanel::layoutTransfer(ui::UiTree& tree, std::uint32_t done, std::uint32_t total,
                                         MapDownloadView view) {
        tree.control(m_downloadButton).visible = view == MapDownloadView::Button;
        ui::Control& bar = tree.control(m_downloadBar);
        bar.visible = view == MapDownloadView::Bar;
        // Before the first chunk the map's size is not known, so both figures read 0.
        const bool started = done > 0;
        bar.percent =
            started ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : 0.0F;
        bar.leftText = std::to_string(done / kBytesPerKb) + "kb ";
        bar.text = started ? "/" : m_downloadingText;
        bar.rightText = " " + std::to_string(started ? total / kBytesPerKb : 0U) + "kb";
    }

    void LobbySetupPanel::showMap(ui::UiTree& tree) {
        const content::MapEntry* map = selectedMap();
        const bool saved = m_setup.mapType == kSavedType;
        const bool random = m_setup.mapType == static_cast<int>(LobbyMapType::Random);
        const bool showPicker = m_host && !random && (saved || !m_missing);
        tree.setRadioSelected(m_radio, m_missing && !saved ? 0 : m_setup.mapType);
        tree.control(m_drop).visible = showPicker;
        ui::Control& name = tree.control(m_mapName);
        name.visible = !showPicker;
        if (!m_setup.saveName.empty()) {
            name.text = m_setup.saveName;
        } else if (m_missing) {
            name.text = m_missingName;
        } else {
            if (map != nullptr) {
                // A guest reads the room's name, without the suffix of their downloaded copy.
                name.text = m_host || m_roomName.empty() ? map->name : m_roomName;
            } else {
                name.text = random ? kRandomMapName : m_noMapText;
            }
        }
        if (m_missing) {
            tree.setMemoText(m_description, {});
            return;
        }
        tree.setMemoText(m_description, map != nullptr ? map->texts.bigDesc : std::string{});
        showPreview(tree);
    }

    void LobbySetupPanel::showPreview(ui::UiTree& tree) {
        tree.control(m_previewPanel).visible = false;
        tree.control(m_previewView).visible = false;
        m_preview = {};
        const content::MapEntry* entry = selectedMap();
        if (entry == nullptr) {
            return;
        }
        const std::optional<content::MapPreviewSource> source =
            content::readMapPreview(entry->mapPath, m_previewRules);
        if (!source) {
            return;
        }
        const std::vector<content::LocationInfo>& locations = entry->locations.locations;
        m_locationColors.clear();
        for (std::size_t loc = 0; loc < locations.size(); ++loc) {
            m_locationColors.push_back(locationColor(locations[loc].color, loc, m_defaultColors, m_palette));
        }
        content::MapPreview preview =
            content::renderMapPreview(*source, m_previewRules, std::nullopt, m_locationColors);
        if (preview.image.rgba.empty()) {
            return;
        }
        for (std::size_t loc = 0; loc < locations.size() && loc < preview.starts.size(); ++loc) {
            const std::optional<content::MapPreviewTile>& start = preview.starts[loc];
            if (locations[loc].canBeHuman && start && (start->x != 0 || start->y != 0)) {
                preview.image.markers.push_back(
                    {*start, data::Rgb8{0, 0, 0}, static_cast<int>(loc), kFreeMarkerAlpha, 0});
            }
        }
        m_preview = preview.image;
        m_pendingPreview = std::move(preview.image);
        tree.control(m_previewPanel).visible = true;
        tree.control(m_previewView).visible = true;
    }

    void LobbySetupPanel::showOccupants(const LobbyPlayers& players) {
        if (m_preview.markers.empty()) {
            return;
        }
        std::vector<content::MapPreviewMarker> markers = m_preview.markers;
        for (content::MapPreviewMarker& marker : markers) {
            const auto holder = std::ranges::find_if(players.slots, [&](const LobbySlot& slot) {
                return slot.kind != LobbySlotKind::Open && slot.kind != LobbySlotKind::Closed &&
                       !slot.spectator && slot.location == marker.location + 1;
            });
            if (holder == players.slots.end()) {
                marker.color = {0, 0, 0};
                marker.alpha = kFreeMarkerAlpha;
                marker.team = 0;
                continue;
            }
            // A random colour stays black until the player picks one, so nobody takes the map's colour for
            // their choice.
            marker.color = holder->colorAbgr != 0
                               ? data::Rgb8{static_cast<std::uint8_t>(holder->colorAbgr & 0xFFU),
                                            static_cast<std::uint8_t>((holder->colorAbgr >> 8) & 0xFFU),
                                            static_cast<std::uint8_t>((holder->colorAbgr >> 16) & 0xFFU)}
                               : data::Rgb8{0, 0, 0};
            // With the colours fixed by the map the player gets the location's own.
            const auto location = static_cast<std::size_t>(marker.location);
            if (players.colorsBlocked && location < m_locationColors.size()) {
                marker.color = m_locationColors[location];
            }
            marker.alpha = 255;
            marker.team = holder->team;
        }
        const bool same =
            std::ranges::equal(markers, m_preview.markers,
                               [](const content::MapPreviewMarker& a, const content::MapPreviewMarker& b) {
                                   return a.color.r == b.color.r && a.color.g == b.color.g &&
                                          a.color.b == b.color.b && a.alpha == b.alpha && a.team == b.team;
                               });
        if (!same) {
            m_preview.markers = std::move(markers);
            m_pendingPreview = m_preview;
        }
    }

    std::optional<int> LobbySetupPanel::clickedLocation(ui::UiTree& tree, const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_previewView) {
                const ui::Box box = tree.absoluteBox(m_previewView);
                if (const std::optional<int> loc =
                        content::markerAt(m_preview, kPreviewSize, content::kMapPreviewMarkerRadius,
                                          click.x - box.x, click.y - box.y)) {
                    return *loc + 1;
                }
            }
        }
        return std::nullopt;
    }

    void LobbySetupPanel::refill(ui::UiTree& tree) {
        ui::DropColumnsState& drop = tree.dropColumns(m_drop);
        ui::ColumnListState& list = drop.list;
        list.clear();
        if (m_setup.mapType == kSavedType) {
            drop.defaultCaption = m_setup.saveName.empty() ? m_selectSaveText : m_setup.saveName;
            for (std::size_t index = 0; index < m_offeredSaves.size(); ++index) {
                list.addRow(static_cast<int>(index), {"", m_offeredSaves[index], "", ""}, {}, {},
                            {kRowColor, kRowColor, kRowColor, kRowColor});
            }
            list.sortColumn = -1;
            const auto selected = std::ranges::find(m_offeredSaves, m_setup.saveName);
            list.setSelectedKey(
                selected == m_offeredSaves.end() ? -1 : static_cast<int>(selected - m_offeredSaves.begin()));
            return;
        }
        drop.defaultCaption = m_selectMapText;
        const std::vector<int> order = lobbyMapOrder(m_maps, m_setup.mapType, m_sortColumn, m_sortDescending);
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

    SetupChange LobbySetupPanel::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        SetupChange result;
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_radio) {
                const bool wasBrowsingSaves = m_setup.mapType == kSavedType && m_setup.saveName.empty();
                m_setup.mapType = change.index;
                if (m_setup.mapType != kSavedType && !wasBrowsingSaves) {
                    chooseMap(-1);
                    result.event = SetupEvent::MapChanged;
                } else {
                    showMap(tree);
                }
                refill(tree);
            }
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control == m_drop && m_setup.mapType != kSavedType &&
                click.column != static_cast<int>(LobbySortColumn::Favourite)) {
                m_sortDescending = click.column == m_sortColumn && !m_sortDescending;
                m_sortColumn = click.column;
                refill(tree);
            }
        }
        for (const ui::UiDropChange& change : update.dropChanges) {
            if (change.control == m_drop) {
                const ui::ColumnListState& list = tree.dropColumns(m_drop).list;
                const int key = list.rows()[static_cast<std::size_t>(change.index)].key;
                if (m_setup.mapType == kSavedType) {
                    result = {SetupEvent::SaveRequested, m_offeredSaves[static_cast<std::size_t>(key)]};
                    refill(tree);
                } else {
                    chooseMap(key);
                    result.event = SetupEvent::MapChanged;
                }
            }
        }
        if (result.event == SetupEvent::MapChanged) {
            showMap(tree);
            refreshOptions(tree);
        }
        if (updateOptions(tree, update) && result.event == SetupEvent::None) {
            result.event = SetupEvent::OptionsChanged;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_downloadButton &&
                m_missing) {
                if (result.event == SetupEvent::None) {
                    result.event = SetupEvent::DownloadRequested;
                }
            }
        }
        return result;
    }

}
