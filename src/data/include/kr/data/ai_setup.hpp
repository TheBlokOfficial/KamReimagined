#pragma once

#include <kr/data/unit_types.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace kr::data {

    // One SET_AI_DEFENSE line (docs/research/kam-remake/ai-mission-settings.md): a place a group of
    // `groupType` holds. Tiles are 0-based like SET_GROUP.
    struct AiDefencePosition {
        std::uint16_t x = 0;
        std::uint16_t y = 0;
        std::uint8_t direction = 0; // 0..7, N then clockwise to NW, as the script writes it
        UnitGroupType groupType = UnitGroupType::Melee;
        std::uint16_t radius = 0;
        bool backLine = false; // type 1 (back) rather than 0 (front)

        friend bool operator==(const AiDefencePosition&, const AiDefencePosition&) = default;
    };

    // TROUP_PARAM of one group type: the defence group size and its units per row.
    struct AiTroopParams {
        std::uint16_t groupSize = 9;
        std::uint16_t unitsPerRow = 3;

        friend bool operator==(const AiTroopParams&, const AiTroopParams&) = default;
    };

    // The script's TYPE 0 and 2 are both Repeating, 1 is Once.
    enum class AiAttackType : std::uint8_t { Once, Repeating };
    inline constexpr std::size_t kAiAttackTypeCount = 2;

    // The script's TARGET 0..3, in that order.
    enum class AiAttackTarget : std::uint8_t {
        ClosestUnit,
        ClosestHouseFromGroup,
        ClosestHouseFromStart,
        Position
    };
    inline constexpr std::size_t kAiAttackTargetCount = 4;

    // One COPY_AI_ATTACK of the pending SET_AI_ATTACK record; the zero record is Remake's CLEAR_AI_ATTACK.
    // RANGE is not kept: Remake never reads it.
    struct AiAttack {
        AiAttackType type = AiAttackType::Once;
        std::uint32_t counter = 0; // COUNTER: earliest tick the attack may fire
        std::uint16_t total = 0;   // TOTAL_AMOUNT: men needed; with takeAll also the men sent
        std::array<std::uint16_t, kUnitGroupTypeCount> groupAmounts{}; // TROUP_AMOUNT, by UnitGroupType
        bool takeAll = false;                                          // TAKEALL
        AiAttackTarget target = AiAttackTarget::ClosestUnit;
        std::uint16_t x = 0; // POSITION, 0-based; used by AiAttackTarget::Position
        std::uint16_t y = 0;

        friend bool operator==(const AiAttack&, const AiAttack&) = default;
    };

    // SET_AI_ARMY_TYPE 0..3, in that order: which warriors the barracks equip.
    enum class AiArmyType : std::uint8_t { IronThenLeather, Leather, Iron, IronAndLeather };
    inline constexpr std::size_t kAiArmyTypeCount = 4;

    // The classic AI's mission settings of one hand (ADR-0030 "Mission data"); defaults are Remake's.
    struct AiSetup {
        std::uint16_t startX = 1; // SET_AI_START_POSITION, 0-based
        std::uint16_t startY = 1;
        std::array<AiTroopParams, kUnitGroupTypeCount> troops{}; // by UnitGroupType
        std::vector<AiDefencePosition> defence;                  // list order is fill priority
        std::vector<AiAttack> attacks;                           // in COPY_AI_ATTACK order
        AiArmyType armyType = AiArmyType::IronThenLeather;
        std::uint16_t equipRateIron = 500; // EQUIP_RATE_IRON: least ticks between two iron equips
        std::uint16_t equipRateLeather = 1000;
        std::int32_t maxSoldiers = -1; // MAX_SOLDIER: army size cap, -1 none (below -1 caps like 0)
        bool noBuild = false;          // SET_AI_NO_BUILD

        friend bool operator==(const AiSetup&, const AiSetup&) = default;
    };

    // Version of the saveAiSetup bytes; a save keeps it next to them (ai::Controller::setupVersion).
    // Version 2 added the attacks, version 3 the army settings after them; loadAiSetup still reads
    // versions 1 (no attacks) and 2, with the missing fields at their defaults.
    inline constexpr std::uint32_t kAiSetupVersion = 3;

    [[nodiscard]] std::vector<std::byte> saveAiSetup(const AiSetup& setup);

    // Reads versions 1 to kAiSetupVersion. Nullopt for an unknown version, short or trailing bytes, or a
    // value out of range.
    [[nodiscard]] std::optional<AiSetup> loadAiSetup(std::uint32_t version, std::span<const std::byte> bytes);

}
