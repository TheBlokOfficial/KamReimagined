#include <kr/ui/edit_box.hpp>

#include <algorithm>
#include <utility>

namespace kr::ui {

    bool isAllowed(AllowedChars set, char c) noexcept {
        const auto code = static_cast<unsigned char>(c);
        switch (set) {
        case AllowedChars::Text:
            return code >= 32 && code != 127;
        case AllowedChars::Ansi7:
            return code >= 32 && code <= 126 && c != '|';
        case AllowedChars::Digits:
            return c >= '0' && c <= '9';
        case AllowedChars::SignedDigits:
            return (c >= '0' && c <= '9') || c == '-';
        case AllowedChars::Chat:
            return code >= 32 && code != 127 && c != '|' && code != 176;
        }
        return false;
    }

    void EditBox::setLimits(std::size_t maxLength, AllowedChars allowed) {
        m_maxLength = maxLength;
        m_allowed = allowed;
        if (m_text.size() > m_maxLength) {
            m_text.resize(m_maxLength);
        }
        m_caret = std::min(m_caret, m_text.size());
        m_anchor = std::min(m_anchor, m_text.size());
    }

    void EditBox::setText(std::string text) {
        if (text.size() > m_maxLength) {
            text.resize(m_maxLength);
        }
        m_text = std::move(text);
        m_caret = m_text.size();
        m_anchor = m_caret;
    }

    std::string EditBox::selectedText() const {
        return m_text.substr(selectionBegin(), selectionEnd() - selectionBegin());
    }

    void EditBox::selectAll() noexcept {
        m_anchor = 0;
        m_caret = m_text.size();
    }

    void EditBox::setCaret(std::size_t position, bool extend) noexcept {
        m_caret = std::min(position, m_text.size());
        if (!extend) {
            m_anchor = m_caret;
        }
    }

    void EditBox::deleteSelection() noexcept {
        const std::size_t begin = selectionBegin();
        m_text.erase(begin, selectionEnd() - begin);
        m_caret = begin;
        m_anchor = begin;
    }

    bool EditBox::insert(char c) {
        const std::size_t kept = m_text.size() - (selectionEnd() - selectionBegin());
        if (kept >= m_maxLength || m_forbidden.find(c) != std::string::npos || !isAllowed(m_allowed, c)) {
            return false;
        }
        deleteSelection();
        m_text.insert(m_caret, 1, c);
        ++m_caret;
        m_anchor = m_caret;
        return true;
    }

    bool EditBox::paste(std::string_view text) {
        std::string accepted;
        for (const char c : text) {
            const auto code = static_cast<unsigned char>(c);
            if (code >= 32 && code < 127 && m_forbidden.find(c) == std::string::npos &&
                isAllowed(m_allowed, c)) {
                accepted.push_back(c);
            }
        }
        const std::size_t room = m_maxLength - (m_text.size() - (selectionEnd() - selectionBegin()));
        accepted.resize(std::min(accepted.size(), room));
        if (accepted.empty()) {
            return false;
        }
        deleteSelection();
        m_text.insert(m_caret, accepted);
        m_caret += accepted.size();
        m_anchor = m_caret;
        return true;
    }

    std::string EditBox::cut() {
        std::string selected = selectedText();
        deleteSelection();
        return selected;
    }

    void EditBox::backspace() {
        if (!hasSelection() && m_caret > 0) {
            m_anchor = m_caret - 1;
        }
        deleteSelection();
    }

    void EditBox::erase() {
        if (!hasSelection() && m_caret < m_text.size()) {
            m_anchor = m_caret + 1;
        }
        deleteSelection();
    }

    void EditBox::moveLeft(bool extend) noexcept {
        if (!extend && hasSelection()) {
            setCaret(selectionBegin());
        } else {
            setCaret(m_caret > 0 ? m_caret - 1 : 0, extend);
        }
    }

    void EditBox::moveRight(bool extend) noexcept {
        if (!extend && hasSelection()) {
            setCaret(selectionEnd());
        } else {
            setCaret(m_caret + 1, extend);
        }
    }

    void EditBox::moveWordLeft(bool extend) noexcept {
        std::size_t position = m_caret;
        while (position > 0 && m_text[position - 1] == ' ') {
            --position;
        }
        while (position > 0 && m_text[position - 1] != ' ') {
            --position;
        }
        setCaret(position, extend);
    }

    void EditBox::moveWordRight(bool extend) noexcept {
        std::size_t position = m_caret;
        while (position < m_text.size() && m_text[position] != ' ') {
            ++position;
        }
        while (position < m_text.size() && m_text[position] == ' ') {
            ++position;
        }
        setCaret(position, extend);
    }

    bool EditBox::update(const platform::Input& input) {
        using platform::Key;
        const std::string before = m_text;
        const bool shift = input.isDown(Key::Shift);
        // AltGr arrives as Ctrl+Alt on some layouts; it types characters and must not trigger shortcuts.
        const bool ctrl = input.isDown(Key::Ctrl) && !input.isDown(Key::Alt);
        // The modifiers at the key's own edge, so a tap shorter than a frame still counts.
        const auto chord = [&input](Key key) {
            const platform::Modifiers held = input.modifiersAtPress(key);
            return input.wasPressed(key) && held.ctrl && !held.alt;
        };
        for (const char c : input.typedText()) {
            insert(c);
        }
        if (chord(Key::A)) {
            selectAll();
        }
        if (platform::Clipboard* clipboard = input.clipboard(); clipboard != nullptr) {
            if (chord(Key::C) && hasSelection()) {
                clipboard->setText(selectedText());
            }
            if (chord(Key::X) && hasSelection()) {
                clipboard->setText(cut());
            }
            if (chord(Key::V)) {
                paste(clipboard->text());
            }
        }
        if (input.wasTyped(Key::Backspace)) {
            backspace();
        }
        if (input.wasTyped(Key::Delete)) {
            erase();
        }
        if (input.wasTyped(Key::Left)) {
            ctrl ? moveWordLeft(shift) : moveLeft(shift);
        }
        if (input.wasTyped(Key::Right)) {
            ctrl ? moveWordRight(shift) : moveRight(shift);
        }
        if (input.wasPressed(Key::Home)) {
            home(shift);
        }
        if (input.wasPressed(Key::End)) {
            end(shift);
        }
        return m_text != before;
    }

    std::string EditBox::display() const {
        std::string shown = m_text;
        shown.insert(m_caret, 1, '|');
        return shown;
    }

}
