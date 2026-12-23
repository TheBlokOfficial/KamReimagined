#include <kr/ai/command_sink.hpp>

#include <variant>

namespace kr::ai {

    bool CommandSink::issue(const sim::Command& command) {
        if (std::holds_alternative<sim::HandLeft>(command) ||
            std::holds_alternative<sim::HandAbsent>(command)) {
            return false;
        }
        m_enqueue(sim::IssuedCommand{.hand = m_hand, .command = command});
        return true;
    }

}
