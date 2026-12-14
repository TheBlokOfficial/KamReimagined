#include <kr/core/binary_stream.hpp>
#include <kr/net/message.hpp>
#include <kr/sim/command_codec.hpp>
#include <kr/sim/house.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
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

        // A string over the lobby text bound fails the reader, so the caller refuses the message.
        std::string readText(core::BinaryReader& reader) {
            std::string text = reader.readString();
            if (text.size() > kMaxLobbyText) {
                reader.fail(core::ReadError::InvalidValue);
                return {};
            }
            return text;
        }

        // Reads an enum stored as u8; a value above `last` fails the reader.
        template <typename Enum> Enum readEnum(core::BinaryReader& reader, Enum last) {
            const std::uint8_t value = reader.readU8();
            if (value > static_cast<std::uint8_t>(last)) {
                reader.fail(core::ReadError::InvalidValue);
                return Enum{};
            }
            return static_cast<Enum>(value);
        }

        // Reads a slot count; refused above the bound before anything is reserved.
        std::uint8_t readSlotCount(core::BinaryReader& reader) {
            const std::uint8_t count = reader.readU8();
            if (count > kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
                return 0;
            }
            return count;
        }

        void checkTeamAndColor(core::BinaryReader& reader, std::uint8_t team, std::uint8_t color) {
            if (team > kMaxLobbyTeam || color > kMaxLobbyColor) {
                reader.fail(core::ReadError::InvalidValue);
            }
        }

        void writeSlot(core::BinaryWriter& writer, const LobbySlotState& slot) {
            writer.writeU8(static_cast<std::uint8_t>(slot.kind));
            writer.writeU32(slot.peer);
            writer.writeString(slot.name);
            writer.writeU32(slot.flag);
            writer.writeU8(slot.location);
            writer.writeU8(slot.team);
            writer.writeU8(slot.color);
            writer.writeBool(slot.ready);
            writer.writeU32(slot.mapBytesDone);
            writer.writeU32(slot.mapBytesTotal);
        }

        LobbySlotState readSlot(core::BinaryReader& reader) {
            LobbySlotState slot;
            slot.kind = readEnum(reader, LobbySlotKind::Human);
            slot.peer = reader.readU32();
            slot.name = readText(reader);
            slot.flag = reader.readU32();
            slot.location = reader.readU8();
            slot.team = reader.readU8();
            slot.color = reader.readU8();
            slot.ready = reader.readBool();
            slot.mapBytesDone = reader.readU32();
            slot.mapBytesTotal = reader.readU32();
            checkTeamAndColor(reader, slot.team, slot.color);
            if (slot.location != kRandomLocation && slot.location >= sim::kMaxPlayers) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return slot;
        }

        void writeMatchSlot(core::BinaryWriter& writer, const MatchStartSlot& slot) {
            writer.writeU8(static_cast<std::uint8_t>(slot.kind));
            writer.writeU8(slot.location);
            writer.writeU8(slot.team);
            writer.writeU8(slot.color);
            writer.writeU32(slot.peer);
            writer.writeU8(slot.hand);
        }

        MatchStartSlot readMatchSlot(core::BinaryReader& reader) {
            MatchStartSlot slot;
            slot.kind = readEnum(reader, LobbySlotKind::Human);
            slot.location = reader.readU8();
            slot.team = reader.readU8();
            slot.color = reader.readU8();
            slot.peer = reader.readU32();
            slot.hand = reader.readU8();
            checkTeamAndColor(reader, slot.team, slot.color);
            if (slot.location >= sim::kMaxPlayers || slot.hand >= sim::kMaxPlayers) {
                reader.fail(core::ReadError::InvalidValue);
            }
            return slot;
        }

        std::optional<Message> decodeLobbyJoin(core::BinaryReader& reader) {
            LobbyJoin join;
            join.name = readText(reader);
            join.flag = reader.readU32();
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return join;
        }

        std::optional<Message> decodeLobbyRequest(core::BinaryReader& reader) {
            LobbyRequest request;
            request.kind = readEnum(reader, LobbyRequestKind::SetFlags);
            request.row = reader.readU8();
            request.value = reader.readU32();
            request.text = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return request;
        }

        std::optional<Message> decodeChatPost(core::BinaryReader& reader) {
            LobbyChatPost post;
            post.mode = readEnum(reader, LobbyChatMode::Whisper);
            post.target = reader.readU8();
            post.text = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return post;
        }

        std::optional<Message> decodeLobbyState(core::BinaryReader& reader) {
            LobbyStateMsg message;
            LobbyState& state = message.state;
            state.version = reader.readU32();
            state.owner = reader.readU32();
            state.mapKey = readText(reader);
            state.mapHash = reader.readU32();
            state.fightMode = reader.readBool();
            state.fog = reader.readBool();
            state.speedStep = reader.readU8();
            if (state.speedStep > kMaxLobbySpeedStep) {
                reader.fail(core::ReadError::InvalidValue);
            }
            state.hostDoesSetup = reader.readBool();
            state.randomizeTeamLocations = reader.readBool();
            const std::uint8_t count = readSlotCount(reader);
            for (std::uint8_t i = 0; i < count && reader.ok(); ++i) {
                state.slots.push_back(readSlot(reader));
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return message;
        }

        std::optional<Message> decodeChatLine(core::BinaryReader& reader) {
            LobbyChatLine line;
            line.senderRow = reader.readU8();
            if (line.senderRow >= kMaxLobbySlots) {
                reader.fail(core::ReadError::InvalidValue);
            }
            line.mode = readEnum(reader, LobbyChatMode::Whisper);
            line.text = readText(reader);
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return line;
        }

        std::optional<Message> decodeMatchStart(core::BinaryReader& reader) {
            MatchStart start;
            start.mapKey = readText(reader);
            start.mapHash = reader.readU32();
            start.seed = reader.readU64();
            start.fightMode = reader.readBool();
            start.fog = reader.readBool();
            const std::uint8_t count = readSlotCount(reader);
            for (std::uint8_t i = 0; i < count && reader.ok(); ++i) {
                start.slots.push_back(readMatchSlot(reader));
            }
            if (!reader.ok() || reader.remaining() != 0) {
                return std::nullopt;
            }
            return start;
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
        } else if (const auto* bundle = std::get_if<TurnBundle>(&message)) {
            writer.writeU64(bundle->key);
            writer.writeBytes(sim::encodeCommands(bundle->commands));
            writer.writeU32(static_cast<std::uint32_t>(bundle->ackSeqs.size()));
            for (const std::uint32_t seq : bundle->ackSeqs) {
                writer.writeU32(seq);
            }
        } else if (const auto* join = std::get_if<LobbyJoin>(&message)) {
            writer.writeString(join->name);
            writer.writeU32(join->flag);
        } else if (const auto* request = std::get_if<LobbyRequest>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(request->kind));
            writer.writeU8(request->row);
            writer.writeU32(request->value);
            writer.writeString(request->text);
        } else if (const auto* post = std::get_if<LobbyChatPost>(&message)) {
            writer.writeU8(static_cast<std::uint8_t>(post->mode));
            writer.writeU8(post->target);
            writer.writeString(post->text);
        } else if (const auto* lobby = std::get_if<LobbyStateMsg>(&message)) {
            const LobbyState& state = lobby->state;
            writer.writeU32(state.version);
            writer.writeU32(state.owner);
            writer.writeString(state.mapKey);
            writer.writeU32(state.mapHash);
            writer.writeBool(state.fightMode);
            writer.writeBool(state.fog);
            writer.writeU8(state.speedStep);
            writer.writeBool(state.hostDoesSetup);
            writer.writeBool(state.randomizeTeamLocations);
            writer.writeU8(static_cast<std::uint8_t>(state.slots.size()));
            for (const LobbySlotState& slot : state.slots) {
                writeSlot(writer, slot);
            }
        } else if (const auto* line = std::get_if<LobbyChatLine>(&message)) {
            writer.writeU8(line->senderRow);
            writer.writeU8(static_cast<std::uint8_t>(line->mode));
            writer.writeString(line->text);
        } else {
            const auto& start = std::get<MatchStart>(message);
            writer.writeString(start.mapKey);
            writer.writeU32(start.mapHash);
            writer.writeU64(start.seed);
            writer.writeBool(start.fightMode);
            writer.writeBool(start.fog);
            writer.writeU8(static_cast<std::uint8_t>(start.slots.size()));
            for (const MatchStartSlot& slot : start.slots) {
                writeMatchSlot(writer, slot);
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
        case 2:
            return decodeLobbyJoin(reader);
        case 3:
            return decodeLobbyRequest(reader);
        case 4:
            return decodeChatPost(reader);
        case 5:
            return decodeLobbyState(reader);
        case 6:
            return decodeChatLine(reader);
        case 7:
            return decodeMatchStart(reader);
        default:
            return std::nullopt;
        }
    }

}
