#pragma once

#include "transition.hpp"

#include <optional>
#include <utility>

namespace kr::game {

    // Holds the transition a screen ends with, so that the screen asks for the same one until it is
    // destroyed.
    class TransitionLatch {
    public:
        // The first terminal transition sticks, except that one from the session (fromSession()) replaces
        // the player's. None is ignored.
        void set(Transition transition) {
            if (transition.kind == Transition::Kind::None) {
                return;
            }
            if (!m_transition || (!m_transition->fromSession() && transition.fromSession())) {
                m_transition = std::move(transition);
            }
        }
        // Empty until a terminal transition was set.
        [[nodiscard]] const std::optional<Transition>& get() const noexcept { return m_transition; }

    private:
        std::optional<Transition> m_transition;
    };

}
