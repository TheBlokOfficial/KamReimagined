#pragma once

#include <kr/content/campaign_catalog.hpp>
#include <kr/data/campaign_progress.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/platform/clock.hpp>
#include <kr/ui/widgets.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kr::menu {

    enum class CampaignMapAction : std::uint8_t { None, Start, Back };

    // The height of the briefing parchment: Remake's 70 + text + 70, never below the image's 430
    // (campaign-ui.md section 2).
    [[nodiscard]] constexpr int briefingPanelHeight(int textHeight) noexcept {
        const int wanted = 70 + textHeight + 70;
        return wanted > 430 ? wanted : 430;
    }

    // The campaign map page (campaign-ui.md section 2): the campaign image, a flag per mission, the dotted
    // path to the selected one, the briefing parchment with its close button and restore tab, Start Mission
    // and Back. There are no difficulty levels, so one flag colour and no dropdown.
    class CampaignMapPage {
    public:
        // `imageFolders` are the campaign folder names in the UI atlas's campaign image order; progress
        // files are read from `savesDir`. `unlockAll` counts every mission as unlocked.
        CampaignMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                        std::vector<std::string> imageFolders, std::filesystem::path savesDir,
                        bool unlockAll);

        // Shows `campaign` (which must outlive the page) with its highest unlocked mission selected.
        void open(ui::UiTree& tree, const content::CampaignEntry& campaign);

        [[nodiscard]] CampaignMapAction update(ui::UiTree& tree, const ui::UiUpdate& update);

        // The .map next to the selected mission's .dat; empty with nothing selected.
        [[nodiscard]] std::filesystem::path selectedMapPath() const;

    private:
        void select(ui::UiTree& tree, int mission);
        void showBriefing(ui::UiTree& tree, bool shown);

        std::vector<std::string> m_imageFolders;
        std::filesystem::path m_savesDir;
        bool m_unlockAll;
        const content::CampaignEntry* m_campaign = nullptr;
        data::CampaignProgress m_progress;
        int m_selected = -1;
        platform::Clock m_clock; // UI time: the path dots appear on it
        std::int64_t m_selectedAtNs = 0;
        ui::ControlId m_image = ui::kNoControl;
        std::vector<ui::ControlId> m_flags;
        std::vector<ui::ControlId> m_flagNumbers;
        std::vector<ui::ControlId> m_dots;
        ui::ControlId m_panel = ui::kNoControl;
        ui::ControlId m_panelImage = ui::kNoControl;
        ui::ControlId m_title = ui::kNoControl;
        ui::ControlId m_body = ui::kNoControl;
        ui::ControlId m_close = ui::kNoControl;
        ui::ControlId m_restore = ui::kNoControl;
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_start = ui::kNoControl;
    };

}
