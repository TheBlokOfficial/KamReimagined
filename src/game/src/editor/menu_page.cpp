#include "menu_page.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/menu/map_editor_list.hpp>

#include <string>

namespace kr::game {

    namespace {

        using menu::clampMapSide;
        using menu::kMapSideStep;
        using menu::kMaxMapSide;
        using menu::mapSideRadio;

        // The game's own texts.
        constexpr std::uint32_t kWidthText = 295;
        constexpr std::uint32_t kHeightText = 296;
        constexpr std::uint32_t kLoadText = 320;

        // As far under the tabs as the match's page is under its own.
        constexpr int kSubPageY = kGroupPageOffsetY - kTabOffsetY - kPlainContentStep;

        constexpr int kSideY = ui::kSidePageTop;
        constexpr int kSideRowHeight = 20;
        constexpr int kSideWidth = 88;
        constexpr int kSides = kMaxMapSide / kMapSideStep;
        constexpr int kCreateY = kSideY + ui::kSidePageLabelStep + kSides * kSideRowHeight + ui::kSidePageGap;

        constexpr int kKindHeight = 2 * kSideRowHeight;
        constexpr int kListY = ui::kSidePageTop + kKindHeight + ui::kSidePageGap;
        constexpr int kListHeight = 240; // short enough for the page to fit above the column's foot
        constexpr int kInfoY = kListY + kListHeight + 3;
        constexpr int kInfoHeight = ui::kSidePageLabelHeight;
        constexpr int kLoadY = kInfoY + kInfoHeight + ui::kSidePageGap;

        constexpr int kStatusHeight = 5 * ui::kSidePageLabelHeight;

        // Some languages end a caption of the game with a line break, which a single line has no room for.
        std::string oneLine(std::string text) {
            text.erase(text.find_last_not_of(" \r\n|") + 1);
            return text;
        }

    }

    EditorMenuPage::EditorMenuPage(ui::UiTree& tree, const data::LocalizedTexts& texts, MapLister maps,
                                   std::array<int, 2> newSize)
        : EditorPage(tree), m_tree(tree), m_texts(texts), m_lister(std::move(maps)),
          m_entry(tree, root(), texts) {
        const auto addPage = [&] {
            return tree.addPanel({0, kSubPageY, kMenuPageWidth, ui::kSidePageHeight}, root());
        };
        const auto addLabel = [&](ui::ControlId parent, ui::Box box, std::string text, ui::FontId font) {
            const ui::ControlId label =
                tree.addLabel(box, std::move(text), font, parent, ui::TextAlign::Center);
            tree.control(label).wrap = true;
            return label;
        };
        const auto addButton = [&](ui::ControlId parent, int y, std::uint32_t text) {
            return tree.addGameButton({0, y, kMenuPageWidth, kMenuButtonHeight}, texts.text(text), parent);
        };
        m_title = addTitle(tree, texts.text(data::kTextEditorMenu));

        m_menuRoot = addPage();
        const std::array<std::uint32_t, 5> captions{data::kTextEditorNewMapName, data::kTextEditorLoadMap,
                                                    data::kTextEditorSaveMap, data::kTextEditorSaveAs,
                                                    kMenuSettingsText};
        m_menu = addSideMenu(tree, m_menuRoot, texts, captions, data::kTextEditorDiscard, /*gameTime=*/false);
        // A failure takes the place of the map's name and the music player: there is no room below them.
        m_statusLabel =
            addLabel(m_menuRoot, {0, tree.control(m_menu.mapLabel).box.y, kMenuPageWidth, kStatusHeight}, {},
                     ui::FontId::Grey);

        m_newRoot = addPage();
        std::vector<std::string> sides;
        for (int side = kMapSideStep; side <= kMaxMapSide; side += kMapSideStep) {
            sides.push_back(std::to_string(side));
        }
        for (std::size_t i = 0; i < m_sides.size(); ++i) {
            const int x = static_cast<int>(i) * (kMenuPageWidth - kSideWidth);
            addLabel(m_newRoot, {x, kSideY, kSideWidth, ui::kSidePageLabelHeight},
                     oneLine(texts.text(i == 0 ? kWidthText : kHeightText)), ui::FontId::Grey);
            m_sides[i] = tree.addRadioGroup(
                {x, kSideY + ui::kSidePageLabelStep, kSideWidth, kSides * kSideRowHeight}, m_newRoot);
            tree.control(m_sides[i]).font = ui::FontId::Metal;
            tree.setRadioItems(m_sides[i], sides);
            const int side = clampMapSide(newSize[i]) / kMapSideStep * kMapSideStep;
            tree.setRadioSelected(m_sides[i], mapSideRadio(side));
        }
        m_create = addButton(m_newRoot, kCreateY, data::kTextEditorNewMapName);

        m_loadRoot = addPage();
        m_kind = tree.addRadioGroup({0, ui::kSidePageTop, kMenuPageWidth, kKindHeight}, m_loadRoot);
        tree.control(m_kind).font = ui::FontId::Grey;
        tree.setRadioItems(m_kind,
                           {texts.text(data::kTextEditorSingleMaps), texts.text(data::kTextEditorMultiMaps)});
        tree.setRadioSelected(m_kind, 0);
        m_list = tree.addColumnList({0, kListY, kMenuPageWidth, kListHeight}, m_loadRoot);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = kSideRowHeight;
        list.showHeader = false;
        list.showLines = false;
        list.columns = {{0, "", render::kNoUiSprite, ui::TextAlign::Left}};
        m_info = addLabel(m_loadRoot, {0, kInfoY, kMenuPageWidth, kInfoHeight}, {}, ui::FontId::Grey);
        m_load = addButton(m_loadRoot, kLoadY, kLoadText);

        m_quitRoot = addPage();
        m_confirm = addQuitPage(tree, m_quitRoot, texts.text(data::kTextEditorUnsaved),
                                texts.text(data::kTextEditorDiscard), texts.text(kMenuGoBackText));
        for (const ui::ControlId id : {m_statusLabel, m_newRoot, m_loadRoot, m_quitRoot}) {
            tree.control(id).visible = false;
        }
    }

    void EditorMenuPage::handle(const ui::UiUpdate& update, const platform::Input&, EditorSession& session) {
        if (m_entry.isOpen()) {
            if (const std::optional<NameEntry::Result> result = m_entry.handle(m_tree, update)) {
                apply(*result);
            }
            return;
        }
        click(update, session.document.unsaved());
    }

    void EditorMenuPage::click(const ui::UiUpdate& update, bool unsaved) {
        if (m_view == View::Load && !m_asked) {
            if (m_tree.radioSelected(m_kind) != m_listedKind) {
                listMaps();
            }
            for (const ui::UiListSelect& selection : update.selections) {
                if (selection.control == m_list) {
                    select(selection.key);
                }
            }
        }
        const auto openSelected = [&] {
            if (m_selected != ui::kNoListKey) {
                EditorRequest request{.kind = EditorRequest::Kind::Open};
                request.source.mapPath = m_maps[static_cast<std::size_t>(m_selected)].mapPath;
                request.source.multiplayer = m_listedKind != 0;
                ask(std::move(request), unsaved, data::kTextEditorDiscardAsk, data::kTextEditorLoadMap);
            }
        };
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (m_asked) {
                if (click.control == m_confirm.yes) {
                    EditorRequest request = std::move(*m_asked);
                    home();
                    m_request = std::move(request);
                } else if (click.control == m_confirm.back) {
                    m_asked.reset();
                }
            } else if (click.control == m_menu.buttons[0]) {
                m_view = View::NewMap;
            } else if (click.control == m_menu.buttons[1]) {
                m_view = View::Load;
                listMaps();
            } else if (click.control == m_menu.buttons[2]) {
                requestSave();
            } else if (click.control == m_menu.buttons[3]) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::SaveAs};
            } else if (click.control == m_menu.buttons[4]) {
                m_request = EditorRequest{.kind = EditorRequest::Kind::Settings};
            } else if (click.control == m_menu.leave) {
                ask({.kind = EditorRequest::Kind::Quit}, unsaved, data::kTextEditorUnsaved,
                    data::kTextEditorDiscard);
            } else if (click.control == m_menu.trackNext) {
                m_trackStep = 1;
            } else if (click.control == m_menu.trackPrevious) {
                m_trackStep = -1;
            } else if (click.control == m_create) {
                EditorRequest request{.kind = EditorRequest::Kind::Open};
                request.source.width = (m_tree.radioSelected(m_sides[0]) + 1) * kMapSideStep;
                request.source.height = (m_tree.radioSelected(m_sides[1]) + 1) * kMapSideStep;
                ask(std::move(request), unsaved, data::kTextEditorDiscardAsk, data::kTextEditorNewMapName);
            } else if (click.control == m_load) {
                openSelected();
            }
        }
        if (m_view == View::Load && !m_asked) {
            for (const ui::UiListActivate& activation : update.activations) {
                if (activation.control == m_list) {
                    openSelected();
                }
            }
        }
    }

    void EditorMenuPage::ask(EditorRequest request, bool unsaved, std::uint32_t question, std::uint32_t yes) {
        if (!unsaved) {
            home();
            m_request = std::move(request);
            return;
        }
        m_tree.control(m_confirm.question).text = m_texts.text(question);
        m_tree.control(m_confirm.yes).text = m_texts.text(yes);
        m_asked = std::move(request);
    }

    void EditorMenuPage::listMaps() {
        m_listedKind = m_tree.radioSelected(m_kind);
        m_maps = m_lister ? m_lister(m_listedKind != 0) : std::vector<content::MapEntry>{};
        ui::ColumnListState& list = m_tree.columnList(m_list);
        list.clear();
        list.topRow = 0;
        for (std::size_t i = 0; i < m_maps.size(); ++i) {
            list.addRow(static_cast<int>(i), {m_maps[i].name});
        }
        select(ui::kNoListKey);
    }

    void EditorMenuPage::select(int key) {
        m_selected = key;
        m_tree.columnList(m_list).setSelectedKey(key);
        std::string info;
        if (key != ui::kNoListKey) {
            const content::MapEntry& entry = m_maps[static_cast<std::size_t>(key)];
            // The catalogue counts vertices, one more than the tiles of a side.
            info = std::to_string(entry.sizeX - 1) + " x " + std::to_string(entry.sizeY - 1);
        }
        m_tree.control(m_info).text = std::move(info);
        m_tree.control(m_load).enabled = key != ui::kNoListKey;
    }

    void EditorMenuPage::textKeys(ui::UiTree& tree, const platform::Input& keys) {
        if (const std::optional<NameEntry::Result> result = m_entry.handleKeys(tree, keys)) {
            apply(*result);
        }
    }

    void EditorMenuPage::apply(const NameEntry::Result& result) {
        if (result.name) {
            m_request = EditorRequest{.kind = EditorRequest::Kind::Save, .name = *result.name};
        } else {
            m_entry.close(m_tree);
        }
    }

    void EditorMenuPage::home() {
        m_entry.close(m_tree);
        m_asked.reset();
        m_view = View::Menu;
    }

    bool EditorMenuPage::escape() {
        if (m_entry.isOpen()) {
            m_entry.close(m_tree);
            return true;
        }
        if (m_asked) {
            m_asked.reset();
            return true;
        }
        return std::exchange(m_view, View::Menu) != View::Menu;
    }

    void EditorMenuPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        const std::u8string stem = session.mapPath.stem().u8string();
        tree.control(m_menu.mapName).text = session.mapPath.empty()
                                                ? m_texts.text(data::kTextEditorNewMapName)
                                                : std::string(stem.begin(), stem.end());
        showView(tree);
    }

    void EditorMenuPage::showView(ui::UiTree& tree) {
        const bool plain = !m_entry.isOpen() && !m_asked;
        tree.control(m_menuRoot).visible = plain && m_view == View::Menu;
        tree.control(m_newRoot).visible = plain && m_view == View::NewMap;
        tree.control(m_loadRoot).visible = plain && m_view == View::Load;
        tree.control(m_quitRoot).visible = m_asked.has_value();

        const bool failed = !m_status.empty();
        tree.control(m_statusLabel).visible = failed;
        tree.control(m_statusLabel).text = m_status;
        for (const ui::ControlId id : {m_menu.mapLabel, m_menu.mapName, m_menu.trackLabel, m_menu.trackTitle,
                                       m_menu.trackPrevious, m_menu.trackNext}) {
            tree.control(id).visible = !failed;
        }

        const std::uint32_t title = m_entry.isOpen()         ? data::kTextEditorSaveTitle
                                    : m_view == View::NewMap ? data::kTextEditorNewMapName
                                    : m_view == View::Load   ? data::kTextEditorLoadMap
                                                             : data::kTextEditorMenu;
        tree.control(m_title).visible = !m_asked;
        tree.control(m_title).text = m_texts.text(title);
        m_entry.refresh(tree);
    }

}
