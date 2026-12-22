#include <kr/data/own_texts.hpp>
#include <kr/menu/location_color.hpp>
#include <kr/menu/map_description.hpp>
#include <kr/menu/map_editor_page.hpp>
#include <kr/menu/save_name.hpp>
#include <kr/platform/recycle.hpp>

#include <algorithm>
#include <numeric>
#include <system_error>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kDefaultPlayers = 6;
        constexpr int kMaxPlayerCount = 12;
        constexpr int kEmptyStarSprite = 85; // rxGuiMain, a map that is not a favourite
        constexpr int kFavouriteStarSprite = 77;
        constexpr float kStarHoverLift = 0.4F;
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
        // The line under Delete that says why a rename or delete failed.
        constexpr ui::Box kMessageBox{305, 740, 440, 28};
        constexpr ui::Box kRenameForm{kPageWidth / 2 - 150, kPageHeight / 2 - 90, 300, 170};
        constexpr std::uint32_t kRenameTitle = 1033;  // "Rename Map"
        constexpr std::uint32_t kRenameName = 835;    // "Name:"
        constexpr std::uint32_t kRenameConfirm = 836; // "Confirm"
        constexpr std::uint32_t kDeleteTitle = 805;   // "Delete Map"
        constexpr std::uint32_t kDeleteYes = 323;     // "Delete"
        constexpr std::uint32_t kCancel = 324;        // "Cancel"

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

        // Maps of the two folders may share a name.
        std::string favouriteKey(int kind, const std::string& name) {
            return (kind == 0 ? "Maps/" : "MapsMP/") + name;
        }

    }

    MapEditorPage::MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& maps, const content::MapCatalog& mpMaps,
                                 const content::ImportData& importData,
                                 const content::MapPreviewRules& previewRules, const data::MenuMemory& memory,
                                 core::Logger& log)
        : m_texts(texts), m_log(log), m_dirs{maps.directory(), mpMaps.directory()},
          m_disk{.isLink = platform::isLink, .discard = platform::moveToRecycleBin},
          m_entries{maps.maps(), mpMaps.maps()}, m_selected(memory.editorMaps),
          m_favourites(memory.favouriteMaps), m_size{memory.editorWidth, memory.editorHeight},
          m_defaultColors(content::defaultPlayerColors(importData)), m_palette(importData.palette),
          m_previewRules(previewRules), m_authorLabel(texts.text(1148)), m_versionLabel(texts.text(1427)),
          m_coopText(texts.text(571)), m_specialText(texts.text(572)), m_playableText(texts.text(1124)) {
        m_filter.kind = std::clamp(memory.editorKind, 0, static_cast<int>(kKindCount) - 1);
        m_shown.first = m_filter.kind;
        const auto label = [&](ui::Box box, int text) {
            tree.addLabel(box, texts.text(text), ui::FontId::Outline, page);
        };
        const auto checkbox = [&](ui::Box box, std::string caption, ui::FontId font, bool checked) {
            const ui::ControlId id = tree.addCheckbox(box, std::move(caption), page);
            tree.control(id).font = font;
            tree.control(id).value = checked ? 1 : 0;
            return id;
        };

        // The filters.
        label({66, 30, 220, 20}, 1168);
        tree.addBevel({60, 50, 220, 68}, page);
        m_kind = addRadio(tree, {70, 58, 200, 60}, page, ui::FontId::Grey,
                          {texts.text(590), texts.text(1118), texts.text(822)}, m_filter.kind);
        tree.setRadioItemEnabled(m_kind, 2, false); // there is no folder of downloaded maps
        tree.addBevel({60, 126, 220, 48}, page);
        m_mode = addRadio(tree, {70, 134, 200, 40}, page, ui::FontId::Grey,
                          {texts.text(569), texts.text(570)}, -1);
        tree.setRadioAllowUncheck(m_mode, true);
        tree.addBevel({60, 182, 220, 48}, page);
        m_tag = addRadio(tree, {70, 190, 200, 40}, page, ui::FontId::Grey, {texts.text(572), texts.text(571)},
                         -1);
        tree.setRadioAllowUncheck(m_tag, true);
        tree.setRadioItemEnabled(m_tag, 1, m_filter.kind != 0); // no single-player map is co-operative
        tree.addBevel({60, 238, 220, 61}, page);
        m_byPlayers = checkbox({70, 246, 200, 20}, texts.text(1170), ui::FontId::Grey, false);
        m_players = tree.addTrackBar({70, 274, 200, 20}, kMaxPlayerCount - 1, page);
        ui::Control& slider = tree.control(m_players);
        slider.value = kDefaultPlayers - 1;
        slider.thumbText = std::to_string(kDefaultPlayers);
        slider.thumbWidth =
            textWidth(tree, ui::FontId::Metal, std::to_string(kMaxPlayerCount), 0) + 24; // fits two digits
        slider.enabled = false;
        tree.addBevel({60, 307, 220, 48}, page);
        for (std::size_t i = 0; i < kSizeClasses.size(); ++i) {
            const int column = static_cast<int>(i) / 2;
            const int row = static_cast<int>(i) % 2;
            m_sizeChecks[i] = checkbox({70 + column * 70, 315 + row * 20, 60, 20}, kSizeClasses[i],
                                       ui::FontId::Metal, true);
        }
        m_reset = tree.addMenuButton({60, 363, 220, 20}, texts.text(1169), page);

        // The new map.
        label({66, 394, 188, 20}, 294);
        tree.addBevel({60, 414, 220, 250}, page);
        label({68, 422, 88, 20}, 295);
        label({178, 422, 88, 20}, 296);
        std::vector<std::string> sides;
        for (int side = kMapSideStep; side <= kMaxMapSide; side += kMapSideStep) {
            sides.push_back(std::to_string(side));
        }
        const int boxWidth = textWidth(tree, ui::FontId::Grey, "256", 21) + 50;
        for (std::size_t side = 0; side < m_size.size(); ++side) {
            const int x = side == 0 ? 68 : 178;
            m_size[side] = clampMapSide(m_size[side]);
            m_sizeRadios[side] = addRadio(tree, {side == 0 ? 70 : 180, 446, 88, 180}, page, ui::FontId::Metal,
                                          sides, mapSideRadio(m_size[side]));
            m_minus[side] = tree.addGameButton({x, 632, 20, 20}, "-", page);
            tree.control(m_minus[side]).font = ui::FontId::Metal;
            m_sizeEdits[side] = tree.addEdit({x + 20, 632, boxWidth - 40, 20}, page);
            tree.setEditLimits(m_sizeEdits[side], 3, ui::AllowedChars::Digits);
            tree.setEditText(m_sizeEdits[side], std::to_string(m_size[side]));
            m_plus[side] = tree.addGameButton({x + boxWidth - 20, 632, 20, 20}, "+", page);
            tree.control(m_plus[side]).font = ui::FontId::Metal;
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
        list.searchColumn = kEditorColumnTitle;
        list.columns = {{0, ""},
                        {22, ""},
                        {44, texts.text(287)},
                        {310, texts.text(1356)},
                        {335, "#"},
                        {360, texts.text(288)}};
        list.columns[kEditorColumnFavourite].action = true;
        list.columns[kEditorColumnFavourite].hoverLift = kStarHoverLift;
        m_load = tree.addMenuButton({305, 636, 440, 30}, texts.text(299), page);
        m_renameButton = tree.addMenuButton({305, 672, 440, 30}, texts.text(kRenameTitle), page);
        m_deleteButton = tree.addMenuButton({305, 708, 440, 30}, texts.text(kDeleteTitle), page);
        m_message = tree.addLabel(kMessageBox, "", ui::FontId::Grey, page, ui::TextAlign::Center);
        tree.control(m_message).wrap = true;

        // The selected map.
        m_info = tree.addPanel(kInfoBox, page);
        tree.addBevel({0, 0, 199, 199}, m_info);
        m_previewView = tree.addMinimap({4, 4, kPreviewSize, kPreviewSize}, m_info);
        m_type = tree.addLabel({0, kTypeY, kInfoBox.width, kLabelLine}, "", ui::FontId::Metal, m_info);
        m_description =
            tree.addMemo({0, kTypeY, kInfoBox.width, kMemoHeight}, ui::FontId::Game, m_info, kMemoRowHeight);
        m_readme = tree.addMenuButton({0, kReadmeY, kInfoBox.width, 25}, texts.text(825), m_info);
        tree.control(m_readme).enabled = false; // there is no PDF viewer
        // Empty until a map is selected, the frames around them staying.
        tree.control(m_previewView).visible = false;
        tree.control(m_type).visible = false;
        tree.control(m_readme).visible = false;

        addPopups(tree, page, texts);

        for (std::size_t kind = 0; kind < kKindCount; ++kind) {
            m_order[kind].resize(m_entries[kind].size());
            std::iota(m_order[kind].begin(), m_order[kind].end(), 0);
        }
        sortShownKind();
        refill(tree);
    }

    MapEditorFilter MapEditorPage::readFilter(const ui::UiTree& tree) const {
        MapEditorFilter filter;
        filter.kind = tree.radioSelected(m_kind);
        filter.mode = tree.radioSelected(m_mode);
        filter.tag = tree.radioSelected(m_tag);
        if (tree.control(m_byPlayers).value != 0) {
            filter.players = tree.control(m_players).value + 1;
        }
        for (std::size_t i = 0; i < m_sizeChecks.size(); ++i) {
            filter.sizes[i] = tree.control(m_sizeChecks[i]).value != 0;
        }
        return filter;
    }

    std::vector<bool> MapEditorPage::favouriteFlags() const {
        const auto kind = static_cast<std::size_t>(m_filter.kind);
        std::vector<bool> flags;
        flags.reserve(m_entries[kind].size());
        for (const content::MapEntry& entry : m_entries[kind]) {
            flags.push_back(std::ranges::find(m_favourites, favouriteKey(m_filter.kind, entry.name)) !=
                            m_favourites.end());
        }
        return flags;
    }

    void MapEditorPage::sortShownKind() {
        const auto kind = static_cast<std::size_t>(m_filter.kind);
        sortEditorMaps(m_order[kind], m_entries[kind], favouriteFlags(), m_sortColumn, m_sortReversed);
    }

    void MapEditorPage::refill(ui::UiTree& tree, bool keepScroll) {
        const auto kind = static_cast<std::size_t>(m_filter.kind);
        const std::vector<content::MapEntry>& entries = m_entries[kind];
        const std::vector<bool> favourite = favouriteFlags();
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        list.sortColumn = m_sortColumn;
        list.sortDescending = !m_sortReversed; // the first click on a column shows the arrow pointing down
        const std::vector<std::uint32_t> colors(list.columns.size(), kRowColor);
        const int current = m_shown.first == m_filter.kind ? m_shown.second : ui::kNoListKey;
        int remembered = ui::kNoListKey;
        for (const int index : m_order[kind]) {
            const content::MapEntry& entry = entries[static_cast<std::size_t>(index)];
            if (entry.name == m_selected[kind]) {
                remembered = index;
            }
            if (!passesEditorFilter(entry, m_filter)) {
                continue;
            }
            const int star =
                favourite[static_cast<std::size_t>(index)] ? kFavouriteStarSprite : kEmptyStarSprite;
            list.addRow(index,
                        {"", "", entry.name, std::to_string(editorHumanLocations(entry)),
                         std::to_string(entry.locCount), content::mapSizeText(entry.sizeX, entry.sizeY)},
                        {tree.guiMain(star), tree.gui(entry.fightMode ? kFightIcon : kBuildIcon)}, {},
                        colors);
        }
        // The map on show stays while listed. A page or a list kind with none yet opens on the remembered
        // one; otherwise, and when that one is not listed either, on the first.
        list.setSelectedKey(current != ui::kNoListKey ? current : remembered);
        if (list.selectedRow() < 0 && !list.rows().empty()) {
            list.setSelectedKey(list.rows().front().key);
        }
        if (!keepScroll) {
            list.topRow = 0;
            if (list.selectedRow() >= 0) {
                list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
            }
        }
        showSelection(tree);
    }

    void MapEditorPage::showSelection(ui::UiTree& tree) {
        const ui::ColumnListState& list = tree.columnList(m_list);
        const int selected = list.selectedRow() >= 0 ? list.selectedKey() : ui::kNoListKey;
        tree.control(m_load).enabled = selected != ui::kNoListKey;
        const bool own =
            selected != ui::kNoListKey &&
            content::isOwnMap(
                m_entries[static_cast<std::size_t>(m_filter.kind)][static_cast<std::size_t>(selected)]
                    .mapPath,
                m_dirs, m_disk);
        tree.control(m_renameButton).enabled = own;
        tree.control(m_deleteButton).enabled = own;
        // Reading and rendering a map takes too long to repeat for the one already shown.
        const std::pair<int, int> shown{m_filter.kind, selected};
        if (shown == m_shown) {
            return;
        }
        m_shown = shown;
        tree.control(m_message).text.clear();
        m_preview = {};
        m_previewPending = false;
        if (selected == ui::kNoListKey) {
            tree.control(m_previewView).visible = false;
            tree.control(m_type).visible = false;
            tree.control(m_readme).visible = false;
            ui::Box& memo = tree.control(m_description).box;
            memo.y = kTypeY;
            memo.height = kMemoHeight;
            tree.setMemoText(m_description, {});
            return;
        }
        const content::MapEntry& entry =
            m_entries[static_cast<std::size_t>(m_filter.kind)][static_cast<std::size_t>(selected)];

        std::string type;
        int lines = 0;
        for (const auto& [present, text] :
             {std::pair{entry.texts.coop, &m_coopText}, std::pair{entry.texts.special, &m_specialText},
              std::pair{entry.texts.playableAsSp, &m_playableText}}) {
            if (present) {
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

    // The whole map without fog or start markers: nobody plays the map from here, it is looked at to be
    // edited.
    void MapEditorPage::showPreview(ui::UiTree& tree, const content::MapEntry& entry) {
        tree.control(m_previewView).visible = false;
        const std::optional<content::MapPreviewSource> source =
            content::readMapPreview(entry.mapPath, m_previewRules);
        if (!source) {
            return;
        }
        std::vector<data::Rgb8> colors;
        const std::vector<content::LocationInfo>& locations = entry.locations.locations;
        for (std::size_t loc = 0; loc < locations.size(); ++loc) {
            colors.push_back(locationColor(locations[loc].color, loc, m_defaultColors, m_palette));
        }
        content::MapPreview preview =
            content::renderMapPreview(*source, m_previewRules, std::nullopt, colors, true);
        if (preview.image.rgba.empty()) {
            return;
        }
        m_preview = std::move(preview.image);
        m_previewPending = true;
        tree.control(m_previewView).visible = true;
    }

    void MapEditorPage::addPopups(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts) {
        m_deletePopup =
            ui::addPopup(tree, page, kPageWidth, kPageHeight,
                         {texts.text(kDeleteTitle), "", texts.text(kDeleteYes), texts.text(kCancel)});

        m_renamePopup = ui::addFormPopup(tree, page, kRenameForm);
        tree.addLabel({0, 10, kRenameForm.width, 20}, texts.text(kRenameTitle), ui::FontId::Outline,
                      m_renamePopup, ui::TextAlign::Center);
        tree.addLabel({15, 48, 60, 20}, texts.text(kRenameName), ui::FontId::Metal, m_renamePopup);
        m_renameEdit = tree.addEdit({80, 45, 205, 20}, m_renamePopup);
        tree.setEditLimits(m_renameEdit, kMaxSaveNameLength, ui::AllowedChars::Ansi7);
        m_renameNote =
            tree.addLabel({15, 75, 270, 40}, "", ui::FontId::Grey, m_renamePopup, ui::TextAlign::Center);
        tree.control(m_renameNote).wrap = true;
        m_renameConfirm = tree.addMenuButton({15, 125, 130, 30}, texts.text(kRenameConfirm), m_renamePopup);
        m_renameCancel = tree.addMenuButton({155, 125, 130, 30}, texts.text(kCancel), m_renamePopup);
    }

    const content::MapEntry& MapEditorPage::shownEntry() const {
        return m_entries[static_cast<std::size_t>(m_shown.first)][static_cast<std::size_t>(m_shown.second)];
    }

    void MapEditorPage::openRename(ui::UiTree& tree) {
        tree.control(m_message).text.clear();
        tree.setEditText(m_renameEdit, shownEntry().name);
        m_popupOpen = PopupKind::Rename;
        ui::showPopup(tree, m_renamePopup);
        tree.focusEdit(m_renameEdit);
        checkNewName(tree);
    }

    void MapEditorPage::openDelete(ui::UiTree& tree) {
        tree.control(m_message).text.clear();
        tree.control(m_deletePopup.question).text =
            m_texts.text(data::kTextMapDeleteQuestion, shownEntry().name);
        m_popupOpen = PopupKind::Delete;
        ui::showPopup(tree, m_deletePopup);
    }

    void MapEditorPage::closePopup(ui::UiTree& tree) {
        if (tree.focusedEdit() == m_renameEdit) {
            tree.clearFocus();
        }
        ui::hidePopup(tree, m_renamePopup);
        ui::hidePopup(tree, m_deletePopup);
        m_popupOpen = PopupKind::None;
    }

    bool MapEditorPage::checkNewName(ui::UiTree& tree) {
        const std::string& name = tree.editText(m_renameEdit);
        const bool unchanged = name == shownEntry().name;
        std::string note;
        if (!unchanged && !isValidSaveName(name)) {
            note = m_texts.text(data::kTextEditorBadName);
        } else if (!unchanged && content::isMapNameTaken(name, m_dirs)) {
            note = m_texts.text(data::kTextEditorNameTaken);
        }
        const bool accepted = !unchanged && note.empty();
        tree.control(m_renameNote).text = std::move(note);
        tree.control(m_renameConfirm).enabled = accepted;
        return accepted;
    }

    MapEditorAction MapEditorPage::updatePopup(ui::UiTree& tree, const ui::UiUpdate& update) {
        const bool renaming = m_popupOpen == PopupKind::Rename;
        const ui::ControlId yesButton = renaming ? m_renameConfirm : m_deletePopup.yes;
        const ui::ControlId noButton = renaming ? m_renameCancel : m_deletePopup.no;
        const bool accepted = !renaming || checkNewName(tree);
        bool yes = update.modalKey == ui::ModalKey::Confirm;
        bool no = update.modalKey == ui::ModalKey::Cancel;
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left) {
                yes = yes || click.control == yesButton;
                no = no || click.control == noButton;
            }
        }
        if (no) {
            closePopup(tree);
        } else if (yes && accepted) {
            return renaming ? renameShown(tree) : deleteShown(tree);
        }
        return MapEditorAction::None;
    }

    MapEditorAction MapEditorPage::renameShown(ui::UiTree& tree) {
        using Status = content::MapFileResult::Status;
        const content::MapEntry& entry = shownEntry();
        const std::string name = tree.editText(m_renameEdit);
        const content::MapFileResult result = content::renameMap(entry.mapPath, name, m_dirs, m_disk);
        if (result.status == Status::BadName || result.status == Status::NameTaken) {
            checkNewName(tree);
            return MapEditorAction::None;
        }
        closePopup(tree);
        if (result.status == Status::Done) {
            std::ranges::replace(m_favourites, favouriteKey(m_shown.first, entry.name),
                                 favouriteKey(m_shown.first, name));
            m_selected[static_cast<std::size_t>(m_shown.first)] = name;
        } else {
            showFailure(tree, data::kTextMapRenameFailed, result);
        }
        return MapEditorAction::MapsChanged;
    }

    MapEditorAction MapEditorPage::deleteShown(ui::UiTree& tree) {
        const content::MapEntry& entry = shownEntry();
        const content::MapFileResult result = content::deleteMap(entry.mapPath, m_dirs, m_disk);
        closePopup(tree);
        if (result.status == content::MapFileResult::Status::Done) {
            std::erase(m_favourites, favouriteKey(m_shown.first, entry.name));
        } else {
            showFailure(tree, data::kTextMapDeleteFailed, result);
        }
        return MapEditorAction::MapsChanged;
    }

    void MapEditorPage::showFailure(ui::UiTree& tree, std::uint32_t text,
                                    const content::MapFileResult& result) {
        // Only a map changed outside the game after it was listed is refused without a reason of its own.
        const std::string reason =
            result.reason.empty() ? std::string{"the map is no longer there"} : result.reason;
        const std::string message = m_texts.text(text, reason);
        m_log.log(core::LogLevel::Warning, "{}", message);
        showMessage(tree, message);
    }

    const std::string& MapEditorPage::message(const ui::UiTree& tree) const {
        return tree.control(m_message).text;
    }

    void MapEditorPage::showMessage(ui::UiTree& tree, std::string text) {
        tree.control(m_message).text = std::move(text);
    }

    void MapEditorPage::open(ui::UiTree& tree) {
        closePopup(tree);
        m_previewPending = !m_preview.rgba.empty();
        m_listKeysOff = false;
        ui::ColumnListState& list = tree.columnList(m_list);
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
    }

    void MapEditorPage::rememberShown() {
        const auto kind = static_cast<std::size_t>(m_shown.first);
        m_selected[kind] = m_entries[kind][static_cast<std::size_t>(m_shown.second)].name;
    }

    std::optional<content::MapPreviewImage> MapEditorPage::takePreview() {
        if (!m_previewPending) {
            return std::nullopt;
        }
        m_previewPending = false;
        return m_preview;
    }

    void MapEditorPage::updateSizes(ui::UiTree& tree, const platform::Input& input,
                                    const ui::UiUpdate& update) {
        const auto write = [&](std::size_t side, int value) {
            if (tree.editText(m_sizeEdits[side]) != std::to_string(value)) {
                tree.setEditText(m_sizeEdits[side], std::to_string(value));
            }
        };
        for (const ui::UiRadioChange& change : update.radioChanges) {
            for (std::size_t side = 0; side < m_sizeRadios.size(); ++side) {
                if (change.control == m_sizeRadios[side]) {
                    write(side, (change.index + 1) * kMapSideStep);
                }
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            const bool right = click.button == platform::MouseButton::Right;
            const int step = right ? (click.modifiers.shift ? 1000 : 10) : (click.modifiers.shift ? 100 : 1);
            for (std::size_t side = 0; side < m_size.size(); ++side) {
                if (click.control == m_minus[side] || click.control == m_plus[side]) {
                    write(side, clampMapSide(clampMapSide(m_size[side]) +
                                             (click.control == m_plus[side] ? step : -step)));
                }
            }
        }
        const ui::ControlId focused = tree.focusedEdit();
        for (std::size_t side = 0; side < m_size.size(); ++side) {
            const std::string& text = tree.editText(m_sizeEdits[side]);
            int value = typedMapSide(text);
            if (focused == m_sizeEdits[side]) {
                const int step = input.isDown(platform::Key::Shift) ? 10 : 1;
                if (input.wasTyped(platform::Key::Up)) {
                    value = clampMapSide(value + step);
                    write(side, value);
                } else if (input.wasTyped(platform::Key::Down)) {
                    value = clampMapSide(value - step);
                    write(side, value);
                } else if (value == kMaxMapSide) {
                    write(side, value); // a longer number stops at the largest side
                }
            } else {
                // A field left with a side out of range takes the nearest one a map can have.
                value = clampMapSide(value);
                write(side, value);
            }
            m_size[side] = value;
            tree.setRadioSelected(m_sizeRadios[side], mapSideRadio(value));
        }
    }

    MapEditorAction MapEditorPage::update(ui::UiTree& tree, const platform::Input& input,
                                          const ui::UiUpdate& update) {
        if (m_popupOpen != PopupKind::None) {
            return updatePopup(tree, update);
        }
        updateSizes(tree, input, update);
        const bool typing = std::ranges::find(m_sizeEdits, tree.focusedEdit()) != m_sizeEdits.end();
        if (typing != m_listKeysOff) {
            // Home, End and Enter belong to the field while it is being typed in.
            tree.setKeyList(typing ? ui::kNoControl : m_list);
            m_listKeysOff = typing;
        }

        MapEditorAction action = MapEditorAction::None;
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                const auto kind = static_cast<std::size_t>(m_filter.kind);
                m_selected[kind] = m_entries[kind][static_cast<std::size_t>(select.key)].name;
                showSelection(tree);
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_reset) {
                tree.setRadioSelected(m_mode, -1);
                tree.setRadioSelected(m_tag, -1);
                tree.control(m_byPlayers).value = 0;
                for (const ui::ControlId check : m_sizeChecks) {
                    tree.control(check).value = 1;
                }
            }
        }
        // Disabling co-op also unchecks it, so it comes before the filter is read.
        tree.setRadioItemEnabled(m_tag, 1, tree.radioSelected(m_kind) != 0);
        tree.control(m_players).enabled = tree.control(m_byPlayers).value != 0;
        tree.control(m_players).thumbText = std::to_string(tree.control(m_players).value + 1);
        if (const MapEditorFilter filter = readFilter(tree); filter != m_filter) {
            const bool otherKind = filter.kind != m_filter.kind;
            m_filter = filter;
            if (otherKind) {
                sortShownKind();
            }
            refill(tree);
        }
        for (const ui::UiHeaderClick& click : update.headerClicks) {
            if (click.control == m_list) {
                m_sortReversed = click.column == m_sortColumn && !m_sortReversed;
                m_sortColumn = click.column;
                sortShownKind();
                refill(tree);
            }
        }
        for (const ui::UiCellAction& cell : update.cellActions) {
            if (cell.control == m_list) {
                const auto kind = static_cast<std::size_t>(m_filter.kind);
                const std::string key =
                    favouriteKey(m_filter.kind, m_entries[kind][static_cast<std::size_t>(cell.key)].name);
                if (std::erase(m_favourites, key) == 0) {
                    m_favourites.push_back(key);
                }
                sortShownKind();
                refill(tree, true);
                action = MapEditorAction::Store;
            }
        }
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_load).enabled) {
                rememberShown();
                return MapEditorAction::Load;
            }
        }
        // F2 and Delete belong to a size field while it is being typed in.
        if (!typing && input.wasPressed(platform::Key::F2) && tree.control(m_renameButton).enabled) {
            openRename(tree);
            return action;
        }
        if (!typing && input.wasPressed(platform::Key::Delete) && tree.control(m_deleteButton).enabled) {
            openDelete(tree);
            return action;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_renameButton && tree.control(m_renameButton).enabled) {
                openRename(tree);
                return action;
            }
            if (click.control == m_deleteButton && tree.control(m_deleteButton).enabled) {
                openDelete(tree);
                return action;
            }
            if (click.control == m_create) {
                return MapEditorAction::Create;
            }
            if (click.control == m_load) {
                rememberShown();
                return MapEditorAction::Load;
            }
            if (click.control == m_back) {
                return MapEditorAction::Back;
            }
        }
        return action;
    }

    EditorSource MapEditorPage::source(MapEditorAction action) const {
        EditorSource result;
        if (action == MapEditorAction::Load) {
            const auto kind = static_cast<std::size_t>(m_shown.first);
            result.mapPath = m_entries[kind][static_cast<std::size_t>(m_shown.second)].mapPath;
            result.multiplayer = m_shown.first == 1;
        } else {
            result.width = clampMapSide(m_size[0]);
            result.height = clampMapSide(m_size[1]);
        }
        return result;
    }

    void MapEditorPage::store(data::MenuMemory& memory) const {
        memory.editorKind = m_filter.kind;
        memory.editorWidth = clampMapSide(m_size[0]);
        memory.editorHeight = clampMapSide(m_size[1]);
        memory.editorMaps = m_selected;
        memory.favouriteMaps = m_favourites;
    }

}
