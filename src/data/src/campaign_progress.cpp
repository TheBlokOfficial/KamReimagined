#include <kr/data/campaign_info.hpp>
#include <kr/data/campaign_progress.hpp>
#include <kr/data/json.hpp>

#include <charconv>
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
        if (mission < 0 || mission >= kMaxCampaignMissions || mission >= missionCount) {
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
        if (!isValidCampaignId(campaignId)) {
            return {};
        }
        return savesDir / "Campaigns" / (campaignId + ".txt");
    }

    std::optional<CampaignProgress> loadCampaignProgress(const std::filesystem::path& path) {
        std::error_code error;
        if (path.empty() || !std::filesystem::exists(path, error)) {
            return CampaignProgress{};
        }
        CampaignProgress progress;
        std::ifstream stream(path);
        std::string key;
        long long unlocked = 0;
        std::string maskText;
        if (!(stream >> key >> unlocked) || key != "unlocked" || unlocked < 0 ||
            unlocked >= kMaxCampaignMissions || !(stream >> key >> maskText) || key != "completed" ||
            maskText.empty() || maskText.size() > 20 ||
            maskText.find_first_not_of("0123456789") != std::string::npos) {
            return std::nullopt;
        }
        const auto [end, parseError] =
            std::from_chars(maskText.data(), maskText.data() + maskText.size(), progress.completedMask);
        if (parseError != std::errc{} || end != maskText.data() + maskText.size()) {
            return std::nullopt;
        }
        progress.unlocked = static_cast<int>(unlocked);
        return progress;
    }

    CampaignProgress readCampaignProgress(const std::filesystem::path& path) {
        return loadCampaignProgress(path).value_or(CampaignProgress{});
    }

    bool writeCampaignProgress(const std::filesystem::path& path, const CampaignProgress& progress) {
        // Defence in depth: the path comes from campaignProgressPath, but refuse any that climbs out.
        if (path.empty() || path.extension() != ".txt") {
            return false;
        }
        for (const std::filesystem::path& part : path) {
            if (part == "..") {
                return false;
            }
        }
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ostringstream text;
        text << "unlocked " << progress.unlocked << "\ncompleted " << progress.completedMask << "\n";
        return writeTextFileAtomic(path, text.str());
    }

}
