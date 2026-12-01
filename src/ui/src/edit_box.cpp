#include <kr/ui/edit_box.hpp>

#include <utility>

namespace kr::ui {

    void EditBox::setText(std::string text) {
        if (text.size() > m_maxLength) {
            text.resize(m_maxLength);
        }
        m_text = std::move(text);
        m_caret = m_text.size();
    }

    bool EditBox::insert(char c) {
        if (m_text.size() >= m_maxLength || m_forbidden.find(c) != std::string::npos) {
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
