#pragma once

#include <kr/platform/input.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace kr::ui {

    // The characters an edit field accepts.
    enum class AllowedChars : std::uint8_t {
        Text,   // every printable character: anything but an end of line or a control character
        Ansi7,  // printable ASCII except '|' (codes 32..123 and 125..126)
        Digits, // '0'..'9'
        Chat,   // Text without '|' (the line separator of a memo) and without code 176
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

        // Replaces the text (cut to the maximum) and puts the caret at its end.
        void setText(std::string text);
        [[nodiscard]] const std::string& text() const noexcept { return m_text; }
        [[nodiscard]] std::size_t caret() const noexcept { return m_caret; }

        // Inserts at the caret; false when the character is refused or the text is full.
        bool insert(char c);
        void backspace();
        void erase();
        void moveLeft() noexcept;
        void moveRight() noexcept;
        void home() noexcept { m_caret = 0; }
        void end() noexcept { m_caret = m_text.size(); }

        // Applies this frame's typed characters and editing keys; true when the text changed.
        bool update(const platform::Input& input);

        // The text with a "|" at the caret.
        [[nodiscard]] std::string display() const;

    private:
        std::string m_text;
        std::size_t m_caret = 0;
        std::size_t m_maxLength = 64;
        std::string m_forbidden;
        AllowedChars m_allowed = AllowedChars::Text;
    };

}
