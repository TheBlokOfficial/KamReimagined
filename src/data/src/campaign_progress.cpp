#include <kr/data/campaign_info.hpp>
#include <kr/data/campaign_progress.hpp>
#include <kr/data/json.hpp>

#include <fstream>
#include <sstream>
#include <system_error>

namespace kr::data {

    bool isMissionUnlocked(const CampaignProgress& progress, int mission, bool unlockAll) noexcept {
        return mission >= 0 && mission < kMaxCampaignMissions && (unlockAll || mission <= progress.unlocked);
    }

    bool isMissionCompleted(const CampaignProgress& progress, int mission) noexcept {
        return mission >= 0 && mission < kMaxCampaignMissions &&
               ((progress.completedMask >> mission) & 1U) != 0;
    }

    void recordMissionWin(CampaignProgress& progress, int mission, int missionCount) noexcept {
        if (mission < 0 || mission >= kMaxCampaignMissions) {
            return;
        }
        progress.completedMask |= std::uint64_t{1} << mission;
        const int next = mission + 1 < missionCount ? mission + 1 : mission;
        if (next > progress.unlocked) {
            progress.unlocked = next;
        }
    }

    std::filesystem::path campaignProgressPath(const std::filesystem::path& savesDir,
                                               const std::string& campaignId) {
        return savesDir / "Campaigns" / (campaignId + ".txt");
    }

    CampaignProgress readCampaignProgress(const std::filesystem::path& path) {
        CampaignProgress progress;
        std::ifstream stream(path);
        std::string key;
        long long unlocked = 0;
        unsigned long long mask = 0;
        if (stream >> key >> unlocked && key == "unlocked" && unlocked >= 0 &&
            unlocked < kMaxCampaignMissions && stream >> key >> mask && key == "completed") {
            progress.unlocked = static_cast<int>(unlocked);
            progress.completedMask = mask;
        }
        return progress;
    }

    bool writeCampaignProgress(const std::filesystem::path& path, const CampaignProgress& progress) {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ostringstream text;
        text << "unlocked " << progress.unlocked << "\ncompleted " << progress.completedMask << "\n";
        return writeTextFileAtomic(path, text.str());
    }

}
