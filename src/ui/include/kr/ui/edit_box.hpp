#pragma once

#include <kr/platform/input.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace kr::ui {

    // The characters an edit field accepts.
    enum class AllowedChars : std::uint8_t {
        Text,         // every printable character: anything but an end of line or a control character
        Ansi7,        // printable ASCII except '|' (codes 32..123 and 125..126)
        Digits,       // '0'..'9'
        SignedDigits, // '0'..'9' and '-'
        Chat,         // Text without '|' (the line separator of a memo) and without code 176
    };

    // Whether `c` is in the set.
    [[nodiscard]] bool isAllowed(AllowedChars set, char c) noexcept;

    // The text and caret of a single-line edit field, single-byte characters only. It draws nothing: the
    // owner shows display() in a label over a bevel, so the logic stays free of the widget tree.
    class EditBox {
    public:
        EditBox() = default;
        // `maxLength` characters at most; characters in `forbidden` are refused.
        explicit EditBox(std::size_t maxLength, std::string forbidden = {})
            : m_maxLength(maxLength), m_forbidden(std::move(forbidden)) {}
        // `maxLength` characters at most, only characters of `allowed`.
        EditBox(std::size_t maxLength, AllowedChars allowed) : m_maxLength(maxLength), m_allowed(allowed) {}

        // Changes the limits for later input; the text already there is cut to the maximum (the caret
        // follows) and otherwise kept.
        void setLimits(std::size_t maxLength, AllowedChars allowed);

        // Replaces the text (cut to the maximum) and puts the caret at its end, with nothing selected.
        void setText(std::string text);
        [[nodiscard]] const std::string& text() const noexcept { return m_text; }
        [[nodiscard]] std::size_t caret() const noexcept { return m_caret; }

        // The selection is the span between the anchor and the caret; empty when they are equal. Every
        // `extend` parameter below keeps the anchor (growing the selection) instead of moving it to the
        // caret.
        [[nodiscard]] bool hasSelection() const noexcept { return m_anchor != m_caret; }
        [[nodiscard]] std::size_t selectionBegin() const noexcept { return std::min(m_anchor, m_caret); }
        [[nodiscard]] std::size_t selectionEnd() const noexcept { return std::max(m_anchor, m_caret); }
        [[nodiscard]] std::string selectedText() const;
        void selectAll() noexcept;
        // Puts the caret at `position` (clamped to the text).
        void setCaret(std::size_t position, bool extend = false) noexcept;

        // Inserts at the caret, replacing the selection; false (and the selection kept) when the character is
        // refused or the text would be over the maximum.
        bool insert(char c);
        // Inserts the accepted characters of `text` (printable ASCII allowed by the limits) in place of the
        // selection, stopping at the maximum length; true when anything changed.
        bool paste(std::string_view text);
        // Removes the selection and returns it.
        std::string cut();
        // Remove the selection, or else the character before or at the caret.
        void backspace();
        void erase();
        // Without `extend`, a selection collapses to its near edge instead of moving the caret further.
        void moveLeft(bool extend = false) noexcept;
        void moveRight(bool extend = false) noexcept;
        void moveWordLeft(bool extend = false) noexcept;
        void moveWordRight(bool extend = false) noexcept;
        void home(bool extend = false) noexcept { setCaret(0, extend); }
        void end(bool extend = false) noexcept { setCaret(m_text.size(), extend); }

        // Applies this frame's typed characters and editing keys, and the clipboard keys when the input
        // carries a clipboard; true when the text changed.
        bool update(const platform::Input& input);

        // The text with a "|" at the caret.
        [[nodiscard]] std::string display() const;

    private:
        std::string m_text;
        void deleteSelection() noexcept;

        std::size_t m_caret = 0;
        std::size_t m_anchor = 0;
        std::size_t m_maxLength = 64;
        std::string m_forbidden;
        AllowedChars m_allowed = AllowedChars::Text;
    };

}
