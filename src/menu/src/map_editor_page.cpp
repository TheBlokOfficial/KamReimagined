#include <kr/menu/map_editor_page.hpp>

#include <string>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kButtonHeight = 30;
        constexpr int kSizeStep = 32; // the offered sides are 32, 64, ... 256 tiles
        constexpr int kSizeCount = 8;
        constexpr int kDefaultSize = 1; // 64
        constexpr int kListHeight = 450;
        constexpr int kSizeColumn = 368; // leaves the size column the width it has on the single map page

        ui::ControlId addSizes(ui::UiTree& tree, ui::Box box, ui::ControlId page) {
            const ui::ControlId radio = tree.addRadioGroup(box, page);
            tree.control(radio).font = ui::FontId::Metal;
            std::vector<std::string> items;
            for (int i = 1; i <= kSizeCount; ++i) {
                items.push_back(std::to_string(i * kSizeStep));
            }
            tree.setRadioItems(radio, std::move(items));
            tree.setRadioSelected(radio, kDefaultSize);
            return radio;
        }

    }

    MapEditorPage::MapEditorPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 const content::MapCatalog& maps, const content::MapCatalog& mpMaps)
        : m_entries{maps.maps(), mpMaps.maps()} {
        const auto label = [&](ui::Box box, int text, ui::TextAlign align = ui::TextAlign::Left) {
            tree.addLabel(box, texts.text(text), ui::FontId::Outline, page, align);
        };
        label({0, 20, kPageWidth, 20}, 285, ui::TextAlign::Center); // "Map Editor"

        label({66, 90, 220, 20}, 294);
        label({68, 118, 88, 20}, 295);
        label({178, 118, 88, 20}, 296);
        tree.addBevel({60, 140, 100, 130}, page);
        tree.addBevel({170, 140, 100, 130}, page);
        m_width = addSizes(tree, {65, 145, 90, 120}, page);
        m_height = addSizes(tree, {175, 145, 90, 120}, page);
        m_create = tree.addMenuButton({60, 284, 220, kButtonHeight}, texts.text(297), page);

        m_kind = tree.addRadioGroup({330, 90, 440, 30}, page);
        tree.control(m_kind).font = ui::FontId::Metal;
        tree.setRadioItems(m_kind, {texts.text(590), texts.text(1118)});
        tree.setRadioSelected(m_kind, 0);
        label({336, 124, 428, 20}, 298);
        m_list = tree.addColumnList({330, 146, 440, kListHeight}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.showLines = true;
        list.headerAlign = ui::TextAlign::Center;
        list.columns = {{0, texts.text(287), render::kNoUiSprite, ui::TextAlign::Left},
                        {kSizeColumn, texts.text(288), render::kNoUiSprite, ui::TextAlign::Center}};
        list.subTextColumn = 0; // the map's small description
        m_load = tree.addMenuButton({330, 606, 440, kButtonHeight}, texts.text(299), page);
        m_back = tree.addMenuButton({60, 708, 220, kButtonHeight}, texts.text(232), page);
        refill(tree);
    }

    void MapEditorPage::refill(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        const std::vector<content::MapEntry>& entries = m_entries[m_shownKind];
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const content::MapEntry& entry = entries[i];
            list.addRow(static_cast<int>(i), {entry.name, content::mapSizeText(entry.sizeX, entry.sizeY)}, {},
                        content::mapSubText(entry.texts.smallDesc));
        }
        list.setSelectedKey(m_selected[m_shownKind]);
        list.topRow = 0;
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
        tree.control(m_load).enabled = m_selected[m_shownKind] != ui::kNoListKey;
    }

    MapEditorAction MapEditorPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& select : update.selections) {
            if (select.control == m_list) {
                m_selected[m_shownKind] = select.key;
                tree.control(m_load).enabled = select.key != ui::kNoListKey;
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (change.control == m_kind) {
                m_shownKind = static_cast<std::size_t>(tree.radioSelected(m_kind));
                refill(tree);
            }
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

    EditorSource MapEditorPage::source(const ui::UiTree& tree, MapEditorAction action) const {
        EditorSource result;
        if (action == MapEditorAction::Load) {
            const auto index = static_cast<std::size_t>(m_selected[m_shownKind]);
            result.mapPath = m_entries[m_shownKind][index].mapPath;
            result.multiplayer = m_shownKind == 1;
        } else {
            result.width = (tree.radioSelected(m_width) + 1) * kSizeStep;
            result.height = (tree.radioSelected(m_height) + 1) * kSizeStep;
        }
        return result;
    }

}
