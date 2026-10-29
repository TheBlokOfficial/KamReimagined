#include <kr/ui/house_panel.hpp>

#include <string>

namespace kr::ui {

    namespace {

        // Relative to the page (combat-ui-hp-owner.md 2-3); the flag sits at (0,17) in a house page.
        constexpr int kPageWidth = 180;
        constexpr Box kPageBox{0, 0, kPageWidth, 70};
        constexpr Box kNameBox{0, 0, kPageWidth, 17};
        constexpr Box kFlagBox{0, 17, 20, 13};
        constexpr Box kHealthBarBox{120, 50, 55, 15};

        constexpr std::uint32_t kPlayerFlagHintText = 1113; // TX_PLAYER_FLAG_HINT, "Owner: %s"

        std::string withName(std::string text, const std::string& name) {
            const std::size_t at = text.find("%s");
            if (at != std::string::npos) {
                text.replace(at, 2, name);
            }
            return text;
        }

    }

    HousePanel::HousePanel(UiTree& tree) {
        m_page = tree.addPanel(kPageBox);
        tree.control(m_page).visible = false;
        m_flag = tree.addImage(kFlagBox, render::kNoUiSprite, m_page);
        tree.control(m_flag).interactive = true; // the hint needs the pointer
        m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page);
        tree.control(m_name).align = TextAlign::Center;
        m_bar = tree.addPercentBar(kHealthBarBox, m_page);
    }

    void HousePanel::place(UiTree& tree, int x, int y) const {
        Box& box = tree.control(m_page).box;
        box.x = x;
        box.y = y;
    }

    void HousePanel::apply(UiTree& tree, const data::LocalizedTexts& texts, const HousePanelModel* model,
                           int flagFrame) const {
        tree.control(m_page).visible = model != nullptr;
        if (model == nullptr) {
            return;
        }
        Control& flag = tree.control(m_flag);
        flag.sprite = tree.assets().atlas.flag(flagFrame);
        flag.teamColor = model->teamColor;
        flag.hint = withName(texts.text(kPlayerFlagHintText), model->ownerName);
        tree.control(m_name).text = model->name;
        Control& bar = tree.control(m_bar);
        bar.percent = model->health;
        bar.text = model->healthCaption;
    }

}
