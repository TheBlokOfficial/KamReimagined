#include "name_entry.hpp"

#include <kr/data/own_texts.hpp>
#include <kr/menu/save_name.hpp>
#include <kr/ui/panel_kit.hpp>

#include <utility>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kSaveText = 343;   // "Save"
        constexpr std::uint32_t kCancelText = 551; // "Cancel"
        constexpr std::size_t kMaxNameLength = 40;
        constexpr int kFieldHeight = 20;
        constexpr int kMessageHeight = 4 * ui::kSidePageLabelHeight;
        constexpr int kLabelY = ui::kSidePageTop + ui::kSidePageLabelStep + ui::kSidePageGap;
        constexpr int kFieldY = kLabelY + ui::kSidePageLabelStep;
        constexpr int kMessageY = kFieldY + kFieldHeight + ui::kSidePageGap;
        constexpr int kSaveY = kMessageY + kMessageHeight + ui::kSidePageGap;
        constexpr int kCancelY = kSaveY + ui::kSidePageButtonStep;

    }

    NameEntry::NameEntry(ui::UiTree& tree, ui::ControlId parent, const data::LocalizedTexts& texts)
        : m_badName(texts.text(data::kTextEditorBadName)) {
        m_title = tree.addLabel({0, ui::kSidePageTop, ui::kSidePageWidth, ui::kSidePageLabelHeight},
                                texts.text(data::kTextEditorSaveTitle), ui::FontId::Outline, parent,
                                ui::TextAlign::Center);
        m_label = tree.addLabel({0, kLabelY, ui::kSidePageWidth, ui::kSidePageLabelHeight},
                                texts.text(data::kTextEditorMapName), ui::FontId::Grey, parent);
        m_field = tree.addEdit({0, kFieldY, ui::kSidePageWidth, kFieldHeight}, parent);
        tree.setEditLimits(m_field, kMaxNameLength, ui::AllowedChars::Ansi7);
        m_message = tree.addLabel({0, kMessageY, ui::kSidePageWidth, kMessageHeight}, {}, ui::FontId::Grey,
                                  parent, ui::TextAlign::Center);
        tree.control(m_message).wrap = true;
        m_save = tree.addGameButton({0, kSaveY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                    texts.text(kSaveText), parent);
        m_cancel = tree.addGameButton({0, kCancelY, ui::kSidePageWidth, ui::kSidePageButtonHeight},
                                      texts.text(kCancelText), parent);
        show(tree, false);
    }

    void NameEntry::open(ui::UiTree& tree, std::string preset, std::string note) {
        tree.setEditText(m_field, std::move(preset));
        tree.control(m_message).text = std::move(note);
        show(tree, true);
        m_wantsFocus = true;
    }

    void NameEntry::close(ui::UiTree& tree) {
        if (hasFocus(tree)) {
            tree.clearFocus();
        }
        show(tree, false);
        m_wantsFocus = false;
    }

    void NameEntry::refuse(ui::UiTree& tree, std::string message) {
        tree.control(m_message).text = std::move(message);
        m_wantsFocus = true;
    }

    void NameEntry::refresh(ui::UiTree& tree) {
        if (m_open && std::exchange(m_wantsFocus, false)) {
            tree.focusEdit(m_field);
        }
    }

    std::optional<NameEntry::Result> NameEntry::handle(ui::UiTree& tree, const ui::UiUpdate& update) {
        if (!m_open) {
            return std::nullopt;
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_save) {
                return confirm(tree);
            }
            if (click.control == m_cancel) {
                return Result{};
            }
        }
        return std::nullopt;
    }

    std::optional<NameEntry::Result> NameEntry::handleKeys(ui::UiTree& tree, const platform::Input& keys) {
        if (keys.wasPressed(platform::Key::Escape)) {
            return Result{};
        }
        return keys.wasPressed(platform::Key::Enter) ? confirm(tree) : std::nullopt;
    }

    std::optional<NameEntry::Result> NameEntry::confirm(ui::UiTree& tree) {
        const std::string& name = tree.editText(m_field);
        if (!menu::isValidSaveName(name)) {
            refuse(tree, m_badName);
            return std::nullopt;
        }
        return Result{.name = name};
    }

    void NameEntry::show(ui::UiTree& tree, bool shown) {
        m_open = shown;
        for (const ui::ControlId id : {m_title, m_label, m_field, m_message, m_save, m_cancel}) {
            tree.control(id).visible = shown;
        }
    }

}
