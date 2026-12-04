#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kr::data {

    // Remake's `Campaigns/<name>/info.cmp` (docs/research/kam-remake/campaign-data.md section 1).
    // Little-endian: Word length + id bytes, Byte mission count, per mission Flag (Word x, Word y), Byte node
    // count, nodes (Word x, Word y each) and a Byte briefing corner. Layout checked against the installed TSK
    // and TPR files.

    inline constexpr int kMaxCampaignMissions = 64;

    struct CampaignPoint {
        int x = 0;
        int y = 0;

        bool operator==(const CampaignPoint&) const = default;
    };

    enum class BriefingCorner : std::uint8_t { BottomRight = 0, BottomLeft = 1 };

    struct CampaignMissionInfo {
        CampaignPoint flag;               // the mission flag on the campaign map
        std::vector<CampaignPoint> nodes; // path dots leading to the flag
        BriefingCorner briefingCorner = BriefingCorner::BottomRight;
    };

    struct CampaignInfo {
        std::string id; // "TSK", "TPR"
        std::vector<CampaignMissionInfo> missions;
    };

    // Nullopt when the bytes are truncated, the count exceeds kMaxCampaignMissions, the corner is unknown or
    // bytes remain after the last mission.
    [[nodiscard]] std::optional<CampaignInfo> parseCampaignInfo(std::span<const std::byte> bytes);

    // Nullopt when the file cannot be read or parsed.
    [[nodiscard]] std::optional<CampaignInfo> readCampaignInfo(const std::filesystem::path& path);

}
