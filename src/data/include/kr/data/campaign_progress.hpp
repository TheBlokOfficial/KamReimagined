#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace kr::data {

    // Progress of one campaign (docs/research/kam-remake/campaign-data.md section 2). Missions are 0-based.
    // Stored as one small text file per campaign, outside the save list (see campaignProgressPath).
    struct CampaignProgress {
        int unlocked = 0;                // highest open mission; mission 0 is always open
        std::uint64_t completedMask = 0; // bit i: mission i was won (kMaxCampaignMissions is 64)

        bool operator==(const CampaignProgress&) const = default;
    };

    [[nodiscard]] bool isMissionUnlocked(const CampaignProgress& progress, int mission,
                                         bool unlockAll) noexcept;
    [[nodiscard]] bool isMissionCompleted(const CampaignProgress& progress, int mission) noexcept;

    // A win marks `mission` completed and opens the next one, never lowering `unlocked`. A loss changes
    // nothing, so there is no function for it. `missionCount` caps the unlocked index.
    void recordMissionWin(CampaignProgress& progress, int mission, int missionCount) noexcept;

    // `<savesDir>/Campaigns/<campaignId>.txt`: a different folder and extension than the .krsave list.
    [[nodiscard]] std::filesystem::path campaignProgressPath(const std::filesystem::path& savesDir,
                                                             const std::string& campaignId);

    // A missing or unreadable file gives the initial progress.
    [[nodiscard]] CampaignProgress readCampaignProgress(const std::filesystem::path& path);

    // Through a temp file and a rename, creating the folder. False when it could not be written.
    [[nodiscard]] bool writeCampaignProgress(const std::filesystem::path& path,
                                             const CampaignProgress& progress);

}
