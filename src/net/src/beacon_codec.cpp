#include <kr/core/binary_stream.hpp>
#include <kr/net/beacon_codec.hpp>
#include <kr/net/message.hpp>

#include <string_view>

namespace kr::net {
    namespace {
        constexpr std::uint32_t kMagic = 0x4342524b; // KRBC in little endian
        constexpr std::uint8_t kBeaconVersion = 1;

        bool validName(std::string_view text) {
            if (text.size() > kMaxBeaconNameBytes) {
                return false;
            }
            for (std::size_t i = 0; i < text.size();) {
                const auto lead = static_cast<unsigned char>(text[i++]);
                if (lead < 0x20 || lead == 0x7f) {
                    return false;
                }
                if (lead < 0x80) {
                    continue;
                }
                if (lead < 0xc2 || lead > 0xf4) {
                    return false;
                }
                const int count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
                for (int j = 0; j < count; ++j) {
                    if (i == text.size()) {
                        return false;
                    }
                    const auto byte = static_cast<unsigned char>(text[i++]);
                    if ((byte & 0xc0) != 0x80) {
                        return false;
                    }
                    // First continuation excludes C1 controls, overlong forms, surrogates and values above
                    // U+10FFFF.
                    if (j == 0 && ((lead == 0xc2 && byte < 0xa0) || (lead == 0xe0 && byte < 0xa0) ||
                                   (lead == 0xed && byte >= 0xa0) || (lead == 0xf0 && byte < 0x90) ||
                                   (lead == 0xf4 && byte >= 0x90))) {
                        return false;
                    }
                }
            }
            return true;
        }

        bool valid(const BeaconSnapshot& s) {
            return s.gamePort != 0 && s.state <= BeaconState::Game && s.maxPlayers != 0 &&
                   s.maxPlayers <= kMaxLobbySlots && s.players <= s.maxPlayers && validName(s.name);
        }
    }

    std::vector<std::byte> encodeBeacon(std::uint32_t instanceId, const BeaconSnapshot& snapshot) {
        if (!valid(snapshot)) {
            return {};
        }
        core::BinaryWriter writer;
        writer.writeU32(kMagic);
        writer.writeU8(kBeaconVersion);
        writer.writeU8(kProtocolVersion);
        writer.writeU32(instanceId);
        writer.writeU16(snapshot.gamePort);
        writer.writeU8(static_cast<std::uint8_t>(snapshot.state));
        writer.writeU8(snapshot.players);
        writer.writeU8(snapshot.maxPlayers);
        writer.writeBool(snapshot.locked);
        writer.writeU8(static_cast<std::uint8_t>(snapshot.name.size()));
        for (const char c : snapshot.name) {
            writer.writeU8(static_cast<std::uint8_t>(c));
        }
        return writer.takeBuffer();
    }

    std::optional<BeaconPacket> decodeBeacon(std::span<const std::byte> bytes) {
        if (bytes.size() > kMaxBeaconBytes) {
            return std::nullopt;
        }
        core::BinaryReader reader(bytes);
        if (reader.readU32() != kMagic || reader.readU8() != kBeaconVersion) {
            return std::nullopt;
        }
        BeaconPacket packet;
        packet.protocolVersion = reader.readU8();
        packet.instanceId = reader.readU32();
        auto& snapshot = packet.snapshot;
        snapshot.gamePort = reader.readU16();
        snapshot.state = static_cast<BeaconState>(reader.readU8());
        snapshot.players = reader.readU8();
        snapshot.maxPlayers = reader.readU8();
        snapshot.locked = reader.readBool();
        const auto length = reader.readU8();
        if (!reader.ok() || length != reader.remaining()) {
            return std::nullopt;
        }
        snapshot.name.assign(reinterpret_cast<const char*>(bytes.data() + bytes.size() - length), length);
        if (!valid(snapshot)) {
            return std::nullopt;
        }
        return packet;
    }
}
