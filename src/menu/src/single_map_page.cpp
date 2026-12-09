#include <kr/data/own_texts.hpp>
#include <kr/menu/single_map_page.hpp>

#include <algorithm>
#include <array>
#include <string>

namespace kr::menu {

    namespace {

        // Remake's two-column layout on the 1024 x 768 menu panel.
        constexpr int kPageWidth = 1024;
        constexpr int kPageHeight = 768;
        constexpr int kPadVert = 44;
        constexpr int kPadSide = 40;
        constexpr int kHalf = (kPageWidth - kPadSide) / 2 - kPadSide;
        constexpr int kRightX = (kPageWidth + kPadSide) / 2;
        constexpr int kListX = kRightX;
        constexpr int kListWidth = kHalf;
        constexpr int kListTop = 139;
        constexpr int kButtonHeight = 30;
        constexpr int kButtonY = kPageHeight - 74;
        constexpr int kButtonWidth = (kHalf - 6) / 2;
        constexpr int kRadioHeight = 60;
        constexpr int kDescriptionHeight = 300;
        constexpr int kStartLocationText = 530;   // "Start location"
        constexpr int kLocationText = 561;        // "Location %d"
        constexpr int kLocationCaptionText = 300; // "Location", shown while no map is selected
        constexpr int kPreviewSize = 191;         // the map preview's square, in the description panel
        constexpr int kPreviewY = 332;            // its top; the bevel frames it 4 px wider on every side
        constexpr int kPreviewBevel = 4;
        constexpr int kLocationX = 205;
        constexpr int kLocationLabelY = 330;
        constexpr int kLocationWidth = 150;
        constexpr int kFogY = 405;      // the "Dynamic fog" checkbox under the location dropdown
        constexpr int kColorText = 532; // "Color"
        constexpr int kColorWidth = 80;
        constexpr int kColorSeparator =
            1; // the black, unselectable row between the map's colour and the palette
        // Allies and Enemies rows, in Remake's coordinates relative to the description panel: a label in a
        // bevel, then the flags of the other locations from x = 200, 22 apart; a flag that would pass the
        // panel's width is not shown.
        constexpr int kAlliesText = 291;
        constexpr int kEnemiesText = 292;
        constexpr int kAlliesY = 590;
        constexpr int kEnemiesY = 610;
        constexpr int kFlagSprite = 81; // rxGuiMain
        constexpr int kFlagX = 200;
        constexpr int kFlagStep = 22;
        constexpr int kFlagWidth = 50;
        constexpr int kFlagMax = (kHalf - kFlagX - kFlagWidth) / kFlagStep + 1;
        constexpr int kTypeText = 1122; // "Map type"
        constexpr int kAuthorText = 1148;
        constexpr int kVersionText = 1427;
        // The radio's items: scenario, building, fighting and special map.
        constexpr std::array<int, 4> kTypeItems = {1123, 569, 570, 572};
        constexpr int kScenarioFilter = 0;
        constexpr int kBuildingFilter = 1;
        constexpr int kFightFilter = 2;
        constexpr int kSpecialFilter = 3;

        // Remake's per-type filter. The maps of the shipped Maps folder count as single-player maps, so
        // the Building filter (non-single-player build maps) is always empty.
        bool passesFilter(const content::MapEntry& entry, int filter) {
            switch (filter) {
            case kScenarioFilter:
                return !entry.fightMode && !entry.texts.special;
            case kBuildingFilter:
                return false;
            case kFightFilter:
                return entry.fightMode && !entry.texts.special;
            case kSpecialFilter:
                return entry.texts.special;
            default:
                return false;
            }
        }
        constexpr int kTitleText = 287; // TX_MENU_MAP_TITLE, the header of the name column
        constexpr int kSizeText = 288;  // TX_MENU_MAP_SIZE
        constexpr int kBuildIcon = 42;  // rxGui: build-mode map, also the header glyph of that column
        constexpr int kFightIcon = 28;  // rxGui: fight-mode map
        constexpr int kCountGlyph = 31; // rxGui: header glyph of the location count

    }

    SingleMapPage::SingleMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& catalog, const content::ImportData& importData,
                                 const content::MapPreviewRules& previewRules, const data::MenuMemory& memory)
        : m_defaultColors(content::defaultPlayerColors(importData)), m_palette(importData.palette),
          m_memory(memory), m_previewRules(previewRules) {
        m_authorLabel = texts.text(kAuthorText);
        m_versionLabel = texts.text(kVersionText);
        // Right half: the map type filter over the list. The key of a row is the map's index in the
        // catalogue.
        tree.addLabel({kRightX + 5, kPadVert, kHalf, 20}, texts.text(kTypeText), ui::FontId::Outline, page);
        tree.addBevel({kRightX, kPadVert + 20, kHalf, 70}, page);
        m_radio = tree.addRadioGroup({kRightX + 5, kPadVert + 25, kHalf - 10, kRadioHeight}, page);
        tree.control(m_radio).font = ui::FontId::Metal;
        std::vector<std::string> items;
        for (const int text : kTypeItems) {
            items.push_back(texts.text(text));
        }
        tree.setRadioItems(m_radio, std::move(items));
        tree.setRadioSelected(m_radio, m_memory.mapRadio); // a setter: no change event
        m_memory.mapRadio = tree.radioSelected(m_radio);   // clamped
        m_list =
            tree.addColumnList({kListX, kListTop, kListWidth, kPageHeight - 88 - kRadioHeight - 15}, page);
        // Left half: the title and the description of the selected map.
        m_title = tree.addLabel({kPadSide, kPadVert, kHalf, 20}, "", ui::FontId::Outline, page,
                                ui::TextAlign::Center);
        m_description =
            tree.addMemo({kPadSide, kPadVert + 20, kHalf, kDescriptionHeight}, ui::FontId::Metal, page);
        // The map preview in its bevel, bottom-left of the description panel; the bevel stays when the
        // preview is hidden.
        tree.addBevel({kPadSide, kPadVert + kPreviewY - kPreviewBevel, kPreviewSize + 2 * kPreviewBevel,
                       kPreviewSize + 2 * kPreviewBevel},
                      page);
        m_previewView = tree.addMinimap(
            {kPadSide + kPreviewBevel, kPadVert + kPreviewY, kPreviewSize, kPreviewSize}, page);
        tree.control(m_previewView).visible = false;
        tree.control(m_previewView).interactive = true; // reports the click that picks a location marker
        // Remake's coordinates, relative to the description panel.
        tree.addLabel({kPadSide + kLocationX, kPadVert + kLocationLabelY, kLocationWidth, 20},
                      texts.text(kStartLocationText), ui::FontId::Metal, page);
        m_location = tree.addDropdown(
            {kPadSide + kLocationX, kPadVert + kLocationLabelY + 20, kLocationWidth, 20}, page);
        tree.control(m_location).font = ui::FontId::Metal;
        tree.control(m_location).enabled = false;
        tree.setDropdownEmptyCaption(m_location, texts.text(kLocationCaptionText));
        m_locationFormat = texts.text(kLocationText);
        tree.addLabel({kPadSide + kHalf - kColorWidth, kPadVert + kLocationLabelY, kColorWidth, 20},
                      texts.text(kColorText), ui::FontId::Metal, page);
        m_color = tree.addDropdown(
            {kPadSide + kHalf - kColorWidth, kPadVert + kLocationLabelY + 20, kColorWidth, 20}, page);
        tree.control(m_color).enabled = false;
        m_dynamicFog = tree.addCheckbox({kPadSide + kLocationX, kPadVert + kFogY, kHalf - kLocationX, 20},
                                        texts.text(data::kTextDynamicFog), page);
        tree.control(m_dynamicFog).font = ui::FontId::Metal;
        tree.control(m_dynamicFog).value = 1;
        m_mpColors = importData.mpPlayerColors;
        const std::array<std::pair<int, int>, 2> rows = {
            {{kAlliesText, kAlliesY}, {kEnemiesText, kEnemiesY}}};
        for (std::size_t row = 0; row < rows.size(); ++row) {
            const int y = kPadVert + rows[row].second;
            tree.addBevel({kPadSide, y, kHalf, 20}, page);
            tree.addLabel({kPadSide + 4, y + 4, kHalf - 8, 20}, texts.text(rows[row].first),
                          ui::FontId::Metal, page);
            for (int i = 0; i < kFlagMax; ++i) {
                const ui::ControlId flag =
                    tree.addImage({kPadSide + kFlagX + i * kFlagStep, y + 3, kFlagWidth, 20},
                                  tree.guiMain(kFlagSprite), page);
                tree.control(flag).visible = false;
                m_flags[row].push_back(flag);
            }
        }
        ui::ColumnListState& list = tree.columnList(m_list);
        list.showLines = true; // Remake's ColumnBox_Maps.ShowLines
        list.headerAlign = ui::TextAlign::Center;
        // Remake's offsets 0 / 50 / 100 / 380: mode icon, location count,
        // title, size class.
        list.columns = {
            {0, "", tree.gui(kBuildIcon), ui::TextAlign::Left}, // Remake's header glyph is the build icon
            {50, "", tree.gui(kCountGlyph), ui::TextAlign::Center},
            {100, texts.text(kTitleText), render::kNoUiSprite, ui::TextAlign::Left},
            {380, texts.text(kSizeText), render::kNoUiSprite, ui::TextAlign::Center}};
        list.subTextColumn = 2; // the map's small description
        m_entries = catalog.maps();
        // Start (TX 231) and Back (TX 232), as the Remake page names them.
        m_back = tree.addMenuButton({kPadSide, kButtonY, kButtonWidth, kButtonHeight}, texts.text(232), page);
        m_start = tree.addMenuButton({kPadSide + 6 + kButtonWidth, kButtonY, kButtonWidth, kButtonHeight},
                                     texts.text(231), page);
        restoreSelection(tree); // the catalogue's A-Z order is Remake's default sort
    }

    // Remake keeps one map per radio: the row of the remembered map is selected and scrolled into view when
    // it is in the filtered list, else nothing is selected (a map removed since is simply not found).
    void SingleMapPage::restoreSelection(ui::UiTree& tree) {
        const int filter = tree.radioSelected(m_radio);
        const std::string& name = m_memory.mapPerRadio[static_cast<std::size_t>(filter)];
        m_selected = ui::kNoListKey;
        for (std::size_t i = 0; i < m_entries.size() && !name.empty(); ++i) {
            if (m_entries[i].name == name && passesFilter(m_entries[i], filter)) {
                m_selected = static_cast<int>(i);
                break;
            }
        }
        ui::ColumnListState& list = tree.columnList(m_list);
        list.setSelectedKey(m_selected);
        list.topRow = 0;
        showLocations(tree);
        showSelection(tree);
        showPreview(tree);
        refill(tree); // scrolls the selected row into view
    }

    void SingleMapPage::updateStart(ui::UiTree& tree) {
        tree.control(m_start).enabled = m_selected != ui::kNoListKey && selectedHand().has_value();
    }

    void SingleMapPage::showLocations(ui::UiTree& tree) {
        m_hands.clear();
        std::vector<ui::DropItem> items;
        int selected = -1;
        if (m_selected != ui::kNoListKey) {
            const content::MapLocations& map = m_entries[static_cast<std::size_t>(m_selected)].locations;
            for (std::size_t loc = 0; loc < map.locations.size(); ++loc) {
                if (!map.locations[loc].canBeHuman) {
                    continue;
                }
                if (static_cast<int>(loc) == map.defaultHuman) {
                    selected = static_cast<int>(m_hands.size());
                }
                std::string name = m_locationFormat;
                const std::size_t at = name.find("%d");
                if (at != std::string::npos) {
                    name.replace(at, 2, std::to_string(loc + 1));
                }
                items.push_back({std::move(name), std::nullopt});
                m_hands.push_back(static_cast<std::uint8_t>(loc));
            }
            if (selected < 0 && !items.empty()) {
                selected = 0; // the default location cannot be human: the first one that can
            }
        }
        tree.setDropdownItems(m_location, std::move(items));
        tree.setDropdownSelected(m_location, selected);
        m_chosen = selected;
        tree.control(m_location).enabled = m_hands.size() > 1;
        updateStart(tree);
        showAlliances(tree);
        showColors(tree);
    }

    // Remake's Color dropdown: the map author's colour of the chosen location, a black separator, then the
    // palette without the colours too close to a location only the AI plays. The row index survives a map
    // change; the dropdown is off for a map that blocks colour selection or with a single row.
    void SingleMapPage::showColors(ui::UiTree& tree) {
        std::vector<ui::DropItem> items;
        bool blocked = true;
        const std::optional<std::uint8_t> hand = selectedHand();
        if (hand) {
            const content::MapEntry& entry = m_entries[static_cast<std::size_t>(m_selected)];
            const content::MapLocations& map = entry.locations;
            blocked = entry.texts.blockColorSelection;
            items.push_back({"", locationColor(map.locations[*hand].color, *hand), true});
            items.push_back({"", data::Rgb8{}, false});
            std::vector<data::Rgb8> aiColors;
            for (std::size_t loc = 0; loc < map.locations.size(); ++loc) {
                const content::LocationInfo& info = map.locations[loc];
                if (!info.canBeHuman && (info.canBeClassicAI || info.canBeAdvancedAI)) {
                    aiColors.push_back(locationColor(info.color, loc));
                }
            }
            for (const data::Rgb8& color : content::colorsAwayFrom(m_mpColors, aiColors)) {
                items.push_back({"", color, true});
            }
        }
        const int count = static_cast<int>(items.size());
        tree.setDropdownItems(m_color, std::move(items));
        int selected = count == 0 ? -1 : std::min(m_lastColor, count - 1);
        if (selected == kColorSeparator || (blocked && selected > 0)) {
            selected = 0;
        }
        tree.setDropdownSelected(m_color, selected);
        tree.control(m_color).enabled = !blocked && count > 1;
        m_chosenColor.reset();
        if (tree.control(m_color).enabled && selected > 0) {
            m_chosenColor = tree.dropdownItems(m_color)[static_cast<std::size_t>(selected)].swatch;
        }
    }

    data::Rgb8 SingleMapPage::locationColor(const content::LocationColor& color, std::size_t loc) const {
        switch (color.kind) {
        case content::LocationColor::Kind::Rgb:
            return color.rgb;
        case content::LocationColor::Kind::Palette:
            if (m_palette) {
                return (*m_palette)[static_cast<std::size_t>(color.paletteIndex) & 0xFF];
            }
            break;
        case content::LocationColor::Kind::Default:
            break;
        }
        return loc < m_defaultColors.size() ? m_defaultColors[loc] : data::Rgb8{};
    }

    void SingleMapPage::showAlliances(ui::UiTree& tree) {
        for (auto& row : m_flags) {
            for (const ui::ControlId flag : row) {
                tree.control(flag).visible = false;
            }
        }
        const std::optional<std::uint8_t> hand = selectedHand();
        if (!hand) {
            return;
        }
        const content::MapLocations& map = m_entries[static_cast<std::size_t>(m_selected)].locations;
        std::array<std::size_t, 2> shown{};
        for (std::size_t loc = 0; loc < map.locations.size(); ++loc) {
            if (loc == *hand) {
                continue;
            }
            const bool ally =
                *hand < map.allied.size() && loc < map.allied[*hand].size() && map.allied[*hand][loc];
            const std::size_t row = ally ? 0 : 1;
            if (shown[row] >= m_flags[row].size()) {
                continue;
            }
            ui::Control& flag = tree.control(m_flags[row][shown[row]++]);
            flag.teamColor = locationColor(map.locations[loc].color, loc);
            flag.visible = true;
        }
    }

    std::optional<std::uint8_t> SingleMapPage::selectedHand() const {
        // The tree is not reachable from a const call, so the dropdown's row is mirrored in m_chosen.
        if (m_chosen < 0 || static_cast<std::size_t>(m_chosen) >= m_hands.size()) {
            return std::nullopt;
        }
        return m_hands[static_cast<std::size_t>(m_chosen)];
    }

    void SingleMapPage::showSelection(ui::UiTree& tree) {
        // ADR-0029: a different map resets the fog to its type's default; re-applying the same map keeps the
        // player's choice. The list holds skirmish maps only (campaign missions are not listed), so the
        // default is dynamic.
        if (m_selected != ui::kNoListKey && m_selected != m_fogMap) {
            tree.control(m_dynamicFog).value = 1;
            m_fogDynamic = true;
            m_fogMap = m_selected;
        }
        if (m_selected == ui::kNoListKey) {
            tree.control(m_title).text.clear();
            tree.setMemoText(m_description, {});
            return;
        }
        const content::MapEntry& entry = m_entries[static_cast<std::size_t>(m_selected)];
        tree.control(m_title).text = entry.name;
        std::string text = entry.texts.bigDesc;
        if (!entry.texts.author.empty() || !entry.texts.version.empty()) {
            text += "\n\n";
        }
        if (!entry.texts.author.empty()) {
            text += "[$00B0FF]" + m_authorLabel + ":[] " + entry.texts.author + "\n";
        }
        if (!entry.texts.version.empty()) {
            text += "[$7070FF]" + m_versionLabel + ":[] " + entry.texts.version;
        }
        tree.setMemoText(m_description, std::move(text));
    }

    void SingleMapPage::showPreview(ui::UiTree& tree) {
        const std::optional<std::uint8_t> hand = selectedHand();
        tree.control(m_previewView).visible = false;
        m_hitImage = {};
        if (!hand) {
            return;
        }
        const content::MapEntry& entry = m_entries[static_cast<std::size_t>(m_selected)];
        if (!m_previewMap || m_previewMapPath != entry.mapPath) {
            m_previewMap.reset();
            data::MapReadResult map = data::readMap(entry.mapPath);
            if (!map.ok()) {
                return;
            }
            m_previewMap = std::move(map.file);
            m_previewMapPath = entry.mapPath;
        }
        std::filesystem::path datPath = entry.mapPath;
        datPath.replace_extension(".dat");
        const data::MissionReadResult mission = data::readMission(datPath);
        if (!mission.ok()) {
            return;
        }
        // Remake replaces only the chosen hand's colour with the player's pick.
        const std::vector<content::LocationInfo>& locations = entry.locations.locations;
        std::vector<data::Rgb8> colors;
        for (std::size_t loc = 0; loc < locations.size(); ++loc) {
            colors.push_back(locationColor(locations[loc].color, loc));
        }
        if (m_chosenColor && *hand < colors.size()) {
            colors[*hand] = *m_chosenColor;
        }
        content::MapPreview preview =
            content::renderMapPreview(*m_previewMap, mission.script.commands, m_previewRules, *hand, colors);
        if (preview.image.rgba.empty()) {
            return;
        }
        // Remake's ShowLocs: the markers appear only when there is a location to choose between.
        if (m_hands.size() > 1) {
            for (const std::uint8_t loc : m_hands) {
                const std::optional<content::MapPreviewTile>& start =
                    loc < preview.starts.size() ? preview.starts[loc] : std::nullopt;
                if (start && (start->x != 0 || start->y != 0) && loc < colors.size()) {
                    preview.image.markers.push_back({*start, colors[loc], loc});
                }
            }
        }
        m_hitImage = {preview.image.width, preview.image.height, {}, preview.image.markers};
        m_pendingPreview = std::move(preview.image);
        tree.control(m_previewView).visible = true;
    }

    void SingleMapPage::chooseLocation(ui::UiTree& tree, int index) {
        m_chosen = index;
        updateStart(tree);
        showAlliances(tree);
        showColors(tree); // row 0 follows the chosen location
        showPreview(tree);
    }

    void SingleMapPage::refill(ui::UiTree& tree) {
        // Ascending is the visible order Remake gives a first click: build before fight, few to many
        // locations, A-Z (the catalogue order), small to large.
        std::vector<int> order;
        for (std::size_t i = 0; i < m_entries.size(); ++i) {
            if (passesFilter(m_entries[i], tree.radioSelected(m_radio))) {
                order.push_back(static_cast<int>(i));
            }
        }
        const auto value = [this](int index) {
            const content::MapEntry& e = m_entries[static_cast<std::size_t>(index)];
            switch (m_sortColumn) {
            case 0:
                return static_cast<std::int64_t>(e.fightMode);
            case 1:
                return static_cast<std::int64_t>(e.locCount);
            case 3:
                return static_cast<std::int64_t>(e.sizeX) * e.sizeY;
            default:
                return static_cast<std::int64_t>(index);
            }
        };
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return m_sortDescending ? value(a) > value(b) : value(a) < value(b);
        });
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        for (const int index : order) {
            const content::MapEntry& entry = m_entries[static_cast<std::size_t>(index)];
            const render::UiSpriteId icon = tree.gui(entry.fightMode ? kFightIcon : kBuildIcon);
            list.addRow(index,
                        {"", std::to_string(entry.locCount), entry.name,
                         content::mapSizeText(entry.sizeX, entry.sizeY)},
                        {icon}, content::mapSubText(entry.texts.smallDesc));
        }
        list.sortColumn = m_sortColumn;
        list.sortDescending = m_sortDescending;
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
    }

    void SingleMapPage::sortBy(ui::UiTree& tree, int column) {
        m_sortDescending = column == m_sortColumn && !m_sortDescending;
        m_sortColumn = column;
        refill(tree);
    }

    SingleMapAction SingleMapPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected = select.key;
                if (m_selected != ui::kNoListKey) {
                    m_memory.mapPerRadio[static_cast<std::size_t>(m_memory.mapRadio)] =
                        m_entries[static_cast<std::size_t>(m_selected)].name;
                }
                showLocations(tree);
                showSelection(tree);
                showPreview(tree);
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_radio) {
                m_memory.mapRadio = tree.radioSelected(m_radio);
                restoreSelection(tree);
            }
        }
        for (const ui::UiDropChange& change : update.dropChanges) {
            if (change.control == m_location) {
                chooseLocation(tree, change.index);
            } else if (change.control == m_color) {
                // Not rebuilt: the list may be open and scrolled.
                m_lastColor = change.index;
                m_chosenColor =
                    change.index > 0
                        ? tree.dropdownItems(m_color)[static_cast<std::size_t>(change.index)].swatch
                        : std::nullopt;
                showPreview(tree);
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (change.control == m_dynamicFog) {
                m_fogDynamic = change.checked;
            }
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control == m_list) {
                sortBy(tree, click.column);
            }
        }
        // A double-click or Enter on a row is Start, which a disabled Start ignores.
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_start).enabled) {
                return SingleMapAction::Start;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_previewView) {
                // A click on a marker picks its location, as the dropdown would.
                const ui::Box box = tree.absoluteBox(m_previewView);
                const std::optional<int> loc =
                    content::markerAt(m_hitImage, kPreviewSize, content::kMapPreviewMarkerRadius,
                                      click.x - box.x, click.y - box.y);
                const auto row = loc ? std::ranges::find(m_hands, *loc) : m_hands.end();
                if (row != m_hands.end() && static_cast<int>(row - m_hands.begin()) != m_chosen) {
                    const int index = static_cast<int>(row - m_hands.begin());
                    tree.setDropdownSelected(m_location, index);
                    chooseLocation(tree, index);
                }
            }
            if (click.control == m_start) {
                return SingleMapAction::Start;
            }
            if (click.control == m_back) {
                return SingleMapAction::Back;
            }
        }
        return SingleMapAction::None;
    }

    std::filesystem::path SingleMapPage::selectedMapPath() const {
        return m_selected == ui::kNoListKey ? std::filesystem::path{}
                                            : m_entries[static_cast<std::size_t>(m_selected)].mapPath;
    }

    bool SingleMapPage::selectedFightMode() const {
        return m_selected != ui::kNoListKey && m_entries[static_cast<std::size_t>(m_selected)].fightMode;
    }

}
