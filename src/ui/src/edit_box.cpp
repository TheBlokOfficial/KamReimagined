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
    }

    void EditBox::setText(std::string text) {
        if (text.size() > m_maxLength) {
            text.resize(m_maxLength);
        }
        m_text = std::move(text);
        m_caret = m_text.size();
    }

    bool EditBox::insert(char c) {
        if (m_text.size() >= m_maxLength || m_forbidden.find(c) != std::string::npos ||
            !isAllowed(m_allowed, c)) {
            return false;
        }
        m_text.insert(m_caret, 1, c);
        ++m_caret;
        return true;
    }

    void EditBox::backspace() {
        if (m_caret > 0) {
            m_text.erase(--m_caret, 1);
        }
    }

    void EditBox::erase() {
        if (m_caret < m_text.size()) {
            m_text.erase(m_caret, 1);
        }
    }

    void EditBox::moveLeft() noexcept {
        if (m_caret > 0) {
            --m_caret;
        }
    }

    void EditBox::moveRight() noexcept {
        if (m_caret < m_text.size()) {
            ++m_caret;
        }
    }

    bool EditBox::update(const platform::Input& input) {
        const std::string before = m_text;
        for (const char c : input.typedText()) {
            insert(c);
        }
        if (input.wasTyped(platform::Key::Backspace)) {
            backspace();
        }
        if (input.wasTyped(platform::Key::Delete)) {
            erase();
        }
        if (input.wasTyped(platform::Key::Left)) {
            moveLeft();
        }
        if (input.wasTyped(platform::Key::Right)) {
            moveRight();
        }
        if (input.wasPressed(platform::Key::Home)) {
            home();
        }
        if (input.wasPressed(platform::Key::End)) {
            end();
        }
        return m_text != before;
    }

    std::string EditBox::display() const {
        std::string shown = m_text;
        shown.insert(m_caret, 1, '|');
        return shown;
    }

}
