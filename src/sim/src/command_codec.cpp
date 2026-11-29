#include "command_visit.hpp"

#include <kr/core/archive.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/sim/command_codec.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace kr::sim {

    namespace {

        // The smallest encoded command is OrderGroupHalt: u8 hand, u8 alternative index, and the group id as
        // two u32. A count above remaining / this cannot be satisfied by the input.
        constexpr std::size_t kMinEncodedCommandBytes = 10;

    }

    std::vector<std::byte> encodeCommands(std::span<const IssuedCommand> commands) {
        core::BinaryWriter writer;
        core::SaveArchive ar(writer);
        ar.count(static_cast<std::uint32_t>(commands.size()), std::numeric_limits<std::uint32_t>::max());
        for (const IssuedCommand& issued : commands) {
            visitIssuedCommand(ar, issued);
        }
        return writer.takeBuffer();
    }

    std::optional<std::vector<IssuedCommand>> decodeCommands(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        core::LoadArchive ar(reader);
        std::uint32_t count = 0;
        // Bounded by the bytes left, so the reserve stays proportional to the input.
        ar.count(count, std::numeric_limits<std::uint32_t>::max());
        std::vector<IssuedCommand> commands;
        commands.reserve(std::min<std::size_t>(count, reader.remaining() / kMinEncodedCommandBytes));
        for (std::uint32_t i = 0; i < count && ar.ok(); ++i) {
            IssuedCommand issued;
            visitIssuedCommand(ar, issued);
            commands.push_back(std::move(issued));
        }
        if (!ar.ok() || reader.remaining() != 0) {
            return std::nullopt;
        }
        return commands;
    }

}
