#pragma once

#include <kr/sim/command.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace kr::net {

    // Version byte at the start of every encoded message; a peer speaking another version is refused.
    inline constexpr std::uint8_t kProtocolVersion = 1;

    // The ack value of a bundle command that no peer is waiting for (another hand's, or not a player intent).
    inline constexpr std::uint32_t kNoSeq = 0xFFFFFFFFu;

    // A client's request to run one command. It carries no hand: the host stamps the hand from the peer's
    // slot, never from the message. `clientSeq` is the client's own running number, echoed back in the bundle
    // that applies the command so the client can drop it from its in-flight list.
    struct Intent {
        std::uint32_t clientSeq = 0;
        sim::Command command;
    };

    // What the host sealed for one tick: the commands to enqueue before the tick whose world tick count is
    // `key`, in issue order, each with the hand that issued it. `ackSeqs` runs parallel to `commands`: the
    // receiving peer's clientSeq where the command answers one of its intents, kNoSeq elsewhere. Sizes must
    // be equal.
    struct TurnBundle {
        std::uint64_t key = 0;
        std::vector<sim::IssuedCommand> commands;
        std::vector<std::uint32_t> ackSeqs;
    };

    // The alternative index is the wire kind, so alternatives are only ever appended.
    using Message = std::variant<Intent, TurnBundle>;

    // Wire form: u8 protocol version, u8 alternative index, then the fields in BinaryWriter's format.
    // Commands travel as the command codec's block (an Intent's as a block of one command with hand kNoHand).
    // Precondition: a TurnBundle's ackSeqs and commands have equal sizes; sizes fit in u32.
    [[nodiscard]] std::vector<std::byte> encodeMessage(const Message& message);

    // Empty for malformed input: wrong version, unknown kind, truncated, trailing bytes, a command block that
    // does not decode, an Intent whose block is not exactly one command, a bundle whose ack count differs
    // from its command count. Allocates at most in proportion to `bytes`.
    [[nodiscard]] std::optional<Message> decodeMessage(std::span<const std::byte> bytes);

}
