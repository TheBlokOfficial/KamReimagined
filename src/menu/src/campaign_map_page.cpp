#include <kr/menu/campaign_map_page.hpp>

#include <utility>

namespace kr::menu {

    CampaignMapPage::CampaignMapPage(ui::UiTree& tree, ui::ControlId page,
                                     const data::LocalizedTexts& texts) {
        m_title = tree.addLabel({80, 60, 864, 20}, "", ui::FontId::Outline, page, ui::TextAlign::Center);
        m_back = tree.addMenuButton({120, 680, 300, 30}, texts.text(232), page);
    }

    void CampaignMapPage::open(ui::UiTree& tree, std::string title) {
        tree.control(m_title).text = std::move(title);
    }

    CampaignMapAction CampaignMapPage::update(const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button == platform::MouseButton::Left && click.control == m_back) {
                return CampaignMapAction::Back;
            }
        }
        return CampaignMapAction::None;
    }

}
