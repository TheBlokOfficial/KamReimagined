#include "side_column.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/panel_ui.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        // The tabs' pictures (GUI.rxx) and hints: Terrain, Town, Players, Menu. The menu's is the match's.
        constexpr std::array<std::int32_t, kEditorTabCount> kTabSprites{381, 589, 392,
                                                                        kTabIconSprite + kTabCount - 1};
        constexpr std::array<std::uint32_t, kEditorTabCount> kTabHints{
            891, data::kTextEditorTownPlanning, data::kTextEditorTitlePlayer, kTabHintText + 3};
        constexpr std::uint32_t kUndoText = 783;
        constexpr std::uint32_t kRedoText = 782;

        // The stone under the minimap starts here at every window height, so no control moves when the window
        // is resized.
        constexpr int kStoneTop = panelControlsTop(0);

        // GUI.rxx sprites of the bottom buttons.
        constexpr std::int32_t kUndoSprite = 23;
        constexpr std::int32_t kRedoSprite = 24;

        // The foot's row is at the top of what the foot takes from the window. It holds one button more
        // than the tabs' row, so its columns are closer.
        ui::Box footButton(int column) {
            constexpr int kWidth = 40;
            constexpr int kStep = 42;
            constexpr int kColumns = 5;
            return {(kPanelWidth - (kColumns - 1) * kStep - kWidth) / 2 + column * kStep, 0, kWidth,
                    kTabHeight};
        }

        ui::ControlId addStonePanel(ui::UiTree& tree) {
            const ui::ControlId panel = tree.addPanel({});
            tree.control(panel).screenStone = true;
            return panel;
        }

    }

    SideColumn::SideColumn(ui::UiTree& tree, const EditorContext& context)
        : m_backdrop(addPanelBackdrop(tree)), m_tabRow(addStonePanel(tree)),
          m_terrain(tree, context.ui.texts(), context.assets.importData.objectGroups,
                    context.assets.sim.mapElements, context.assets.sim.treeRules,
                    {.sim = context.assets.sim,
                     .import = context.assets.importData,
                     .dataDir = context.paths.dataDir,
                     .log = context.log}),
          m_town(tree, context.ui.texts(), context.assets.sim),
          m_players(tree, context.ui.texts(),
                    {.houses = context.assets.sim.houseTypes,
                     .buildMenu = context.assets.sim.buildMenu,
                     .units = context.assets.sim.unitDefinitions.types,
                     .wares = context.assets.sim.wares}),
          m_menu(tree, context.ui.texts()), m_selection(tree, context.ui.texts(), context.assets.sim.wares),
          m_head(addStonePanel(tree)), m_selector(tree, m_head, context), m_foot(addStonePanel(tree)),
          m_undo(tree.addButton(footButton(0), tree.gui(kUndoSprite), m_foot)),
          m_redo(tree.addButton(footButton(1), tree.gui(kRedoSprite), m_foot)),
          m_checks(tree, m_foot, footButton(4), context), m_overlays(tree, m_foot, footButton(2), context),
          m_view(tree, m_foot, footButton(3), context), m_minimap(tree, m_backdrop.minimap, context),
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
        tree.control(m_backdrop.swords).visible = false;

        tree.control(m_tabRow).box.y = kTabsTop;
        for (EditorPage* page : allPages()) {
            page->place(tree, kGroupPageX, kTabsTop + page->contentStep());
        }
    }

    std::array<EditorPage*, 6> SideColumn::allPages() noexcept {
        return {&m_terrain, &m_town, &m_players, &m_menu, &m_selection, &m_checks.list()};
    }

    void SideColumn::preset(const EditorShow& show) noexcept {
        if (show.page) {
            // In EditorShow::Page's order.
            constexpr std::array<int, 13> kTabOfPage{kTerrainTab, kTerrainTab, kTerrainTab,    kTownTab,
                                                     kTownTab,    kPlayersTab, kEditorMenuTab, kPlayersTab,
                                                     kPlayersTab, kPlayersTab, kTerrainTab,    kEditorMenuTab,
                                                     kTerrainTab};
            m_pages.select(kTabOfPage[static_cast<std::size_t>(*show.page)]);
            if (*show.page == EditorShow::Page::Problems) {
                m_checks.list().open();
            }
        }
        if (show.flat) {
            m_overlays.showFlat();
        }
        if (show.hideMountains) {
            m_view.showMountains(false);
        }
        if (show.hideObjects) {
            m_view.showObjects(false);
        }
        if (show.viewLayers) {
            m_view.open();
        }
        m_terrain.preset(show);
        m_town.preset(show);
        m_players.preset(show);
        if (show.page == EditorShow::Page::Resize) {
            const std::array<std::int32_t, 4>& sides = show.sides;
            m_menu.openResize({.left = sides[0], .top = sides[1], .right = sides[2], .bottom = sides[3]});
        }
    }

    void SideColumn::script(const EditorShow& show, ui::UiTree& tree, EditorSession& session) {
        m_terrain.scriptGenerator(show, tree, session);
        if (show.undo) {
            step(session, false);
        }
        if (show.redo) {
            step(session, true);
        }
    }

    void SideColumn::step(EditorSession& session, bool redo) {
        mapdoc::EditorDocument& document = session.document;
        // Empty while a stroke is being painted, so nothing happens until the button is released.
        if (const std::optional<mapdoc::Change> change = redo ? document.redo() : document.undo()) {
            session.apply(*change);
        }
    }

    void SideColumn::show(ui::UiTree& tree, bool shown) {
        m_shown = shown;
        for (const ui::ControlId id : {m_backdrop.top, m_backdrop.bottom, m_tabRow, m_head, m_foot}) {
            tree.control(id).visible = shown;
        }
        for (const EditorPage* page : allPages()) {
            tree.control(page->root()).visible = shown && page == m_pages.shown();
        }
        m_minimap.show(tree, shown);
        m_overlays.show(tree, shown);
        m_view.show(tree, shown);
    }

    void SideColumn::place(ui::UiTree& tree, platform::FramebufferSize logical) {
        ui::Control& stone = tree.control(m_backdrop.bottom);
        stone.box = {0, kStoneTop, kPanelWidth, std::max(logical.height - kStoneTop, 0)};
        tree.control(m_foot).box.y = logical.height - kFootHeight;
        m_overlays.place(tree, logical.width);
        // Beside the overlays box, or in its place while that one is closed.
        const bool beside = tree.control(m_overlays.box()).visible;
        m_view.place(tree, logical.width - Overlays::kBoxMargin -
                               (beside ? Overlays::kBoxWidth + Overlays::kBoxMargin : 0));
    }

    void SideColumn::handle(const EditorFrame& frame) {
        // The map takes no edits while one is generated to replace it: only the minimap still works.
        if (generating()) {
            m_terrain.finishGeneration(frame.session);
            m_minimap.handle(frame, m_overlays.minimapTint(frame.session), m_overlays.revision(),
                             showsStarts(), mapdoc::MapResize{});
            return;
        }
        bool undo = false;
        bool redo = false;
        for (const ui::UiClick& click : frame.update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            for (int i = 0; i < kEditorTabCount; ++i) {
                if (click.control == m_tabs[static_cast<std::size_t>(i)]) {
                    // As in a match: the open tab closes, except that the menu's leads from the question or
                    // the name entry back to the menu itself.
                    const bool closes = i == m_pages.litTab() && (i != kEditorMenuTab || m_menu.atHome());
                    m_pages.select(closes ? kNoEditorTab : i);
                    if (i == kEditorMenuTab) {
                        m_menu.home();
                    }
                }
            }
            undo = undo || click.control == m_undo;
            redo = redo || click.control == m_redo;
        }
        const bool listWasOpen = m_checks.list().isOpen();
        if (m_selector.handle(frame)) {
            m_selection.close();
        }
        m_checks.handle(frame);
        if (!listWasOpen && m_checks.list().isOpen()) {
            m_selection.close(); // else the selection would hide the list the player asked for
        }
        m_overlays.handle(frame);
        m_view.handle(frame);
        m_minimap.handle(frame, m_overlays.minimapTint(frame.session), m_overlays.revision(), showsStarts(),
                         m_pages.shown() == &m_menu ? m_menu.resizeEntered() : mapdoc::MapResize{});

        // Ctrl+Z takes a stroke back; Ctrl+Y and Ctrl+Shift+Z repeat it.
        const platform::Input& input = frame.input;
        const bool z = input.wasPressed(platform::Key::Z) && input.modifiersAtPress(platform::Key::Z).ctrl;
        const bool y = input.wasPressed(platform::Key::Y) && input.modifiersAtPress(platform::Key::Y).ctrl;
        const bool shiftZ = z && input.modifiersAtPress(platform::Key::Z).shift;
        undo = undo || (z && !shiftZ);
        redo = redo || y || shiftZ;
        if (undo || redo) {
            step(frame.session, redo);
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
            m_terrain.textKeys(frame.tree, frame.keys);
        }
        m_selection.animate(frame.nowNs);
        // A page that is no longer shown gets no release of its held button.
        if (m_pages.shown() != &m_selection) {
            m_selection.endEdit(frame.session);
        }
        if (EditorPage* page = m_pages.shown()) {
            page->handle(frame.update, input, frame.session);
        }
        std::optional<sim::TilePos> tile = m_selection.takeCentre();
        if (!tile) {
            tile = m_players.takeCentre();
        }
        if (tile) {
            centreOnTile(frame, *tile);
        }

        // Taking back the step that added a player leaves the active one past the last.
        const std::size_t players = frame.session.document.playerCount();
        if (frame.session.player >= players) {
            frame.session.player = static_cast<std::uint8_t>(players - 1);
        }
    }

    void SideColumn::mapReloaded() noexcept {
        // What was selected is elsewhere now, or gone.
        m_selection.close();
    }

    void SideColumn::select(EditorSession& session, sim::TilePos tile) {
        m_selection.select(session, tile);
        if (m_selection.isOpen()) {
            m_checks.list().close(); // else it would come back once the selection closes
        }
    }

    void SideColumn::refresh(ui::UiTree& tree, const EditorSession& session) {
        // Before the pages are shown: what is selected may have been undone or erased.
        m_selection.follow(session.document.data());
        show(tree, m_shown);
        for (int i = 0; i < kEditorTabCount; ++i) {
            tree.control(m_tabs[static_cast<std::size_t>(i)]).down = i == m_pages.litTab();
            tree.control(m_tabs[static_cast<std::size_t>(i)]).enabled = !generating();
        }
        tree.control(m_undo).enabled = !generating() && session.document.canUndo();
        tree.control(m_redo).enabled = !generating() && session.document.canRedo();

        m_selector.refresh(tree, session);
        m_checks.refresh(tree, session);
        m_overlays.refresh(tree, session);
        m_view.refresh(tree);
        if (EditorPage* page = m_pages.shown()) {
            page->refresh(tree, session);
        }
    }
    bool SideColumn::overBox(const ui::UiTree& tree, platform::PointerPosition pointer, int uiScale) const {
        const float factor = static_cast<float>(uiScale) / 100.0F;
        return std::ranges::any_of(std::array{m_overlays.box(), m_view.box()}, [&](ui::ControlId id) {
            if (!tree.control(id).visible) {
                return false;
            }
            const ui::Box box = tree.absoluteBox(id);
            return pointer.x >= static_cast<float>(box.x) * factor &&
                   pointer.x < static_cast<float>(box.x + box.width) * factor &&
                   pointer.y >= static_cast<float>(box.y) * factor &&
                   pointer.y < static_cast<float>(box.y + box.height) * factor;
        });
    }

}
