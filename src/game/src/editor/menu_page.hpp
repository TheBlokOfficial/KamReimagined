#pragma once

#include "../quit_page.hpp"
#include "editor_context.hpp"
#include "editor_page.hpp"
#include "name_entry.hpp"

#include <kr/data/localized_texts.hpp>

#include <array>
#include <optional>
#include <string>
#include <utility>

namespace kr::game {

    // The Menu tab: Save, Try map and leaving the editor. In their place it asks for a
    // name to save under, or whether unsaved changes may be lost.
    class EditorMenuPage final : public EditorPage {
    public:
        EditorMenuPage(ui::UiTree& tree, const data::LocalizedTexts& texts);

        void handle(const ui::UiUpdate& update, const platform::Input& input,
                    EditorSession& session) override;
        void refresh(ui::UiTree& tree, const EditorSession& session) override;
        bool escape() override;
        [[nodiscard]] bool textFocus(const ui::UiTree& tree) const override { return m_entry.hasFocus(tree); }
        // The keys of a frame while textFocus().
        void textKeys(ui::UiTree& tree, const platform::Input& keys);

        // As the page's own buttons, for the shortcuts.
        void requestSave() { m_request = EditorRequest{.kind = EditorRequest::Kind::Save}; }
        void requestTry() { m_request = EditorRequest{.kind = EditorRequest::Kind::Try}; }
        // Asks for the name to save under.
        void askName(std::string preset, std::string note) {
            m_confirmingQuit = false;
            m_entry.open(m_tree, std::move(preset), std::move(note));
        }
        void refuseName(std::string message) { m_entry.refuse(m_tree, std::move(message)); }
        // The map was saved: closes the name entry, drops the question about unsaved changes and clears
        // the last failure.
        void saved() {
            m_entry.close(m_tree);
            m_confirmingQuit = false;
            m_status.clear();
        }
        // Shows why the last save or test failed, until the next success.
        void showFailure(std::string message) { m_status = std::move(message); }

        // What the player asked for since the last call, once.
        [[nodiscard]] std::optional<EditorRequest> takeRequest() noexcept {
            return std::exchange(m_request, std::nullopt);
        }

    private:
        void apply(const NameEntry::Result& result);

        ui::UiTree& m_tree;
        NameEntry m_entry;
        std::array<ui::ControlId, 3> m_main{}; // hidden while the page asks something
        ui::ControlId m_title = ui::kNoControl;
        std::string m_titleText;
        std::string m_entryTitle; // while the page asks for a name
        ui::ControlId m_save = ui::kNoControl;
        ui::ControlId m_try = ui::kNoControl;
        ui::ControlId m_quit = ui::kNoControl;
        ui::ControlId m_statusLabel = ui::kNoControl;
        ui::ControlId m_quitRoot = ui::kNoControl; // holds m_confirm
        QuitPage m_confirm;
        std::string m_status;
        bool m_confirmingQuit = false;
        std::optional<EditorRequest> m_request;
    };

}
