#include <kr/content/campaign_catalog.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>

#include <algorithm>
#include <cstdio>
#include <system_error>
#include <utility>

namespace kr::content {

    namespace {

        constexpr std::uint32_t kTitleId = 0;
        constexpr std::uint32_t kDescriptionId = 2;
        constexpr std::uint32_t kLegacyTitleTemplateId = 1; // "TSK %d"
        constexpr std::uint32_t kTitleTemplateId = 3;
        constexpr std::uint32_t kBriefingBaseId = 10;
        constexpr std::uint32_t kMissionNameId =
            200; // in the mission's own libx; the shipped TSK/TPR have none

        std::string textOrEmpty(const data::LocalizedTexts& texts, std::uint32_t id) {
            const std::string* text = texts.find(id);
            return text != nullptr ? *text : std::string();
        }

        // The mission folder and file stem: <ID><nn>, nn = index + 1 in two digits.
        std::string missionStem(const std::string& campaignId, int index) {
            char number[16];
            std::snprintf(number, sizeof number, "%02d", index + 1);
            return campaignId + number;
        }

        bool readCampaign(const std::filesystem::path& folder, std::span<const std::string> languageChain,
                          CampaignEntry& entry) {
            const auto info = data::readCampaignInfo(folder / "info.cmp");
            if (!info || info->missions.empty()) {
                return false;
            }
            entry.id = info->id;
            entry.folder = folder;
            const data::LocalizedTexts texts = data::loadMapTexts(folder, "text", languageChain);
            entry.title = textOrEmpty(texts, kTitleId);
            entry.description = textOrEmpty(texts, kDescriptionId);
            std::error_code error;
            for (std::size_t i = 0; i < info->missions.size(); ++i) {
                const data::CampaignMissionInfo& source = info->missions[i];
                const std::string stem = missionStem(info->id, static_cast<int>(i));
                const std::filesystem::path missionDir = folder / stem;
                CampaignMission mission;
                mission.datPath = missionDir / (stem + ".dat");
                if (!std::filesystem::is_regular_file(mission.datPath, error)) {
                    return false;
                }
                mission.flag = source.flag;
                mission.nodes = source.nodes;
                mission.briefingCorner = source.briefingCorner;
                mission.briefing = textOrEmpty(texts, kBriefingBaseId + static_cast<std::uint32_t>(i));
                mission.name =
                    textOrEmpty(data::loadMapTexts(missionDir, stem, languageChain), kMissionNameId);
                if (mission.name.empty()) {
                    // The shipped campaigns name a mission by the campaign's template ("TSK %d").
                    std::string pattern = textOrEmpty(texts, kTitleTemplateId);
                    if (pattern.empty()) {
                        pattern = textOrEmpty(texts, kLegacyTitleTemplateId);
                    }
                    const std::size_t at = pattern.find("%d");
                    if (at != std::string::npos) {
                        pattern.replace(at, 2, std::to_string(i + 1));
                    }
                    mission.name = std::move(pattern);
                }
                std::ranges::replace(mission.name, '|', ' ');
                for (const std::string& code : languageChain) {
                    const std::filesystem::path audio = missionDir / (stem + "." + code + ".mp3");
                    if (std::filesystem::is_regular_file(audio, error)) {
                        mission.briefingAudio = audio;
                        break;
                    }
                }
                entry.missions.push_back(std::move(mission));
            }
            return true;
        }

    }

    CampaignCatalog CampaignCatalog::scan(const std::filesystem::path& campaignsDir,
                                          std::span<const std::string> languageChain, core::Logger& log) {
        CampaignCatalog catalog;
        std::error_code error;
        std::filesystem::directory_iterator it(campaignsDir, error);
        if (error) {
            return catalog;
        }
        for (const std::filesystem::directory_iterator end; it != end; it.increment(error)) {
            if (error) {
                break;
            }
            std::error_code entryError;
            if (!it->is_directory(entryError)) {
                continue;
            }
            CampaignEntry entry;
            if (readCampaign(it->path(), languageChain, entry)) {
                catalog.m_campaigns.push_back(std::move(entry));
            }
        }
        std::ranges::sort(catalog.m_campaigns, {},
                          [](const CampaignEntry& e) { return e.folder.filename(); });
        // One id is one progress file and one save lookup, so a later folder reusing an id is dropped.
        std::vector<CampaignEntry> unique;
        for (CampaignEntry& entry : catalog.m_campaigns) {
            const bool taken = std::ranges::any_of(
                unique, [&entry](const CampaignEntry& other) { return other.id == entry.id; });
            if (taken) {
                log.log(core::LogLevel::Warning,
                        "campaign {}: id {} already used by an earlier folder, skipped",
                        entry.folder.filename().string(), entry.id);
                continue;
            }
            unique.push_back(std::move(entry));
        }
        catalog.m_campaigns = std::move(unique);
        return catalog;
    }

}
