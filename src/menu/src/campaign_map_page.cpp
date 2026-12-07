#include <kr/data/campaign_info.hpp>
#include <kr/menu/campaign_map_page.hpp>
#include <kr/ui/text_layout.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        constexpr int kWidth = 1024;
        constexpr int kHeight = 768;
        constexpr int kPanelWidth = 360;
        constexpr int kBodyWidth = 323;
        constexpr int kStartText = 286;
        constexpr int kBackText = 232;
        constexpr std::int64_t kDotPeriodNs = 5 * 100'000'000; // 5 menu ticks of 100 ms
        constexpr float kSelectedLift = 0.4F;
        constexpr std::uint32_t kFlagNumberColor = 0xFFD0D0D0U; // icLightGray2

    }

    CampaignMapPage::CampaignMapPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                     std::vector<std::string> imageFolders, std::filesystem::path savesDir,
                                     bool unlockAll)
        : m_imageFolders(std::move(imageFolders)), m_savesDir(std::move(savesDir)), m_unlockAll(unlockAll) {
        // Both opposite anchors stretch the image over the whole page, as Remake stretches it over the
        // window.
        m_image = tree.addImage({0, 0, kWidth, kHeight}, render::kNoUiSprite, page);
        tree.control(m_image).anchors = {true, true, true, true};
        for (int i = 0; i < data::kMaxCampaignMissions; ++i) {
            m_flags.push_back(tree.addImage({}, render::kNoUiSprite, page));
            m_flagNumbers.push_back(tree.addLabel({}, "", ui::FontId::Mini, page, ui::TextAlign::Center));
            tree.control(m_flagNumbers.back()).textColor = kFlagNumberColor;
        }
        m_panel = tree.addPanel({0, 0, kPanelWidth, 430}, page);
        m_panelImage = tree.addImage({0, 0, kPanelWidth, 430}, tree.gui(410), m_panel);
        tree.control(m_panelImage).anchors = {true, true, true, true};
        m_title = tree.addLabel({20, 46, 325, 20}, "", ui::FontId::Outline, m_panel, ui::TextAlign::Center);
        m_body = tree.addLabel({20, 70, kBodyWidth, 290}, "", ui::FontId::Antiqua, m_panel);
        tree.control(m_body).wrap = true;
        m_close = tree.addImage({300, 10, 32, 32}, tree.gui(52), m_panel);
        tree.control(m_close).interactive = true;
        const ui::SpriteSize tab = tree.assets().spriteSize(tree.guiMain(491));
        // Remake's box: (W - 50, H - 103), clear of the Start button below it.
        m_restore =
            tree.addImage({kWidth - 50, kHeight - 103, tab.width, tab.height}, tree.guiMain(491), page);
        tree.control(m_restore).interactive = true;
        m_back = tree.addMenuButton({20, kHeight - 50, 220, 30}, texts.text(kBackText), page);
        m_start = tree.addMenuButton({kWidth - 240, kHeight - 50, 220, 30}, texts.text(kStartText), page);
    }

    void CampaignMapPage::open(ui::UiTree& tree, const content::CampaignEntry& campaign) {
        m_campaign = &campaign;
        m_progress = data::readCampaignProgress(data::campaignProgressPath(m_savesDir, campaign.id));
        const auto found =
            std::find(m_imageFolders.begin(), m_imageFolders.end(), campaign.folder.filename().string());
        ui::Control& image = tree.control(m_image);
        image.visible = found != m_imageFolders.end();
        if (image.visible) {
            image.sprite = tree.campaignImage(static_cast<std::size_t>(found - m_imageFolders.begin()));
        }
        const ui::SpriteSize flag = tree.assets().spriteSize(tree.guiMain(11));
        int newest = 0;
        for (std::size_t i = 0; i < m_flags.size(); ++i) {
            const bool exists = i < campaign.missions.size();
            const bool unlocked =
                exists && data::isMissionUnlocked(m_progress, static_cast<int>(i), m_unlockAll);
            if (unlocked) {
                newest = static_cast<int>(i);
            }
            ui::Control& icon = tree.control(m_flags[i]);
            ui::Control& number = tree.control(m_flagNumbers[i]);
            icon.visible = number.visible = exists;
            if (!exists) {
                continue;
            }
            const data::CampaignPoint at = campaign.missions[i].flag;
            // The flag's pivot is its bottom middle; the number sits at (10, 7) from its corner.
            const int left = at.x - flag.width / 2;
            const int top = at.y - flag.height;
            icon.box = {left, top, flag.width, flag.height};
            icon.sprite = tree.guiMain(unlocked ? 11 : 10);
            icon.interactive = unlocked;
            number.visible = unlocked;
            number.box = {left, top + 7, 20, 10};
            number.text = std::to_string(i + 1);
        }
        showBriefing(tree, true);
        select(tree, newest);
    }

    void CampaignMapPage::showBriefing(ui::UiTree& tree, bool shown) {
        tree.control(m_panel).visible = shown;
        tree.control(m_restore).visible = !shown;
    }

    void CampaignMapPage::select(ui::UiTree& tree, int mission) {
        if (m_campaign == nullptr || mission < 0 ||
            static_cast<std::size_t>(mission) >= m_campaign->missions.size()) {
            return;
        }
        m_selected = mission;
        m_audioRequest = m_campaign->missions[static_cast<std::size_t>(mission)].briefingAudio;
        m_selectedAtNs = m_clock.nowNs();
        const content::CampaignMission& info = m_campaign->missions[static_cast<std::size_t>(mission)];
        for (std::size_t i = 0; i < m_campaign->missions.size(); ++i) {
            tree.control(m_flags[i]).lightness = static_cast<int>(i) == mission ? kSelectedLift : 0.0F;
        }
        // Dots: positioned now, shown one by one by update().
        const ui::SpriteSize dot = tree.assets().spriteSize(tree.guiMain(16));
        while (m_dots.size() < info.nodes.size()) {
            m_dots.push_back(tree.addImage({}, tree.guiMain(16), tree.control(m_image).parent));
        }
        for (std::size_t i = 0; i < m_dots.size(); ++i) {
            ui::Control& c = tree.control(m_dots[i]);
            c.visible = false;
            if (i < info.nodes.size()) {
                c.box = {info.nodes[i].x - dot.width / 2, info.nodes[i].y - dot.height / 2, dot.width,
                         dot.height};
            }
        }
        // The parchment: title, wrapped briefing, and a height that grows with the text.
        tree.control(m_title).text = std::to_string(mission + 1) + ". " + info.name;
        ui::Control& body = tree.control(m_body);
        body.text = info.briefing;
        const ui::UiFont& font = tree.assets().fonts[static_cast<std::size_t>(ui::FontId::Antiqua)];
        const int textHeight = font.font != nullptr ? ui::layoutText(*font.font, font.atlasSet, info.briefing,
                                                                     {.boxWidth = kBodyWidth, .wrap = true})
                                                          .height
                                                    : 290;
        const int height = briefingPanelHeight(textHeight);
        body.box.height = std::max(textHeight, 1);
        tree.control(m_panelImage).box.height = height;
        const bool left = info.briefingCorner == data::BriefingCorner::BottomLeft;
        tree.control(m_panel).box = {left ? 0 : kWidth - kPanelWidth, kHeight - height, kPanelWidth, height};
    }

    CampaignMapAction CampaignMapPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_start && m_selected >= 0) {
                return CampaignMapAction::Start;
            }
            if (click.control == m_back) {
                return CampaignMapAction::Back;
            }
            if (click.control == m_close) {
                showBriefing(tree, false);
            } else if (click.control == m_restore) {
                showBriefing(tree, true);
            } else {
                for (std::size_t i = 0; m_campaign != nullptr && i < m_campaign->missions.size(); ++i) {
                    if (click.control == m_flags[i] && tree.control(m_flags[i]).interactive &&
                        static_cast<int>(i) != m_selected) {
                        select(tree, static_cast<int>(i));
                    }
                }
            }
        }
        if (m_campaign != nullptr && m_selected >= 0) {
            const std::size_t nodes = m_campaign->missions[static_cast<std::size_t>(m_selected)].nodes.size();
            const std::int64_t shown = (m_clock.nowNs() - m_selectedAtNs) / kDotPeriodNs;
            for (std::size_t i = 0; i < nodes; ++i) {
                tree.control(m_dots[i]).visible = static_cast<std::int64_t>(i) < shown;
            }
        }
        return CampaignMapAction::None;
    }

    bool CampaignMapPage::recordWin(const content::CampaignEntry& campaign, int mission) const {
        const std::filesystem::path path = data::campaignProgressPath(m_savesDir, campaign.id);
        std::optional<data::CampaignProgress> loaded = data::loadCampaignProgress(path);
        if (!loaded) {
            // A malformed file is kept as .bad instead of being silently overwritten.
            std::error_code error;
            std::filesystem::rename(path, std::filesystem::path(path).concat(".bad"), error);
            loaded = data::CampaignProgress{};
        }
        data::CampaignProgress progress = *loaded;
        data::recordMissionWin(progress, mission, static_cast<int>(campaign.missions.size()));
        return data::writeCampaignProgress(path, progress);
    }

    std::filesystem::path CampaignMapPage::selectedMapPath() const {
        if (m_campaign == nullptr || m_selected < 0) {
            return {};
        }
        std::filesystem::path path = m_campaign->missions[static_cast<std::size_t>(m_selected)].datPath;
        return path.replace_extension(".map");
    }

}
