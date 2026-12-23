#pragma once

#include "../quit_page.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "map_settings_page.hpp"
#include "name_entry.hpp"
#include "resize_view.hpp"

#include <kr/data/localized_texts.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace kr::game {

    // The Menu tab: saving, trying the map, the map's size and settings, the game's settings and, set apart,
    // leaving the editor, without a title. In their place come the name to save under, the size page and the
    // map's settings, which have one, and the question whether unsaved changes may be lost.
    class EditorMenuPage final : public EditorPage {
    public:
        EditorMenuPage(ui::UiTree& tree, const data::LocalizedTexts& texts);

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        // The frame's clicks. With `unsaved`, leaving is asked about before it is requested.
        void click(const ui::UiUpdate& update, bool unsaved);
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        bool escape() override;
        // Whether the menu itself is up, not the question or one of the views that take its place.
        [[nodiscard]] bool atHome() const noexcept {
            return !m_entry.isOpen() && !m_resize.isOpen() && !m_mapSettings.isOpen() && !m_asked;
        }
        // The tiles the open size page would add on each side; all zeros without it.
        [[nodiscard]] mapdoc::MapResize resizeEntered() const noexcept { return m_resize.entered(); }
        // Opens the size page with `by` in its fields.
        void openResize(const mapdoc::MapResize& by);
        // The part of refresh() that needs no map: shows the controls of the view the page is on.
        void showView(ui::UiTree& tree);
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const override {
            return m_entry.hasFocus(tree) || m_resize.hasFocus(tree);
        }
        // The keys of a frame while textFocus().
        void textKeys(ui::UiTree& tree, const platform::Input& keys);

        // Back to the menu itself, from the question or a view in its place.
        void home();
        // Asks whether the unsaved changes may be lost, as the button that closes the editor does.
        void askClose() {
            home();
            m_asked = true;
        }
        // Whether that question or the name to save under is up.
        [[nodiscard]] bool asking() const noexcept { return m_asked || m_entry.isOpen(); }

        // As the page's own button or the shortcut: save where the map came from, or try it.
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
            m_asked = false;
            m_status.clear();
        }
        // Shows what went wrong in opening, saving or testing the map, until the next success.
        void showFailure(std::string message) { m_status = std::move(message); }

        // What the player asked for since the last call, once.
        [[nodiscard]] std::optional<EditorRequest> takeRequest() noexcept {
            return std::exchange(m_request, std::nullopt);
        }

    private:
        void apply(const NameEntry::Result& result);

        ui::UiTree& m_tree;
        NameEntry m_entry;
        MapSettingsPage m_mapSettings;
        ResizeView m_resize;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_menuRoot = ui::kNoControl;
        ui::ControlId m_save = ui::kNoControl;
        ui::ControlId m_try = ui::kNoControl;
        ui::ControlId m_openMapSettings = ui::kNoControl;
        ui::ControlId m_resizeButton = ui::kNoControl;
        ui::ControlId m_resizeTitle = ui::kNoControl;
        ui::ControlId m_settings = ui::kNoControl;
        ui::ControlId m_leave = ui::kNoControl;
        ui::ControlId m_statusLabel = ui::kNoControl;
        ui::ControlId m_quitRoot = ui::kNoControl; // holds m_confirm
        QuitPage m_confirm;
        std::string m_status;
        bool m_asked = false; // leaving waits for the player to agree to lose the changes
        std::optional<EditorRequest> m_request;
    };

}
