#pragma once

#include "screen.hpp"

#include <cassert>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace kr::game {

    // The screens of a run, the last one on top. It owns them and calls their onEnter()/onLeave(). A screen
    // does not move in memory while it is on the stack, so a push from inside a screen's own frame is safe;
    // removing that screen from inside its frame is not.
    class ScreenStack {
    public:
        // Covers the top screen (its onLeave()) with `screen`, which gets onEnter().
        void push(std::unique_ptr<Screen> screen) {
            if (!m_screens.empty()) {
                m_screens.back()->onLeave();
            }
            m_screens.push_back(std::move(screen));
            m_screens.back()->onEnter();
        }

        // Destroys the top screen after its onLeave(), then calls onEnter() on the one below. Needs
        // size() > 1.
        void pop() {
            assert(m_screens.size() > 1);
            m_screens.back()->onLeave();
            m_screens.pop_back();
            m_screens.back()->onEnter();
        }

        // Puts `screen` in place of the only one, which gets onLeave() and is destroyed; onto an empty stack
        // it is a push. Needs size() <= 1.
        void replaceBottom(std::unique_ptr<Screen> screen) {
            assert(m_screens.size() <= 1);
            clear();
            push(std::move(screen));
        }

        // Destroys every screen, top down. Only the top one gets onLeave(), and no screen gets onEnter().
        void clear() {
            if (!m_screens.empty()) {
                m_screens.back()->onLeave();
            }
            while (!m_screens.empty()) {
                m_screens.pop_back();
            }
        }

        // Needs a non-empty stack.
        [[nodiscard]] Screen& top() {
            assert(!m_screens.empty());
            return *m_screens.back();
        }
        [[nodiscard]] bool empty() const noexcept { return m_screens.empty(); }
        [[nodiscard]] std::size_t size() const noexcept { return m_screens.size(); }

    private:
        std::vector<std::unique_ptr<Screen>> m_screens;
    };

}
