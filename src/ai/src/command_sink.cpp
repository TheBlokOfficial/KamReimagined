#include <kr/ai/command_sink.hpp>

#include <variant>

namespace kr::ai {

    bool CommandSink::issue(const sim::Command& command) {
        if (std::holds_alternative<sim::SetVertexHeight>(command) ||
            std::holds_alternative<sim::AdjustVertexHeight>(command) ||
            std::holds_alternative<sim::SetVertexKind>(command)) {
            return false;
        }
        m_enqueue(sim::IssuedCommand{.hand = m_hand, .command = command});
        return true;
    }

}
