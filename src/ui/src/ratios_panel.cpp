#include <kr/ui/panel_kit.hpp>
#include <kr/ui/ratios_panel.hpp>

#include <algorithm>

namespace kr::ui {

    namespace {

        constexpr std::int32_t kLockedSprite = 41; // GUI.rxx: the padlock of the build menu

        render::UiSpriteId iconOf(const UiTree& tree, std::int32_t number) {
            return number > 0 ? tree.gui(number) : render::kNoUiSprite;
        }

    }

    RatiosPanel::RatiosPanel(UiTree& tree) {
        m_page = addSidePage(tree, {0, 0, kRatiosPageWidth, kRatiosPageHeight});
        for (std::size_t i = 0; i < m_tabs.size(); ++i) {
            m_tabs[i] = tree.addButton(
                {static_cast<int>(i) * kRatiosTabStep, kRatiosTabY, kRatiosTabSize, kRatiosTabSize},
                render::kNoUiSprite, m_page);
            tree.control(m_tabs[i]).visible = false;
        }
        m_headerIcon = addIcon(tree, {0, kRatiosHeaderY, kRatiosTabSize, kRatiosHeaderIconHeight}, m_page);
        m_headerTitle = tree.addLabel(
            {kRatiosHeaderTextX, kRatiosHeaderY, kRatiosHeaderTextWidth, kRatiosHeaderIconHeight}, {},
            FontId::Outline, m_page);
        for (std::size_t k = 0; k < m_rows.size(); ++k) {
            const int step = static_cast<int>(k) * kRatiosRowStep;
            m_rows[k].icon =
                addIcon(tree, {0, kRatiosRowIconY + step, kRatiosTabSize, kRatiosTabSize}, m_page);
            m_rows[k].bar =
                tree.addTrackBar({kRatiosBarX, kRatiosBarY + step, kRatiosBarWidth, kRatiosBarHeight},
                                 data::kMaxDistribution, m_page);
            tree.control(m_rows[k].icon).visible = false;
            tree.control(m_rows[k].bar).visible = false;
        }
    }

    void RatiosPanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void RatiosPanel::apply(UiTree& tree, const RatiosPanelModel* model) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        for (std::size_t i = 0; i < m_tabs.size(); ++i) {
            Control& tab = tree.control(m_tabs[i]);
            tab.visible = i < model->wares.size();
            if (tab.visible) {
                tab.sprite = iconOf(tree, model->wares[i].icon);
                tab.hint = model->wares[i].title;
                tab.down = i == model->selected;
            }
        }
        const RatiosWare* ware =
            model->selected < model->wares.size() ? &model->wares[model->selected] : nullptr;
        tree.control(m_headerIcon).visible = ware != nullptr;
        tree.control(m_headerTitle).visible = ware != nullptr;
        if (ware != nullptr) {
            tree.control(m_headerIcon).sprite = iconOf(tree, ware->icon);
            tree.control(m_headerTitle).text = ware->title;
        }
        for (std::size_t k = 0; k < m_rows.size(); ++k) {
            const bool used = ware != nullptr && k < ware->slots.size();
            tree.control(m_rows[k].icon).visible = used;
            Control& bar = tree.control(m_rows[k].bar);
            bar.visible = used;
            if (used) {
                tree.control(m_rows[k].icon).sprite =
                    iconOf(tree, ware->slots[k].locked ? kLockedSprite : ware->slots[k].icon);
                bar.text = ware->slots[k].name;
                if (tree.pressed() != m_rows[k].bar) {
                    bar.value = ware->slots[k].value;
                }
            }
        }
    }

    std::optional<std::size_t> RatiosPanel::tabOf(const UiClick& click) const {
        const auto found = std::ranges::find(m_tabs, click.control);
        return found == m_tabs.end() ? std::nullopt : std::optional<std::size_t>(found - m_tabs.begin());
    }

    std::optional<RatioChange> RatiosPanel::changeOf(const UiChange& change,
                                                     const RatiosPanelModel& model) const {
        for (std::size_t k = 0; k < m_rows.size(); ++k) {
            if (m_rows[k].bar == change.control) {
                return RatioChange{model.selected, k, change.value};
            }
        }
        return std::nullopt;
    }

}
