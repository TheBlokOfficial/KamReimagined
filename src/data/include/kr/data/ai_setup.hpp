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

    // The classic AI's mission settings of one hand (ADR-0030 "Mission data"); defaults are Remake's.
    struct AiSetup {
        std::uint16_t startX = 1; // SET_AI_START_POSITION, 0-based
        std::uint16_t startY = 1;
        std::array<AiTroopParams, kUnitGroupTypeCount> troops{}; // by UnitGroupType
        std::vector<AiDefencePosition> defence;                  // list order is fill priority

        friend bool operator==(const AiSetup&, const AiSetup&) = default;
    };

    // Version of the saveAiSetup bytes; a save keeps it next to them (ai::Controller::setupVersion).
    inline constexpr std::uint32_t kAiSetupVersion = 1;

    [[nodiscard]] std::vector<std::byte> saveAiSetup(const AiSetup& setup);

    // Nullopt for an unknown version, short or trailing bytes, or a value out of range.
    [[nodiscard]] std::optional<AiSetup> loadAiSetup(std::uint32_t version, std::span<const std::byte> bytes);

}
