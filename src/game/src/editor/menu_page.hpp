#pragma once

#include "../quit_page.hpp"
#include "../side_menu.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "name_entry.hpp"

#include <kr/content/map_catalog.hpp>
#include <kr/data/localized_texts.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // The Menu tab: the match's menu page with a new map, another map, saving, settings and leaving the
    // editor. In its place come the page with the size of a new map, the list of maps to open, the name to
    // save under, and the question whether unsaved changes may be lost.
    class EditorMenuPage final : public EditorPage {
    public:
        // The maps of one of the game's two lists, single-player or multiplayer.
        using MapLister = std::function<std::vector<content::MapEntry>(bool multiplayer)>;

        // `newSize` is the width and height in tiles the new map page starts on. Without `maps` the list of
        // maps stays empty.
        EditorMenuPage(ui::UiTree& tree, const data::LocalizedTexts& texts, MapLister maps = {},
                       std::array<int, 2> newSize = {128, 128});

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        // The frame's clicks. With `unsaved`, a choice that would lose the open map's changes is asked about
        // before it is requested.
        void click(const ui::UiUpdate& update, bool unsaved);
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        bool escape() override;
        // The part of refresh() that needs no map: shows the controls of the view the page is on.
        void showView(ui::UiTree& tree);
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const override { return m_entry.hasFocus(tree); }
        // The keys of a frame while textFocus().
        void textKeys(ui::UiTree& tree, const platform::Input& keys);

        // Back to the menu itself, dropping any question and name entry.
        void home();
        // For a map just opened: home(), without the last failure.
        void reset() {
            home();
            m_status.clear();
        }

        // As the page's own buttons, for the shortcuts.
        void requestSave() { m_request = EditorRequest{.kind = EditorRequest::Kind::Save}; }
        void requestTry() { m_request = EditorRequest{.kind = EditorRequest::Kind::Try}; }
        // Asks for the name to save under.
        void askName(std::string preset, std::string note) {
            home();
            m_entry.open(m_tree, std::move(preset), std::move(note));
        }
        void refuseName(std::string message) { m_entry.refuse(m_tree, std::move(message)); }
        // The map was saved: closes the name entry, drops the question about unsaved changes and clears
        // the last failure.
        void saved() {
            m_entry.close(m_tree);
            m_asked.reset();
            m_status.clear();
        }
        // Shows why the last save or test failed, until the next success.
        void showFailure(std::string message) { m_status = std::move(message); }

        // The music track buttons since the last call, once: +1 next, -1 previous, 0 none.
        [[nodiscard]] int takeTrackStep() noexcept { return std::exchange(m_trackStep, 0); }
        void setTrackTitle(ui::UiTree& tree, const std::string& title) {
            showTrackTitle(tree, m_menu, title);
        }

        // What the player asked for since the last call, once.
        [[nodiscard]] std::optional<EditorRequest> takeRequest() noexcept {
            return std::exchange(m_request, std::nullopt);
        }

    private:
        enum class View : std::uint8_t { Menu, NewMap, Load };

        void apply(const NameEntry::Result& result);
        // Requests `request`, or first asks `question` with a button `yes` when `unsaved`.
        void ask(EditorRequest request, bool unsaved, std::uint32_t question, std::uint32_t yes);
        // Fills the list with the maps of the chosen kind, none selected.
        void listMaps();
        void select(int key);

        ui::UiTree& m_tree;
        const data::LocalizedTexts& m_texts;
        MapLister m_lister;
        NameEntry m_entry;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_menuRoot = ui::kNoControl;
        SideMenu m_menu;
        ui::ControlId m_statusLabel = ui::kNoControl;
        ui::ControlId m_newRoot = ui::kNoControl;
        std::array<ui::ControlId, 2> m_sides{}; // width, height
        ui::ControlId m_create = ui::kNoControl;
        ui::ControlId m_loadRoot = ui::kNoControl;
        ui::ControlId m_kind = ui::kNoControl;
        ui::ControlId m_list = ui::kNoControl;
        ui::ControlId m_info = ui::kNoControl;
        ui::ControlId m_load = ui::kNoControl;
        std::vector<content::MapEntry> m_maps; // by the list's row key
        int m_listedKind = 0;
        int m_selected = ui::kNoListKey;
        ui::ControlId m_quitRoot = ui::kNoControl; // holds m_confirm
        QuitPage m_confirm;
        std::string m_status;
        View m_view = View::Menu;
        std::optional<EditorRequest> m_asked; // waits for the player to agree to lose the changes
        int m_trackStep = 0;
        std::optional<EditorRequest> m_request;
    };

}
