#include <kr/menu/main_page.hpp>
#include <kr/menu/single_player_page.hpp>

#include <array>

namespace kr::menu {

    namespace {

        struct ButtonSpec {
            std::uint32_t text; // TX id
            int y;              // in the button column
            bool enabled;
        };

        // Town Tutorial, Battle Tutorial, Campaigns, Play Single Map, Load Saved Game, Back.
        constexpr std::array<ButtonSpec, 6> kButtons{{{282, 0, false},
                                                      {283, 40, false},
                                                      {227, 100, true},
                                                      {230, 160, true},
                                                      {233, 200, true},
                                                      {232, 290, true}}};
        constexpr int kButtonX = 337;
        constexpr int kButtonTop = 340;
        constexpr int kButtonWidth = 350;
        constexpr int kButtonHeight = 30;

    }

    SinglePlayerPage::SinglePlayerPage(ui::UiTree& tree, ui::ControlId page,
                                       const data::LocalizedTexts& texts, const data::AreaAccess& access) {
        addPageDecor(tree, page, texts);
        for (const ButtonSpec& spec : kButtons) {
            const ui::ControlId button = tree.addMenuButton(
                {kButtonX, kButtonTop + spec.y, kButtonWidth, kButtonHeight}, texts.text(spec.text), page);
            bool enabled = spec.enabled;
            if (spec.text == 227) {
                enabled = enabled && access.campaigns;
            } else if (spec.text == 230) {
                enabled = enabled && access.singleMissions;
            } else if (spec.text == 233) {
                enabled = enabled && access.loadGame;
            }
            tree.control(button).enabled = enabled;
            if (spec.text == 227) {
                m_campaigns = button;
            } else if (spec.text == 230) {
                m_play = button;
            } else if (spec.text == 233) {
                m_load = button;
            } else if (spec.text == 232) {
                m_back = button;
            }
        }
    }

    SinglePlayerAction SinglePlayerPage::update(const ui::UiUpdate& update) const {
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_campaigns) {
                return SinglePlayerAction::Campaigns;
            }
            if (click.control == m_play) {
                return SinglePlayerAction::PlaySingleMap;
            }
            if (click.control == m_load) {
                return SinglePlayerAction::LoadSave;
            }
            if (click.control == m_back) {
                return SinglePlayerAction::Back;
            }
        }
        return SinglePlayerAction::None;
    }

}
