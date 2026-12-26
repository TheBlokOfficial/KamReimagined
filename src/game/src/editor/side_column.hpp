#pragma once

#include "../panel_backdrop.hpp"
#include "check_view.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "menu_page.hpp"
#include "minimap_view.hpp"
#include "overlays.hpp"
#include "page_switch.hpp"
#include "player_selector.hpp"
#include "players_page.hpp"
#include "selection.hpp"
#include "terrain_page.hpp"
#include "town_page.hpp"
#include "view_layers.hpp"

#include <kr/game/shown_terrain.hpp>

#include <array>
#include <optional>
#include <string>

namespace kr::game {

    // The editor's left panel: a match's stone and minimap without the swords, the row of players, four tabs
    // and a page under them, the foot with undo, redo, overlays, layers and problems, and the anchor of the
    // boxes that float over the map. A click on the open tab closes it, leaving no page and no tool.
    class SideColumn {
    public:
        // Adds its controls to `tree`, over what is there.
        SideColumn(ui::UiTree& tree, const EditorContext& context);

        void show(ui::UiTree& tree, bool shown);
        // For a window of `logical` UI pixels.
        void place(ui::UiTree& tree, platform::FramebufferSize logical);
        // The tabs, the player row, the foot, the keys and the shown page.
        void handle(const EditorFrame& frame);
        void refresh(ui::UiTree& tree, const EditorSession& session);
        [[nodiscard]] std::optional<EditorRequest> takeRequest() noexcept { return m_menu.takeRequest(); }
        [[nodiscard]] EditorMenuPage& menu() noexcept { return m_menu; }
        // Shows the Menu page itself, out of whatever question or view was left on it.
        void openMenu() {
            m_pages.select(kEditorMenuTab);
            m_menu.home();
        }
        // Puts the question about losing the unsaved changes on the screen.
        void askClose() {
            openMenu();
            m_menu.askClose();
        }
        // Whether that question, or the name to save under, is on the screen.
        [[nodiscard]] bool asking() const noexcept { return m_pages.shown() == &m_menu && m_menu.asking(); }
        void showProblems() noexcept {
            m_selection.close();
            m_checks.list().open();
        }
        // Opens the tab and sub-tab and takes the tool settings that `show` sets.
        void preset(const EditorShow& show) noexcept;
        // Whether the overlays box asks for the map shown flat.
        [[nodiscard]] ViewOptions viewOptions() const noexcept {
            return {.flat = m_overlays.flatView(),
                    .hideMountains = !m_view.mountainsShown(),
                    .hideObjects = !m_view.objectsShown()};
        }
        // Ticks the parts in the Layers box again, for an edit that is about to change them.
        void showMountains() noexcept { m_view.showMountains(true); }
        void showObjects() noexcept { m_view.showObjects(true); }
        // Presses what `show` lists on the Generator page and on Undo and Redo.
        void script(const EditorShow& show, ui::UiTree& tree, EditorSession& session);

        [[nodiscard]] MapTool* tool() const noexcept { return m_pages.tool(); }
        // True while a map is being generated to replace the edited one; the map takes no edits then.
        [[nodiscard]] bool generating() const noexcept { return m_terrain.generating(); }
        // Esc with no stroke running.
        void escape() {
            const EditorPage* before = m_pages.shown();
            m_pages.escape();
            if (before != &m_menu && m_pages.shown() == &m_menu) {
                m_menu.home(); // as a click on its tab does
            }
        }
        // The map changed its size or gave way to another.
        void mapReloaded() noexcept;
        // A left click on `tile` while no tool works.
        void select(EditorSession& session, sim::TilePos tile);
        // As SelectionPage::endEdit and SelectionPage::flaggedHouse.
        void endEdit(EditorSession& session) { m_selection.endEdit(session); }
        [[nodiscard]] const sim::House* flaggedHouse(const sim::World& world) const {
            return m_selection.flaggedHouse(world);
        }
        // The flag of the selected group, as SelectionPage::selectedFlag.
        [[nodiscard]] SelectedFlag selectedFlag(const sim::World& world,
                                                std::span<const data::Rgb8> playerColors) const {
            return m_selection.selectedFlag(world, playerColors);
        }
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const {
            const EditorPage* page = m_pages.shown();
            return page != nullptr && page->textFocus(tree);
        }
        // Whether `pointer`, in framebuffer pixels, is over what the column floats over the map.
        [[nodiscard]] bool overBox(const ui::UiTree& tree, platform::PointerPosition pointer,
                                   int uiScale) const;
        // The wheel over the minimap still zooms the map.
        [[nodiscard]] bool overMinimap(const ui::UiTree& tree) const { return m_minimap.hovered(tree); }
        // What is drawn on the map for the column: tile tints over the ground just drawn, lines and marks
        // after the world. `mapChanges` differs whenever the shown map does. `overlay` is kept between calls,
        // as PlayersPage::updateRevealAreas wants it; true when it was rebuilt.
        [[nodiscard]] bool drawOnGround(const EditorSession& session, render::TerrainRenderer& terrain,
                                        const render::TerrainCamera& camera, render::Viewport view,
                                        std::uint64_t mapChanges, render::MapDrawList& overlay) {
            m_overlays.drawGround(session, terrain, camera, view, mapChanges);
            return m_players.updateRevealAreas(session, showsStarts(), overlay);
        }
        // Adds the shown page's marks to the sprites of the frame. `pointed` is the tile a press on the map
        // would act on; none when the pointer is off the map or a stroke is running.
        void addMapSprites(const EditorSession& session, const sim::TerrainView& terrain,
                           std::optional<sim::TilePos> pointed, render::WorldSpriteLayer& sprites) const {
            if (showsStarts()) {
                m_players.addMarks(session, terrain, pointed, sprites);
            }
        }
        void drawOnTop(const render::TerrainRenderer& terrain, const render::TerrainCamera& camera,
                       render::Viewport view) const {
            m_overlays.drawTop(terrain, camera, view);
        }

    private:
        // Takes back the last step or repeats the last one taken back, and shows what that changed.
        static void step(EditorSession& session, bool redo);
        // Whether what the player settings place is marked, on the map and every player's start on the
        // minimap: only while those settings are up.
        [[nodiscard]] bool showsStarts() const noexcept {
            return m_pages.shown() == &m_players && m_players.showsSettings();
        }
        // The pages of the tabs and those without one.
        [[nodiscard]] std::array<EditorPage*, 6> allPages() noexcept;

        // Controls draw in the order they are made, so the members are declared in that order.
        PanelBackdrop m_backdrop;
        ui::ControlId m_tabRow = ui::kNoControl;
        std::array<ui::ControlId, kEditorTabCount> m_tabs{};
        TerrainPage m_terrain;
        TownPage m_town;
        PlayersPage m_players;
        EditorMenuPage m_menu;
        SelectionPage m_selection;
        ui::ControlId m_head = ui::kNoControl;
        PlayerSelector m_selector;
        ui::ControlId m_foot = ui::kNoControl;
        ui::ControlId m_undo = ui::kNoControl;
        ui::ControlId m_redo = ui::kNoControl;
        CheckView m_checks;
        Overlays m_overlays;
        ViewLayers m_view;
        MinimapView m_minimap;
        PageSwitch m_pages;
        bool m_shown = true;
    };

}
