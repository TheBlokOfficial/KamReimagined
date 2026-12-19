#include <kr/core/binary_stream.hpp>
#include <kr/net/beacon_codec.hpp>
#include <kr/net/lan_details.hpp>
#include <kr/net/message.hpp>

#include <algorithm>

namespace kr::net {
    namespace {
        constexpr std::uint32_t kRequestMagic = 0x5144524b; // KRDQ, little endian
        constexpr std::uint32_t kReplyMagic = 0x5244524b;   // KRDR, little endian
        constexpr std::uint8_t kDetailsVersion = 1;
        constexpr std::size_t kHeaderBytes = 20;
        static_assert(kMaxLanReplyBytes ==
                      kHeaderBytes + 3 + kMaxLobbyText + kMaxLobbySlots * (8 + kMaxLanPlayerNameBytes));

        void writeHeader(core::BinaryWriter& writer, std::uint32_t magic, const LanRequest& request) {
            writer.writeU32(magic);
            writer.writeU8(kDetailsVersion);
            writer.writeU8(kProtocolVersion);
            writer.writeU32(request.instanceId);
            writer.writeU16(request.gamePort);
            writer.writeU64(request.nonce);
        }

        bool readHeader(core::BinaryReader& reader, std::uint32_t magic, LanRequest& request) {
            if (reader.readU32() != magic || reader.readU8() != kDetailsVersion ||
                reader.readU8() != kProtocolVersion) {
                return false;
            }
            request = {reader.readU32(), reader.readU16(), reader.readU64()};
            return reader.ok() && request.gamePort != 0;
        }

        bool valid(const LanDetails& details) {
            if (details.speedStep > kMaxLobbySpeedStep || details.mapName.size() > kMaxLobbyText ||
                !validLanText(details.mapName) || details.players.size() > kMaxLobbySlots) {
                return false;
            }
            bool hasHost = false;
            for (const auto& player : details.players) {
                if (player.name.size() > kMaxLanPlayerNameBytes || !validLanText(player.name) ||
                    player.team > kMaxLobbyTeam || player.color > kMaxLobbyColor ||
                    (hasHost && player.host)) {
                    return false;
                }
                hasHost |= player.host;
            }
            return true;
        }

        void writeLabel(core::BinaryWriter& writer, const std::string& label) {
            writer.writeU8(static_cast<std::uint8_t>(label.size()));
            for (char c : label) {
                writer.writeU8(static_cast<std::uint8_t>(c));
            }
        }

        std::string readLabel(core::BinaryReader& reader) {
            std::string label(reader.readU8(), '\0');
            for (char& c : label) {
                c = static_cast<char>(reader.readU8());
            }
            return label;
        }
    }

    std::string lanLabel(std::string_view text, std::size_t maxBytes) {
        if (!validLanText(text)) {
            return {};
        }
        if (text.size() > maxBytes) {
            while (maxBytes > 0 && (static_cast<unsigned char>(text[maxBytes]) & 0xc0) == 0x80) {
                --maxBytes;
            }
        }
        return std::string(text.substr(0, maxBytes));
    }

    LanDetails lanDetailsFromLobby(const LobbyState& state, std::optional<PeerId> excludedPeer) {
        LanDetails details;
        if (state.locked) {
            return details;
        }
        details.mapName = lanLabel(state.mapKey, kMaxLobbyText);
        details.speedStep = std::min(state.speedStep, kMaxLobbySpeedStep);
        for (const LobbySlotState& slot : state.slots) {
            if (slot.kind != LobbySlotKind::Human || (excludedPeer && slot.peer == *excludedPeer)) {
                continue;
            }
            if (details.players.size() == kMaxLobbySlots) {
                break;
            }
            details.players.push_back({.name = lanLabel(slot.name, kMaxLanPlayerNameBytes),
                                       .team = std::min(slot.team, kMaxLobbyTeam),
                                       .color = std::min(slot.color, kMaxLobbyColor),
                                       .host = slot.peer == state.owner,
                                       .flag = slot.flag});
        }
        return details;
    }

    std::vector<std::byte> encodeLanRequest(const LanRequest& request) {
        if (request.gamePort == 0) {
            return {};
        }
        core::BinaryWriter writer;
        writeHeader(writer, kRequestMagic, request);
        auto bytes = writer.takeBuffer();
        bytes.resize(kLanRequestBytes);
        return bytes;
    }

    std::optional<LanRequest> decodeLanRequest(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        LanRequest request;
        if (bytes.size() != kLanRequestBytes || !readHeader(reader, kRequestMagic, request) ||
            !std::ranges::all_of(bytes.subspan(kHeaderBytes), [](std::byte b) { return b == std::byte{}; })) {
            return std::nullopt;
        }
        return request;
    }

    std::vector<std::byte> encodeLanReply(const LanRequest& request, const LanDetails& details) {
        if (request.gamePort == 0 || !valid(details)) {
            return {};
        }
        core::BinaryWriter writer;
        writeHeader(writer, kReplyMagic, request);
        writeLabel(writer, details.mapName);
        writer.writeU8(details.speedStep);
        writer.writeU8(static_cast<std::uint8_t>(details.players.size()));
        for (const auto& player : details.players) {
            writeLabel(writer, player.name);
            writer.writeU8(player.team);
            writer.writeU8(player.color);
            writer.writeBool(player.host);
            writer.writeU32(player.flag);
        }
        return writer.takeBuffer();
    }

    std::optional<LanReply> decodeLanReply(std::span<const std::byte> bytes) {
        core::BinaryReader reader(bytes);
        LanReply reply;
        if (bytes.size() > kMaxLanReplyBytes || !readHeader(reader, kReplyMagic, reply.request)) {
            return std::nullopt;
        }
        auto& details = reply.details;
        details.mapName = readLabel(reader);
        details.speedStep = reader.readU8();
        const auto count = reader.readU8();
        if (count > kMaxLobbySlots) {
            return std::nullopt;
        }
        for (int i = 0; i < count; ++i) {
            details.players.push_back(
                {readLabel(reader), reader.readU8(), reader.readU8(), reader.readBool(), reader.readU32()});
        }
        if (!reader.ok() || reader.remaining() != 0 || !valid(details)) {
            return std::nullopt;
        }
        return reply;
    }
}
