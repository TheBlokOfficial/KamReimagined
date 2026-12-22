#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/platform/window.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace kr::game {

    // Asks for the name of a map on a side page: a title, a field, a message and the buttons to confirm and
    // to cancel. A name Windows would refuse is answered on the spot; whether it is taken is for the caller,
    // who says so with refuse(). Hidden until open().
    class NameEntry {
    public:
        struct Result {
            std::optional<std::string> name; // none: cancelled
        };

        NameEntry(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts);

        // Shows the entry with `preset` in the field and `note` under it (may be empty).
        void open(ui::UiTree& tree, std::string preset, std::string note);
        void close(ui::UiTree& tree);
        // Shows why the last name was not accepted; the entry stays open.
        void refuse(ui::UiTree& tree, std::string message);
        [[nodiscard]] bool isOpen() const noexcept { return m_open; }
        [[nodiscard]] bool hasFocus(const ui::UiTree& tree) const { return tree.focusedEdit() == m_field; }
        // Gives the field the keyboard once the page shows it, the first time after open().
        void refresh(ui::UiTree& tree);
        [[nodiscard]] std::optional<Result> handle(ui::UiTree& tree, const ui::UiUpdate& update);
        // Enter confirms and Esc cancels; only while the field has the keyboard.
        [[nodiscard]] std::optional<Result> handleKeys(ui::UiTree& tree, const platform::Input& keys);

    private:
        [[nodiscard]] std::optional<Result> confirm(ui::UiTree& tree);
        void show(ui::UiTree& tree, bool shown);

        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_label = ui::kNoControl;
        ui::ControlId m_field = ui::kNoControl;
        ui::ControlId m_message = ui::kNoControl;
        ui::ControlId m_save = ui::kNoControl;
        ui::ControlId m_cancel = ui::kNoControl;
        std::string m_badName;
        bool m_open = false;
        bool m_wantsFocus = false;
    };

}
