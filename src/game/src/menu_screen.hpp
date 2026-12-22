#pragma once

#include "screen.hpp"

#include <functional>
#include <string>
#include <utility>

namespace kr::game {

    // The main menu as a screen: it forwards to its owner, which keeps the menu itself, so the menu can be
    // rebuilt (language or developer-mode switch) while this screen stays on the stack.
    class MenuScreen final : public Screen {
    public:
        // All four must be set; what they capture outlives the screen.
        struct Calls {
            std::function<Transition()> frame;
            std::function<ui::ClickSound()> takeClickSound;
            std::function<void(const std::string&)> showLoading; // empty title: the default one
            std::function<void(const std::string&)> showError;
        };

        explicit MenuScreen(Calls calls) : m_calls(std::move(calls)) {}

        [[nodiscard]] Transition frame() override { return m_calls.frame(); }
        [[nodiscard]] ui::ClickSound takeClickSound() override { return m_calls.takeClickSound(); }
        void showLoading(const std::string& title) override { m_calls.showLoading(title); }
        void showLaunchError(const std::string& text) override { m_calls.showError(text); }

    private:
        Calls m_calls;
    };

}
