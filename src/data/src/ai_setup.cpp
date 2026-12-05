#include <kr/core/binary_stream.hpp>
#include <kr/data/ai_setup.hpp>

namespace kr::data {

    namespace {

        constexpr std::size_t kPositionBytes = 9;
        constexpr std::uint8_t kDirectionCount = 8;

    }

    std::vector<std::byte> saveAiSetup(const AiSetup& setup) {
        core::BinaryWriter writer;
        writer.writeU16(setup.startX);
        writer.writeU16(setup.startY);
        for (const AiTroopParams& troop : setup.troops) {
            writer.writeU16(troop.groupSize);
            writer.writeU16(troop.unitsPerRow);
        }
        writer.writeU32(static_cast<std::uint32_t>(setup.defence.size()));
        for (const AiDefencePosition& position : setup.defence) {
            writer.writeU16(position.x);
            writer.writeU16(position.y);
            writer.writeU8(position.direction);
            writer.writeU8(static_cast<std::uint8_t>(position.groupType));
            writer.writeU16(position.radius);
            writer.writeBool(position.backLine);
        }
        return writer.takeBuffer();
    }

    std::optional<AiSetup> loadAiSetup(std::uint32_t version, std::span<const std::byte> bytes) {
        if (version != kAiSetupVersion) {
            return std::nullopt;
        }
        core::BinaryReader reader(bytes);
        AiSetup setup;
        setup.startX = reader.readU16();
        setup.startY = reader.readU16();
        for (AiTroopParams& troop : setup.troops) {
            troop.groupSize = reader.readU16();
            troop.unitsPerRow = reader.readU16();
        }
        const std::uint32_t count = reader.readU32();
        if (!reader.ok() || count > reader.remaining() / kPositionBytes) {
            return std::nullopt;
        }
        setup.defence.resize(count);
        for (AiDefencePosition& position : setup.defence) {
            position.x = reader.readU16();
            position.y = reader.readU16();
            position.direction = reader.readU8();
            const std::uint8_t groupType = reader.readU8();
            position.groupType = static_cast<UnitGroupType>(groupType);
            position.radius = reader.readU16();
            position.backLine = reader.readBool();
            if (position.direction >= kDirectionCount || groupType >= kUnitGroupTypeCount) {
                return std::nullopt;
            }
        }
        if (!reader.ok() || reader.remaining() != 0) {
            return std::nullopt;
        }
        return setup;
    }

}
