#include "side_column.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>

#include <algorithm>
#include <span>

namespace kr::game {

    namespace {

        // The tabs' pictures (GUI.rxx) and hints: Terrain, Town, Players, Menu. The menu's is the match's.
        constexpr std::array<std::int32_t, kEditorTabCount> kTabSprites{381, 589, 392,
                                                                        kTabIconSprite + kTabCount - 1};
        constexpr std::array<std::uint32_t, kEditorTabCount> kTabHints{891, 892, data::kTextEditorTitlePlayer,
                                                                       397};
        constexpr std::uint32_t kUndoText = 783;
        constexpr std::uint32_t kRedoText = 782;

        // The tabs' top with no row of players; every row moves them down.
        constexpr int kTabsBase = 198;
        constexpr int kPlayerRowStep = 23;
        // The stone under the minimap starts here at every window height, so no control moves when the window
        // is resized.
        constexpr int kStoneTop = panelControlsTop(0);

        // GUI.rxx sprites of the bottom buttons.
        constexpr std::int32_t kUndoSprite = 23;
        constexpr std::int32_t kRedoSprite = 24;

        // The foot, from the window's bottom: a row of buttons on the tabs' grid and the button that tries
        // the map, which keeps the panel's side margin below it too.
        constexpr int kTryY = 40;
        constexpr int kTryHeight = 30;
        constexpr int kFootHeight = kTryY + kTryHeight + kGroupPageX;

        ui::Box footButton(int column) {
            ui::Box box = tabInRow(column);
            box.y = 0;
            return box;
        }

        // The catalogues are read anew each time, so a map just saved is listed.
        EditorMenuPage::MapLister mapLister(const EditorContext& context) {
            return [&paths = context.paths, &assets = context.assets, &ui = context.ui](bool multiplayer) {
                return content::MapCatalog::scan(multiplayer ? paths.mapsMpDir : paths.mapsDir,
                                                 ui.languageChain(),
                                                 std::span{assets.importData.playerColors})
                    .maps();
            };
        }

        ui::ControlId addStonePanel(ui::UiTree& tree) {
            const ui::ControlId panel = tree.addPanel({});
            tree.control(panel).screenStone = true;
            return panel;
        }

    }

    SideColumn::SideColumn(ui::UiTree& tree, const EditorContext& context)
        : m_backdrop(addPanelBackdrop(tree)), m_tabRow(addStonePanel(tree)),
          m_terrain(tree, context.ui.texts()), m_town(tree, context.ui.texts()),
          m_players(tree, context.ui.texts()),
          m_menu(tree, context.ui.texts(), mapLister(context),
                 {context.settings.menu.editorWidth, context.settings.menu.editorHeight}),
          m_selection(tree, context), m_head(addStonePanel(tree)), m_selector(tree, m_head, context),
          m_foot(addStonePanel(tree)), m_undo(tree.addButton(footButton(0), tree.gui(kUndoSprite), m_foot)),
          m_redo(tree.addButton(footButton(1), tree.gui(kRedoSprite), m_foot)),
          m_checks(tree, m_foot, footButton(3), context), m_layers(tree, m_foot, footButton(2), context),
          m_try(tree.addGameButton({kGroupPageX, kTryY, ui::kSidePageWidth, kTryHeight},
                                   context.ui.texts().text(data::kTextEditorTry), m_foot)),
          m_minimap(tree, m_backdrop.minimap, context),
          m_pages({&m_terrain, &m_town, &m_players, &m_menu}, m_selection, m_checks.list()) {
        for (int i = 0; i < kEditorTabCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            ui::Box box = tabInRow(i);
            box.y = 0;
            m_tabs[index] = tree.addButton(box, tree.gui(kTabSprites[index]), m_tabRow);
            tree.control(m_tabs[index]).hint = context.ui.texts().text(kTabHints[index]);
        }
        tree.control(m_undo).hint = context.ui.texts().text(kUndoText);
        tree.control(m_redo).hint = context.ui.texts().text(kRedoText);
        tree.control(m_try).hint = context.ui.texts().text(data::kTextEditorTry);
        tree.control(m_backdrop.swords).visible = false;
    }

    void SideColumn::preset(const EditorShow& show) noexcept {
        if (show.page) {
            // In EditorShow::Page's order.
            constexpr std::array<int, 7> kTabOfPage{kTerrainTab, kTerrainTab, kTerrainTab,   kTownTab,
                                                    kTownTab,    kPlayersTab, kEditorMenuTab};
            m_pages.select(kTabOfPage[static_cast<std::size_t>(*show.page)]);
        }
        m_terrain.preset(show);
        m_town.preset(show);
    }

    void SideColumn::show(ui::UiTree& tree, bool shown) {
        m_shown = shown;
        for (const ui::ControlId id : {m_backdrop.top, m_backdrop.bottom, m_tabRow, m_head, m_foot}) {
            tree.control(id).visible = shown;
        }
        for (const EditorPage* page :
             {static_cast<const EditorPage*>(&m_terrain), static_cast<const EditorPage*>(&m_town),
              static_cast<const EditorPage*>(&m_players), static_cast<const EditorPage*>(&m_menu),
              static_cast<const EditorPage*>(&m_selection),
              static_cast<const EditorPage*>(&m_checks.list())}) {
            tree.control(page->root()).visible = shown && page == &m_pages.shown();
        }
        m_minimap.show(tree, shown);
        m_layers.show(tree, shown);
    }

    void SideColumn::place(ui::UiTree& tree, platform::FramebufferSize logical) {
        ui::Control& stone = tree.control(m_backdrop.bottom);
        stone.box = {0, kStoneTop, kPanelWidth, std::max(logical.height - kStoneTop, 0)};
        tree.control(m_foot).box.y = logical.height - kFootHeight;
        m_layers.place(tree, logical.width);
    }
    void SideColumn::handle(const EditorFrame& frame) {
        bool undo = false;
        bool redo = false;
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            for (int i = 0; i < kEditorTabCount; ++i) {
                if (click.control == m_tabs[static_cast<std::size_t>(i)]) {
                    m_pages.select(i);
                    if (i == kEditorMenuTab) {
                        m_menu.home(); // as in a match, the menu's tab leads back to the menu itself
                    }
                }
            }
            undo = undo || click.control == m_undo;
            redo = redo || click.control == m_redo;
            if (click.control == m_try) {
                m_menu.requestTry();
            }
        }
        const bool listWasOpen = m_checks.list().isOpen();
        m_selector.handle(frame);
        m_checks.handle(frame);
        if (!listWasOpen && m_checks.list().isOpen()) {
            m_selection.close(); // else the selection would hide the list the player asked for
        }
        m_layers.handle(frame);
        m_minimap.handle(frame, m_layers.minimapTint(frame.session), m_layers.revision());

        // Ctrl+Z takes a stroke back; Ctrl+Y and Ctrl+Shift+Z repeat it.
        const platform::Input& input = frame.input;
        const bool z = input.wasPressed(platform::Key::Z) && input.modifiersAtPress(platform::Key::Z).ctrl;
        const bool y = input.wasPressed(platform::Key::Y) && input.modifiersAtPress(platform::Key::Y).ctrl;
        const bool shiftZ = z && input.modifiersAtPress(platform::Key::Z).shift;
        undo = undo || (z && !shiftZ);
        redo = redo || y || shiftZ;
        // Empty while a stroke is being painted, so nothing happens until the button is released.
        if (undo || redo) {
            mapdoc::EditorDocument& document = frame.session.document;
            if (const std::optional<mapdoc::Change> change = redo ? document.redo() : document.undo()) {
                frame.session.apply(*change);
            }
        }

        // Ctrl+S saves and Ctrl+T tries from any page.
        const auto withCtrl = [&input](platform::Key key) {
            return input.wasPressed(key) && input.modifiersAtPress(key).ctrl;
        };
        if (withCtrl(platform::Key::S)) {
            m_menu.requestSave();
        }
        if (withCtrl(platform::Key::T)) {
            m_menu.requestTry();
        }

        if (textFocus(frame.tree)) {
            m_menu.textKeys(frame.tree, frame.keys);
        }
        m_pages.shown().handle(frame.update, input, frame.session);

        // Taking back the step that added a player leaves the active one past the last.
        const std::size_t players = frame.session.document.playerCount();
        if (players != 0 && frame.session.player >= players) {
            frame.session.player = static_cast<std::uint8_t>(players - 1);
        }
    }

    void SideColumn::refresh(ui::UiTree& tree, const EditorSession& session) {
        show(tree, m_shown);
        const int tabsY = kTabsBase + kPlayerRowStep * PlayerSelector::rows(session.document.playerCount());
        tree.control(m_tabRow).box.y = tabsY;
        EditorPage& page = m_pages.shown();
        page.place(tree, kGroupPageX, tabsY + page.contentStep());
        for (int i = 0; i < kEditorTabCount; ++i) {
            tree.control(m_tabs[static_cast<std::size_t>(i)]).down = i == m_pages.tab();
        }
        tree.control(m_undo).enabled = session.document.canUndo();
        tree.control(m_redo).enabled = session.document.canRedo();

        m_selector.refresh(tree, session);
        m_checks.refresh(tree, session);
        m_layers.refresh(tree, session);
        page.refresh(tree, session);
    }
    bool SideColumn::overBox(const ui::UiTree& tree, platform::PointerPosition pointer, int uiScale) const {
        if (!tree.control(m_layers.box()).visible) {
            return false;
        }
        const ui::Box box = tree.absoluteBox(m_layers.box());
        const float factor = static_cast<float>(uiScale) / 100.0F;
        return pointer.x >= static_cast<float>(box.x) * factor &&
               pointer.x < static_cast<float>(box.x + box.width) * factor &&
               pointer.y >= static_cast<float>(box.y) * factor &&
               pointer.y < static_cast<float>(box.y + box.height) * factor;
    }

}
