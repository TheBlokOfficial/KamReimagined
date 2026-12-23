#pragma once

#include <kr/sim/command.hpp>

#include <cstdint>
#include <functional>
#include <utility>

namespace kr::ai {

    // The only way a controller acts (ADR-0030 "Same interface as a human"): ordinary player commands as
    // issued by the hand it is bound to, handed to `enqueue` (World::enqueue(hand, ...) in the game), so they
    // pass the same queue, log, validation and delay as a human's.
    class CommandSink {
    public:
        using Enqueue = std::function<void(const sim::IssuedCommand&)>;

        CommandSink(std::uint8_t hand, Enqueue enqueue) : m_hand(hand), m_enqueue(std::move(enqueue)) {}

        [[nodiscard]] std::uint8_t hand() const noexcept { return m_hand; }

        // Queues `command` for the bound hand. HandLeft and HandAbsent are refused (false): only the match's
        // host issues them, and World::enqueue would apply them whatever the hand.
        bool issue(const sim::Command& command);

    private:
        std::uint8_t m_hand;
        Enqueue m_enqueue;
    };

}
