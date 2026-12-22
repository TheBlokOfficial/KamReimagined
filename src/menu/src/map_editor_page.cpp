#include <kr/menu/lobby_setup.hpp>
#include <kr/menu/location_color.hpp>
#include <kr/menu/map_description.hpp>
#include <kr/menu/map_editor_page.hpp>

#include <algorithm>
#include <system_error>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kSizeStep = 32; // the offered sides are 32, 64, ... 256 tiles
        constexpr int kSizeCount = 8;
        constexpr int kDefaultPlayers = 6;
        constexpr int kMaxPlayerCount = 12;
        constexpr int kEmptyStarSprite = 85;             // rxGuiMain, a map that is not a favourite
        constexpr int kBuildIcon = 657;                  // rxGui
        constexpr int kFightIcon = 658;                  // rxGui
        constexpr std::uint32_t kRowColor = 0xFF9CF6FFU; // ABGR, the colour of a map that ships with the game
        constexpr int kPreviewSize = 191;
        constexpr int kLabelLine = 20;
        // The info panel, in page coordinates, and its controls relative to it.
        constexpr ui::Box kInfoBox{768, 50, 199, 688};
        constexpr int kTypeY = 209;
        constexpr int kReadmeY = 663;
        constexpr int kMemoHeight = 479;
        constexpr int kMemoHeightWithReadme = 449;
        constexpr int kMemoRowHeight = 16;

        constexpr std::array<const char*, 6> kSizeClasses{"XS", "S", "M", "L", "XL", "XXL"};

        int textWidth(const ui::UiTree& tree, ui::FontId font, const std::string& text, int fallback) {
            const ui::UiFont& source = tree.assets().fonts[static_cast<std::size_t>(font)];
            return source.font != nullptr ? ui::measureText(*source.font, source.atlasSet, text).width
                                          : fallback;
        }

        ui::ControlId addRadio(ui::UiTree& tree, ui::Box box, ui::ControlId page, ui::FontId font,
                               std::vector<std::string> items, int selected) {
            const ui::ControlId radio = tree.addRadioGroup(box, page);
            tree.control(radio).font = font;
            tree.setRadioItems(radio, std::move(items));
            tree.setRadioSelected(radio, selected);
            return radio;
        }

        // A map's readme is a PDF next to it, named after it, with an optional language code.
        bool hasReadme(const content::MapEntry& entry) {
            std::error_code error;
            const std::string prefix = entry.name + ".";
            for (std::filesystem::directory_iterator it{entry.mapPath.parent_path(), error}, end;
                 !error && it != end; it.increment(error)) {
                const std::filesystem::path file = it->path().filename();
                if (file.extension() == ".pdf" && file.string().starts_with(prefix)) {
                    return true;
                }
            }
            return false;
        }

        int humanLocations(const content::MapEntry& entry) {
            return static_cast<int>(
                std::ranges::count_if(entry.locations.locations,
                                      [](const content::LocationInfo& info) { return info.canBeHuman; }));
        }

    }

    MapEditorPage::MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& maps, const content::MapCatalog& mpMaps,
                                 const content::ImportData& importData,
                                 const content::MapPreviewRules& previewRules)
        : m_entries{maps.maps(), mpMaps.maps()}, m_defaultColors(content::defaultPlayerColors(importData)),
          m_palette(importData.palette), m_previewRules(previewRules), m_authorLabel(texts.text(1148)),
          m_versionLabel(texts.text(1427)), m_coopText(texts.text(571)), m_specialText(texts.text(572)),
          m_playableText(texts.text(1124)) {
        const auto label = [&](ui::Box box, int text) {
            tree.addLabel(box, texts.text(text), ui::FontId::Outline, page);
        };
        const auto checkbox = [&](ui::Box box, std::string caption, ui::FontId font, bool checked) {
            const ui::ControlId id = tree.addCheckbox(box, std::move(caption), page);
            tree.control(id).font = font;
            tree.control(id).value = checked ? 1 : 0;
            m_filterChecks.push_back(id);
        };

        // The filters.
        label({66, 30, 220, 20}, 1168);
        tree.addBevel({60, 50, 220, 68}, page);
        m_kind = addRadio(tree, {70, 58, 200, 60}, page, ui::FontId::Grey,
                          {texts.text(590), texts.text(1118), texts.text(822)}, 0);
        tree.setRadioItemEnabled(m_kind, 2, false); // there is no folder of downloaded maps
        tree.addBevel({60, 126, 220, 48}, page);
        m_mode = addRadio(tree, {70, 134, 200, 40}, page, ui::FontId::Grey,
                          {texts.text(569), texts.text(570)}, -1);
        tree.setRadioAllowUncheck(m_mode, true);
        tree.addBevel({60, 182, 220, 48}, page);
        m_tag = addRadio(tree, {70, 190, 200, 40}, page, ui::FontId::Grey, {texts.text(572), texts.text(571)},
                         -1);
        tree.setRadioAllowUncheck(m_tag, true);
        tree.setRadioItemEnabled(m_tag, 1, false); // no single-player map is co-operative
        tree.addBevel({60, 238, 220, 61}, page);
        checkbox({70, 246, 200, 20}, texts.text(1170), ui::FontId::Grey, false);
        const ui::ControlId players = tree.addTrackBar({70, 274, 200, 20}, kMaxPlayerCount - 1, page);
        ui::Control& slider = tree.control(players);
        slider.value = kDefaultPlayers - 1;
        slider.thumbText = std::to_string(kDefaultPlayers);
        slider.thumbWidth =
            textWidth(tree, ui::FontId::Metal, std::to_string(kMaxPlayerCount), 0) + 24; // fits two digits
        slider.enabled = false;
        tree.addBevel({60, 307, 220, 48}, page);
        for (std::size_t i = 0; i < kSizeClasses.size(); ++i) {
            const int column = static_cast<int>(i) / 2;
            const int row = static_cast<int>(i) % 2;
            checkbox({70 + column * 70, 315 + row * 20, 60, 20}, kSizeClasses[i], ui::FontId::Metal, true);
        }
        tree.addMenuButton({60, 363, 220, 20}, texts.text(1169), page);

        // The new map.
        label({66, 394, 188, 20}, 294);
        tree.addBevel({60, 414, 220, 250}, page);
        label({68, 422, 88, 20}, 295);
        label({178, 422, 88, 20}, 296);
        std::vector<std::string> sides;
        for (int i = 1; i <= kSizeCount; ++i) {
            sides.push_back(std::to_string(i * kSizeStep));
        }
        const int boxWidth = textWidth(tree, ui::FontId::Grey, "256", 21) + 50;
        for (std::size_t side = 0; side < m_size.size(); ++side) {
            const int x = side == 0 ? 68 : 178;
            m_sizeRadios[side] = addRadio(tree, {side == 0 ? 70 : 180, 446, 88, 180}, page, ui::FontId::Metal,
                                          sides, m_size[side] / kSizeStep - 1);
            const ui::ControlId minus = tree.addGameButton({x, 632, 20, 20}, "-", page);
            tree.control(minus).font = ui::FontId::Metal;
            m_sizeEdits[side] = tree.addEdit({x + 20, 632, boxWidth - 40, 20}, page);
            tree.setEditLimits(m_sizeEdits[side], 3, ui::AllowedChars::Digits);
            tree.setEditText(m_sizeEdits[side], std::to_string(m_size[side]));
            const ui::ControlId plus = tree.addGameButton({x + boxWidth - 20, 632, 20, 20}, "+", page);
            tree.control(plus).font = ui::FontId::Metal;
        }
        m_create = tree.addMenuButton({60, 672, 220, 30}, texts.text(297), page);
        m_back = tree.addMenuButton({60, 708, 220, 30}, texts.text(232), page);

        // The map list.
        label({311, 30, 428, 20}, 298);
        m_list = tree.addColumnList({305, 50, 440, 576}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = 20;
        list.headerHeight = 24;
        list.hintWhenShort = true;
        list.columns = {{0, ""},
                        {22, ""},
                        {44, texts.text(287)},
                        {310, texts.text(1356)},
                        {335, "#"},
                        {360, texts.text(288)}};
        m_load = tree.addMenuButton({305, 636, 440, 30}, texts.text(299), page);
        const ui::ControlId rename = tree.addMenuButton({305, 672, 440, 30}, texts.text(1033), page);
        tree.control(rename).enabled = false;
        const ui::ControlId remove = tree.addMenuButton({305, 708, 440, 30}, texts.text(805), page);
        tree.control(remove).enabled = false;

        // The selected map.
        m_info = tree.addPanel(kInfoBox, page);
        tree.addBevel({0, 0, 199, 199}, m_info);
        m_previewView = tree.addMinimap({4, 4, kPreviewSize, kPreviewSize}, m_info);
        m_type = tree.addLabel({0, kTypeY, kInfoBox.width, kLabelLine}, "", ui::FontId::Metal, m_info);
        m_description =
            tree.addMemo({0, kTypeY, kInfoBox.width, kMemoHeight}, ui::FontId::Game, m_info, kMemoRowHeight);
        m_readme = tree.addMenuButton({0, kReadmeY, kInfoBox.width, 25}, texts.text(825), m_info);
        tree.control(m_readme).enabled = false; // there is no PDF viewer

        refill(tree);
    }

    void MapEditorPage::refill(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        const std::vector<content::MapEntry>& entries = m_entries[m_shownKind];
        std::vector<std::size_t> order(entries.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b) {
            return naturalLess(entries[a].name, entries[b].name);
        });
        const std::vector<std::uint32_t> colors(list.columns.size(), kRowColor);
        for (const std::size_t i : order) {
            const content::MapEntry& entry = entries[i];
            list.addRow(static_cast<int>(i),
                        {"", "", entry.name, std::to_string(humanLocations(entry)),
                         std::to_string(entry.locCount), content::mapSizeText(entry.sizeX, entry.sizeY)},
                        {tree.guiMain(kEmptyStarSprite), tree.gui(entry.fightMode ? kFightIcon : kBuildIcon)},
                        {}, colors);
        }
        list.setSelectedKey(m_selected[m_shownKind]);
        list.topRow = 0;
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
        showSelection(tree);
    }

    void MapEditorPage::showSelection(ui::UiTree& tree) {
        const int selected = m_selected[m_shownKind];
        tree.control(m_load).enabled = selected != ui::kNoListKey;
        tree.control(m_info).visible = selected != ui::kNoListKey;
        m_preview = {};
        m_previewPending = false;
        if (selected == ui::kNoListKey) {
            tree.setMemoText(m_description, {});
            return;
        }
        const content::MapEntry& entry = m_entries[m_shownKind][static_cast<std::size_t>(selected)];

        std::string type;
        int lines = 0;
        for (const auto& [shown, text] :
             {std::pair{entry.texts.coop, &m_coopText}, std::pair{entry.texts.special, &m_specialText},
              std::pair{entry.texts.playableAsSp, &m_playableText}}) {
            if (shown) {
                type += lines++ == 0 ? "" : "\n";
                type += *text;
            }
        }
        ui::Control& label = tree.control(m_type);
        label.visible = lines > 0;
        label.text = std::move(type);
        label.box.height = lines * kLabelLine;

        const bool readme = hasReadme(entry);
        tree.control(m_readme).visible = readme;
        ui::Box& memo = tree.control(m_description).box;
        memo.y = kTypeY + lines * kLabelLine;
        memo.height = (readme ? kMemoHeightWithReadme : kMemoHeight) - lines * kLabelLine;
        tree.setMemoText(m_description, mapDescription(entry.texts, m_authorLabel, m_versionLabel));

        showPreview(tree, entry);
    }

    // Revealed for no location in particular and without start markers: nobody plays the map from here.
    void MapEditorPage::showPreview(ui::UiTree& tree, const content::MapEntry& entry) {
        tree.control(m_previewView).visible = false;
        const data::MapReadResult map = data::readMap(entry.mapPath);
        std::filesystem::path datPath = entry.mapPath;
        datPath.replace_extension(".dat");
        const data::MissionReadResult mission = data::readMission(datPath);
        if (!map.ok() || !mission.ok()) {
            return;
        }
        std::vector<data::Rgb8> colors;
        const std::vector<content::LocationInfo>& locations = entry.locations.locations;
        for (std::size_t loc = 0; loc < locations.size(); ++loc) {
            colors.push_back(locationColor(locations[loc].color, loc, m_defaultColors, m_palette));
        }
        content::MapPreview preview = content::renderMapPreview(map.file, mission.script.commands,
                                                                m_previewRules, std::nullopt, colors);
        if (preview.image.rgba.empty()) {
            return;
        }
        m_preview = std::move(preview.image);
        m_previewPending = true;
        tree.control(m_previewView).visible = true;
    }

    std::optional<content::MapPreviewImage> MapEditorPage::takePreview() {
        if (!m_previewPending) {
            return std::nullopt;
        }
        m_previewPending = false;
        return m_preview;
    }

    MapEditorAction MapEditorPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected[m_shownKind] = select.key;
                showSelection(tree);
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_kind) {
                m_shownKind = static_cast<std::size_t>(change.index);
                tree.setRadioItemEnabled(m_tag, 1, m_shownKind != 0);
                refill(tree);
            } else if (change.control == m_mode || change.control == m_tag) {
                tree.setRadioSelected(change.control, -1); // the list is not filtered: nothing gets checked
            }
            for (std::size_t side = 0; side < m_sizeRadios.size(); ++side) {
                if (change.control == m_sizeRadios[side]) {
                    m_size[side] = (change.index + 1) * kSizeStep;
                    tree.setEditText(m_sizeEdits[side], std::to_string(m_size[side]));
                }
            }
        }
        for (const ui::UiCheckChange& change : update.checkChanges) {
            if (std::ranges::find(m_filterChecks, change.control) != m_filterChecks.end()) {
                // The list is not filtered, so the box keeps its state.
                tree.control(change.control).value = change.checked ? 0 : 1;
            }
        }
        // A size is chosen by its radio only, so a field takes no typing.
        if (std::ranges::find(m_sizeEdits, tree.focusedEdit()) != m_sizeEdits.end()) {
            tree.clearFocus();
        }
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_load).enabled) {
                return MapEditorAction::Load;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_create) {
                return MapEditorAction::Create;
            }
            if (click.control == m_load) {
                return MapEditorAction::Load;
            }
            if (click.control == m_back) {
                return MapEditorAction::Back;
            }
        }
        return MapEditorAction::None;
    }

    EditorSource MapEditorPage::source(MapEditorAction action) const {
        EditorSource result;
        if (action == MapEditorAction::Load) {
            const auto index = static_cast<std::size_t>(m_selected[m_shownKind]);
            result.mapPath = m_entries[m_shownKind][index].mapPath;
            result.multiplayer = m_shownKind == 1;
        } else {
            result.width = m_size[0];
            result.height = m_size[1];
        }
        return result;
    }

}
