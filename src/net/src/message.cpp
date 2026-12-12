#include <kr/core/binary_stream.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command_codec.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace kr::net {

    namespace {

        std::optional<Message> decodeIntent(core::BinaryReader& reader) {
            Intent intent;
            intent.clientSeq = reader.readU32();
            const std::span<const std::byte> block = reader.readBytes();
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            auto commands = sim::decodeCommands(block);
            if (!commands || commands->size() != 1) {
                return std::nullopt;
            }
            intent.command = std::move(commands->front().command);
            return intent;
        }

        std::optional<Message> decodeBundle(core::BinaryReader& reader) {
            TurnBundle bundle;
            bundle.key = reader.readU64();
            const std::span<const std::byte> block = reader.readBytes();
            const std::uint32_t ackCount = reader.readU32();
            // Checked before reserving: each ack takes four bytes, so a larger count cannot be satisfied.
            if (!reader.ok() || ackCount > reader.remaining() / sizeof(std::uint32_t)) {
                return std::nullopt;
            }
            bundle.ackSeqs.reserve(ackCount);
            for (std::uint32_t i = 0; i < ackCount; ++i) {
                bundle.ackSeqs.push_back(reader.readU32());
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            auto commands = sim::decodeCommands(block);
            if (!commands || commands->size() != ackCount) {
                return std::nullopt;
            }
            bundle.commands = std::move(*commands);
            return bundle;
        }

    }

    std::vector<std::byte> encodeMessage(const Message& message) {
        core::BinaryWriter writer;
        writer.writeU8(kProtocolVersion);
        writer.writeU8(static_cast<std::uint8_t>(message.index()));
        if (const auto* intent = std::get_if<Intent>(&message)) {
            writer.writeU32(intent->clientSeq);
            const std::array<sim::IssuedCommand, 1> one{
                sim::IssuedCommand{.hand = sim::kNoHand, .command = intent->command}};
            writer.writeBytes(sim::encodeCommands(one));
        } else {
            const auto& bundle = std::get<TurnBundle>(message);
            writer.writeU64(bundle.key);
            writer.writeBytes(sim::encodeCommands(bundle.commands));
            writer.writeU32(static_cast<std::uint32_t>(bundle.ackSeqs.size()));
            for (const std::uint32_t seq : bundle.ackSeqs) {
                writer.writeU32(seq);
            }
        }
        return writer.takeBuffer();
    }

    std::optional<Message> decodeMessage(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        const std::uint8_t version = reader.readU8();
        const std::uint8_t kind = reader.readU8();
        if (!reader.ok() || version != kProtocolVersion) {
            return std::nullopt;
        }
        switch (kind) {
        case 0:
            return decodeIntent(reader);
        case 1:
            return decodeBundle(reader);
        default:
            return std::nullopt;
        }
    }

}
