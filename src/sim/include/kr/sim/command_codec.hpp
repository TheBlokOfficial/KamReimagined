#pragma once

#include <kr/sim/command.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace kr::sim {

    // Binary form of a command sequence, for replays and lockstep (ADR-0002 point 3), in BinaryWriter's wire
    // format: u32 count, then per command u8 hand, u8 Command alternative index and the fields in declaration
    // order (an EntityId as slot and generation, an optional direction as bool and u8). Values are not
    // judged: World ignores what it cannot apply, so every queued command survives a round trip.
    // Precondition: commands.size() fits in u32.
    [[nodiscard]] std::vector<std::byte> encodeCommands(std::span<const IssuedCommand> commands);

    // Empty for malformed input: truncated, trailing bytes, an unknown alternative, a bool other than 0 or 1,
    // a non-canonical empty id or direction, an enum value out of its range. Allocates at most in proportion
    // to `bytes`.
    [[nodiscard]] std::optional<std::vector<IssuedCommand>> decodeCommands(std::span<const std::byte> bytes);

}
