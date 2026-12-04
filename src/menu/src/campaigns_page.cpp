#include <kr/data/campaign_progress.hpp>
#include <kr/menu/campaigns_page.hpp>

#include <algorithm>
#include <utility>

namespace kr::menu {

    namespace {

        // Remake's content panel at (80, 60); the positions below are its own, shifted by that offset.
        constexpr int kOriginX = 80;
        constexpr int kOriginY = 60;
        constexpr int kPanelWidth = 864;
        constexpr int kListWidth = 505;
        constexpr int kListHeight = 540;
        constexpr int kPreviewX = 519;
        constexpr int kPreviewWidth = 345;
        constexpr int kHeaderText = 228; // "Campaigns"
        constexpr int kTitleText = 325;
        constexpr int kMissionsText = 326;
        constexpr int kUnlockedText = 327;
        constexpr int kHintText = 795;
        constexpr int kStartText = 229;
        constexpr int kBackText = 232;
        constexpr int kRowHeight = 20;
        constexpr int kHeaderHeight = 24; // TKMListHeader
        constexpr int kMemoPadX = 4;      // TKMMemo text offset
        constexpr int kMemoPadY = 3;

    }

    CampaignsPage::CampaignsPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts,
                                 content::CampaignCatalog catalog, std::vector<std::string> imageFolders,
                                 std::filesystem::path savesDir, bool unlockAll,
                                 const data::MenuMemory& memory)
        : m_catalog(std::move(catalog)), m_imageFolders(std::move(imageFolders)),
          m_savesDir(std::move(savesDir)), m_unlockAll(unlockAll), m_lastCampaign(memory.lastCampaign) {
        tree.addLabel({kOriginX, kOriginY, kPanelWidth, 20}, texts.text(kHeaderText), ui::FontId::Outline,
                      page, ui::TextAlign::Center);
        m_list = tree.addColumnList({kOriginX, kOriginY + 30, kListWidth, kListHeight}, page);
        tree.control(m_list).font = ui::FontId::Grey;
        ui::ColumnListState& list = tree.columnList(m_list);
        list.rowHeight = kRowHeight;
        list.headerHeight = kHeaderHeight;
        list.columns = {{0, texts.text(kTitleText), render::kNoUiSprite, ui::TextAlign::Left},
                        {305, texts.text(kMissionsText), render::kNoUiSprite, ui::TextAlign::Left},
                        {405, texts.text(kUnlockedText), render::kNoUiSprite, ui::TextAlign::Left}};
        tree.addBevel({kOriginX + kPreviewX, kOriginY + 30, kPreviewWidth, 260}, page);
        m_image =
            tree.addImage({kOriginX + kPreviewX + 4, kOriginY + 34, 337, 252}, render::kNoUiSprite, page);
        // Both opposite anchors stretch the image over the box.
        tree.control(m_image).anchors = {true, true, true, true};
        tree.control(m_image).visible = false;
        // Stands in for Remake's memo (bevel edge 1, back 0.5): a wrapped label inside the bevel, which does
        // not scroll, as no scrollable text widget exists yet.
        const ui::ControlId memo =
            tree.addBevel({kOriginX + kPreviewX, kOriginY + 294, kPreviewWidth, 276}, page);
        tree.control(memo).edgeAlpha = 1.0F;
        tree.control(memo).backAlpha = 0.5F;
        m_description = tree.addLabel({kOriginX + kPreviewX + kMemoPadX, kOriginY + 294 + kMemoPadY,
                                       kPreviewWidth - 2 * kMemoPadX, 276 - kMemoPadY},
                                      "", ui::FontId::Game, page);
        tree.control(m_description).wrap = true;
        const ui::ControlId hint =
            tree.addLabel({kOriginX, kOriginY + 585, kPanelWidth, 40}, texts.text(kHintText),
                          ui::FontId::Grey, page, ui::TextAlign::Center);
        tree.control(hint).wrap = true;
        m_back = tree.addMenuButton({kOriginX + 40, kOriginY + 620, 300, 30}, texts.text(kBackText), page);
        m_start = tree.addMenuButton({kOriginX + 524, kOriginY + 620, 300, 30}, texts.text(kStartText), page);
        open(tree);
    }

    void CampaignsPage::open(ui::UiTree& tree) {
        ui::ColumnListState& list = tree.columnList(m_list);
        list.clear();
        const std::vector<content::CampaignEntry>& campaigns = m_catalog.campaigns();
        int selected = ui::kNoListKey;
        for (std::size_t i = 0; i < campaigns.size(); ++i) {
            const content::CampaignEntry& entry = campaigns[i];
            const data::CampaignProgress progress =
                data::readCampaignProgress(data::campaignProgressPath(m_savesDir, entry.id));
            const int missions = static_cast<int>(entry.missions.size());
            int unlocked = 0;
            for (int m = 0; m < missions; ++m) {
                unlocked += data::isMissionUnlocked(progress, m, m_unlockAll) ? 1 : 0;
            }
            list.addRow(static_cast<int>(i),
                        {entry.title, std::to_string(missions), std::to_string(unlocked)});
            if (!m_lastCampaign.empty() && entry.folder.filename().string() == m_lastCampaign) {
                selected = static_cast<int>(i);
            }
        }
        list.topRow = 0;
        select(tree, selected);
        list.setSelectedKey(selected);
        if (list.selectedRow() >= 0) {
            list.scrollIntoView(list.selectedRow(), tree.control(m_list).box.height);
        }
    }

    void CampaignsPage::select(ui::UiTree& tree, int key) {
        m_selected = key;
        tree.control(m_start).enabled = key != ui::kNoListKey;
        const content::CampaignEntry* entry = selected();
        tree.control(m_description).text = entry != nullptr ? entry->description : std::string{};
        ui::Control& image = tree.control(m_image);
        image.visible = false;
        if (entry == nullptr) {
            return;
        }
        m_lastCampaign = entry->folder.filename().string();
        const auto found = std::find(m_imageFolders.begin(), m_imageFolders.end(), m_lastCampaign);
        if (found != m_imageFolders.end()) {
            image.sprite = tree.campaignImage(static_cast<std::size_t>(found - m_imageFolders.begin()));
            image.visible = true;
        }
    }

    const content::CampaignEntry* CampaignsPage::selected() const noexcept {
        const auto& campaigns = m_catalog.campaigns();
        return m_selected >= 0 && static_cast<std::size_t>(m_selected) < campaigns.size()
                   ? &campaigns[static_cast<std::size_t>(m_selected)]
                   : nullptr;
    }

    const content::CampaignEntry* CampaignsPage::find(const std::string& id) const noexcept {
        const auto& campaigns = m_catalog.campaigns();
        const auto found = std::find_if(campaigns.begin(), campaigns.end(),
                                        [&](const content::CampaignEntry& entry) { return entry.id == id; });
        return found != campaigns.end() ? &*found : nullptr;
    }

    CampaignsAction CampaignsPage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
        for (const ui::UiListSelect& change : update.selections) {
            if (change.control == m_list) {
                select(tree, change.key);
            }
        }
        // A double-click or Enter on a row starts the campaign.
        for (const ui::UiListActivate& activate : update.activations) {
            if (activate.control == m_list && tree.control(m_start).enabled) {
                return CampaignsAction::Start;
            }
        }
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_start) {
                return CampaignsAction::Start;
            }
            if (click.control == m_back) {
                return CampaignsAction::Back;
            }
        }
        return CampaignsAction::None;
    }

}
