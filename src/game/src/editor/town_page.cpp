#include "town_page.hpp"

#include <kr/data/own_texts.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace kr::game {

    namespace {

        // The sub-tabs, in Sub's order: their pictures (GUI.rxx, those of the original editor's town tabs)
        // and names.
        constexpr std::array<std::int32_t, TownPage::kSubCount> kSubSprites{391, 141};
        constexpr std::array<std::uint32_t, TownPage::kSubCount> kSubHints{data::kTextEditorTownHouses,
                                                                           data::kTextEditorTownUnits};

    }

    TownPage::TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts, std::vector<BuildHouse> houses)
        : EditorPage(tree), m_texts(texts), m_houses(std::move(houses)), m_build(tree, root()) {
        // The build page's own title line lands a little above the content, under the sub-tabs.
        m_build.place(tree, 0, -ui::kSidePageTop - 2);
        m_title = addTitle(tree, texts.text(data::kTextEditorTitleUnits));
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            m_subButtons[i] =
                tree.addButton(subTabBox(static_cast<int>(i)), tree.gui(kSubSprites[i]), root());
            tree.control(m_subButtons[i]).hint = texts.text(kSubHints[i]);
        }
    }

    void TownPage::preset(const EditorShow& show) noexcept {
        if (show.page == EditorShow::Page::Houses) {
            m_chosen = Sub::Houses;
        } else if (show.page == EditorShow::Page::Units) {
            m_chosen = Sub::Units;
        }
        if (show.house && std::ranges::find(m_houses, *show.house, &BuildHouse::type) != m_houses.end()) {
            m_tool.setHouse(*show.house);
        } else if (show.build) {
            m_tool.setMode(*show.build);
        }
    }

    void TownPage::take(const ui::BuildAction& action, platform::MouseButton button,
                        const sim::World& world) {
        const bool left = button == platform::MouseButton::Left;
        if (action.mode == ui::BuildMode::Field || action.mode == ui::BuildMode::Wine) {
            // The first click takes the tool; later ones step the growth stage it sows.
            if (m_tool.mode() != action.mode) {
                m_tool.setMode(action.mode);
                return;
            }
            const bool corn = action.mode == ui::BuildMode::Field;
            const data::FieldStages& stages = world.fieldStages();
            m_tool.stepStage(corn ? sim::FieldKind::Corn : sim::FieldKind::Wine, left ? 1 : -1,
                             corn ? stages.corn.size() : stages.wine.size());
            return;
        }
        if (!left) {
            return;
        }
        if (action.mode == ui::BuildMode::House) {
            if (action.entry >= m_houses.size()) {
                return;
            }
            const std::uint8_t type = m_houses[action.entry].type;
            if (m_tool.mode() == ui::BuildMode::House && m_tool.house() == type) {
                m_tool.setMode(ui::BuildMode::None);
            } else {
                m_tool.setHouse(type);
            }
            return;
        }
        m_tool.setMode(m_tool.mode() == action.mode ? ui::BuildMode::None : action.mode);
    }

    void TownPage::handle(const ui::UiUpdate& update, const platform::Input& input, EditorSession& session) {
        for (const ui::UiClick& click : update.clicks) {
            const auto picked = std::ranges::find(m_subButtons, click.control);
            if (picked != m_subButtons.end()) {
                if (click.button == platform::MouseButton::Left) {
                    m_chosen = static_cast<Sub>(picked - m_subButtons.begin());
                }
            } else if (const std::optional<ui::BuildAction> action = m_build.actionOf(click)) {
                take(*action, click.button, session.display.world());
            }
        }
        if (m_chosen != Sub::Houses) {
            return;
        }
        constexpr std::array<std::pair<platform::Key, ui::BuildMode>, 4> kModeKeys{
            {{platform::Key::Q, ui::BuildMode::Road},
             {platform::Key::W, ui::BuildMode::Field},
             {platform::Key::E, ui::BuildMode::Wine},
             {platform::Key::R, ui::BuildMode::Erase}}};
        for (const auto& [key, mode] : kModeKeys) {
            if (input.wasPressed(key) && !input.modifiersAtPress(key).ctrl) {
                m_tool.setMode(mode);
            }
        }
    }

    bool TownPage::escape() {
        if (m_chosen != Sub::Houses || m_tool.mode() == ui::BuildMode::None) {
            return false;
        }
        m_tool.setMode(ui::BuildMode::None);
        return true;
    }

    void TownPage::refresh(ui::UiTree& tree, const EditorSession&) {
        // Houses are headed by the chosen house's or tool's name, which the build page shows itself.
        tree.control(m_title).visible = m_chosen == Sub::Units;
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            tree.control(m_subButtons[i]).down = i == static_cast<std::size_t>(m_chosen);
        }
        if (m_chosen != Sub::Houses) {
            m_build.apply(tree, m_texts, nullptr);
            return;
        }
        m_model.mode = m_tool.mode();
        m_model.house = m_tool.house();
        m_model.fieldNumber = static_cast<std::uint8_t>(m_tool.stage(sim::FieldKind::Corn) + 1);
        m_model.wineNumber = static_cast<std::uint8_t>(m_tool.stage(sim::FieldKind::Wine) + 1);
        m_model.entries.clear();
        for (const BuildHouse& house : m_houses) {
            m_model.entries.push_back({.type = house.type,
                                       .name = m_texts.text(house.scriptId),
                                       .icon = house.icon,
                                       .available = true,
                                       .woodCost = house.woodCost,
                                       .stoneCost = house.stoneCost});
        }
        m_build.apply(tree, m_texts, &m_model);
    }

}
