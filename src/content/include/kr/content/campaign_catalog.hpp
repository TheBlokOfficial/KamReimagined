#pragma once

#include <kr/core/logger.hpp>
#include <kr/data/campaign_info.hpp>

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace kr::content {

    struct CampaignMission {
        std::string name;     // the mission libx text 200, empty when missing
        std::string briefing; // campaign libx text 10 + index
        data::CampaignPoint flag;
        std::vector<data::CampaignPoint> nodes;
        data::BriefingCorner briefingCorner = data::BriefingCorner::BottomRight;
        std::filesystem::path
            briefingAudio;             // first <ID><nn>.<code>.mp3 along the language chain; empty if none
        std::filesystem::path datPath; // <dir>/<ID><nn>/<ID><nn>.dat
    };

    struct CampaignEntry {
        std::string id;          // "TSK"
        std::string title;       // campaign libx text 0
        std::string description; // campaign libx text 2
        std::filesystem::path folder;
        std::vector<CampaignMission> missions;
    };

    // The campaigns in a Campaigns directory: one folder per campaign with a readable info.cmp whose mission
    // folders hold their .dat. Others are skipped; a missing directory gives an empty catalogue. Sorted by
    // folder name. `languageChain` is the language codes in lookup order, as for MapCatalog; a text comes
    // from the first text.<code>.libx (campaign) or <ID><nn>.<code>.libx (mission) that has it. A folder
    // whose id an earlier folder already uses is skipped with a warning on `log`.
    class CampaignCatalog {
    public:
        [[nodiscard]] static CampaignCatalog scan(const std::filesystem::path& campaignsDir,
                                                  std::span<const std::string> languageChain,
                                                  core::Logger& log);

        [[nodiscard]] const std::vector<CampaignEntry>& campaigns() const noexcept { return m_campaigns; }

    private:
        std::vector<CampaignEntry> m_campaigns;
    };

}
