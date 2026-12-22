#include "side_column.hpp"

#include <kr/game/panel_ui.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        // The tabs' pictures and hints: Terrain, Town, Players, Menu.
        constexpr std::array<std::int32_t, kEditorTabCount> kTabSprites{381, 439, 392, 442};
        constexpr std::array<std::uint32_t, kEditorTabCount> kTabHints{891, 892, 520, 397};
        constexpr std::uint32_t kUndoText = 783;
        constexpr std::uint32_t kRedoText = 782;
        constexpr std::int32_t kUndoSprite = 23;
        constexpr std::int32_t kRedoSprite = 24;

        // The strip holds the player's row and a row of buttons on the tabs' grid, centred in the sword
        // sockets' height between the minimap and the tabs.
        constexpr int kPlayerRowHeight = 30;
        constexpr int kStripRowGap = 16;
        constexpr int kStripHeight = kPlayerRowHeight + kStripRowGap + kTabHeight;
        constexpr int kStripBottom = panelControlsTop(kSwordsMinHeight) + kTabOffsetY;
        constexpr int kStripTop = kSidebarSwordsY + (kStripBottom - kSidebarSwordsY - kStripHeight) / 2;
        constexpr ui::Box kPlayerRow{kGroupPageX, kStripTop, ui::kSidePageWidth, kPlayerRowHeight};

        constexpr ui::Box stripButton(int index) {
            ui::Box box = tabInRow(index);
            box.y = kStripTop + kPlayerRowHeight + kStripRowGap;
            return box;
        }

        // Plain stone over the sword sockets, which the strip stands on.
        ui::ControlId addStripStone(ui::UiTree& tree) {
            const ui::ControlId stone =
                tree.addImage({0, kSidebarSwordsY, kPanelWidth, panelControlsTop(kSwordsMinHeight)},
                              tree.gui(kSidebarBottomSprite));
            ui::Control& control = tree.control(stone);
            control.box.height -= kSidebarSwordsY;
            control.tileY = true;
            control.anchors.right = true; // tiles across the panel's width, as the stone below does
            return stone;
        }

        ui::ControlId addStonePanel(ui::UiTree& tree, ui::Box box) {
            const ui::ControlId panel = tree.addPanel(box);
            tree.control(panel).screenStone = true;
            return panel;
        }

    }

    SideColumn::SideColumn(ui::UiTree& tree, const EditorContext& context)
        : m_backdrop(addPanelBackdrop(tree)), m_stripStone(addStripStone(tree)),
          m_tabRow(addStonePanel(tree, tabRowBox(kSwordsMinHeight))), m_terrain(tree, context),
          m_town(tree, context), m_players(tree, context), m_menu(tree, context), m_selection(tree, context),
          m_strip(addStonePanel(tree, {0, 0, kPanelWidth, panelControlsTop(kSwordsMinHeight)})),
          m_selector(tree, m_strip, kPlayerRow, context),
          m_undo(tree.addButton(stripButton(0), tree.gui(kUndoSprite), m_strip)),
          m_redo(tree.addButton(stripButton(1), tree.gui(kRedoSprite), m_strip)),
          m_checks(tree, m_strip, stripButton(3), context), m_layers(tree, m_strip, stripButton(2), context),
          m_minimap(tree, m_backdrop.minimap, context),
          m_pages({&m_terrain, &m_town, &m_players, &m_menu}, m_selection, m_checks.list()) {
        for (int i = 0; i < kEditorTabCount; ++i) {
            const auto index = static_cast<std::size_t>(i);
            m_tabs[index] = tree.addButton(tabInRow(i), tree.gui(kTabSprites[index]), m_tabRow);
            tree.control(m_tabs[index]).hint = context.ui.texts().text(kTabHints[index]);
        }
        // Over the tabs, to outline the open one: a pressed tab alone is hard to tell from the others.
        m_tabFrame = addSelectionFrame(tree, tabInRow(kTerrainTab), m_tabRow);
        tree.control(m_undo).hint = context.ui.texts().text(kUndoText);
        tree.control(m_redo).hint = context.ui.texts().text(kRedoText);
        tree.control(m_backdrop.swords).visible = false;
    }

    void SideColumn::show(ui::UiTree& tree, bool shown) {
        m_shown = shown;
        for (const ui::ControlId id : {m_backdrop.top, m_backdrop.bottom, m_stripStone, m_tabRow, m_strip}) {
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

    // A window below the smallest the game allows keeps the tabs where the strip fits above them.
    void SideColumn::place(ui::UiTree& tree, platform::FramebufferSize logical) {
        const int height = std::max(logical.height, kSwordsMinHeight);
        placePanelBackdrop(tree, m_backdrop, height);
        tree.control(m_backdrop.swords).visible = false;
        const int pageY = panelControlsTop(height) + kGroupPageOffsetY;
        for (EditorPage* page :
             {static_cast<EditorPage*>(&m_terrain), static_cast<EditorPage*>(&m_town),
              static_cast<EditorPage*>(&m_players), static_cast<EditorPage*>(&m_menu),
              static_cast<EditorPage*>(&m_selection), static_cast<EditorPage*>(&m_checks.list())}) {
            page->place(tree, kGroupPageX, pageY);
        }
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
                }
            }
            undo = undo || click.control == m_undo;
            redo = redo || click.control == m_redo;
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
    }

    void SideColumn::refresh(ui::UiTree& tree, const EditorSession& session) {
        show(tree, m_shown);
        for (int i = 0; i < kEditorTabCount; ++i) {
            tree.control(m_tabs[static_cast<std::size_t>(i)]).down = m_pages.showsTab() && i == m_pages.tab();
        }
        ui::Control& frame = tree.control(m_tabFrame);
        frame.visible = m_pages.showsTab();
        frame.box = tabInRow(m_pages.tab());
        tree.control(m_undo).enabled = session.document.canUndo();
        tree.control(m_redo).enabled = session.document.canRedo();
        m_selector.refresh(tree, session, m_pages.showsTab() && m_pages.tab() == kPlayersTab);
        m_checks.refresh(tree, session);
        m_layers.refresh(tree, session);
        m_pages.shown().refresh(tree, session);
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
