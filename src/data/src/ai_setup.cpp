#include <kr/core/binary_stream.hpp>
#include <kr/data/ai_setup.hpp>

namespace kr::data {

    namespace {

        constexpr std::size_t kPositionBytes = 9;
        constexpr std::size_t kAttackBytes = 21;
        constexpr std::uint8_t kDirectionCount = 8;
        constexpr std::uint32_t kFirstAttackVersion = 2;
        constexpr std::uint32_t kFirstArmyVersion = 3;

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
        writer.writeU32(static_cast<std::uint32_t>(setup.attacks.size()));
        for (const AiAttack& attack : setup.attacks) {
            writer.writeU8(static_cast<std::uint8_t>(attack.type));
            writer.writeU32(attack.counter);
            writer.writeU16(attack.total);
            for (const std::uint16_t amount : attack.groupAmounts) {
                writer.writeU16(amount);
            }
            writer.writeBool(attack.takeAll);
            writer.writeU8(static_cast<std::uint8_t>(attack.target));
            writer.writeU16(attack.x);
            writer.writeU16(attack.y);
        }
        writer.writeU8(static_cast<std::uint8_t>(setup.armyType));
        writer.writeU16(setup.equipRateIron);
        writer.writeU16(setup.equipRateLeather);
        writer.writeI32(setup.maxSoldiers);
        writer.writeBool(setup.noBuild);
        return writer.takeBuffer();
    }

    std::optional<AiSetup> loadAiSetup(std::uint32_t version, std::span<const std::byte> bytes) {
        if (version < 1 || version > kAiSetupVersion) {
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
        if (version >= kFirstAttackVersion) {
            const std::uint32_t attackCount = reader.readU32();
            if (!reader.ok() || attackCount > reader.remaining() / kAttackBytes) {
                return std::nullopt;
            }
            setup.attacks.resize(attackCount);
            for (AiAttack& attack : setup.attacks) {
                const std::uint8_t type = reader.readU8();
                attack.type = static_cast<AiAttackType>(type);
                attack.counter = reader.readU32();
                attack.total = reader.readU16();
                for (std::uint16_t& amount : attack.groupAmounts) {
                    amount = reader.readU16();
                }
                attack.takeAll = reader.readBool();
                const std::uint8_t target = reader.readU8();
                attack.target = static_cast<AiAttackTarget>(target);
                attack.x = reader.readU16();
                attack.y = reader.readU16();
                if (type >= kAiAttackTypeCount || target >= kAiAttackTargetCount) {
                    return std::nullopt;
                }
            }
        }
        if (version >= kFirstArmyVersion) {
            const std::uint8_t armyType = reader.readU8();
            setup.armyType = static_cast<AiArmyType>(armyType);
            setup.equipRateIron = reader.readU16();
            setup.equipRateLeather = reader.readU16();
            setup.maxSoldiers = reader.readI32();
            setup.noBuild = reader.readBool();
            if (armyType >= kAiArmyTypeCount) {
                return std::nullopt;
            }
        }
        if (!reader.ok() || reader.remaining() != 0) {
            return std::nullopt;
        }
        return setup;
    }

}
