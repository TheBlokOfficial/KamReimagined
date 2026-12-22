#include "town_page.hpp"

#include "picture_field.hpp"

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

        // Both sub-tabs have their title line here, so it does not move when they are switched.
        constexpr int kTitleTop = -2;
        // The Units body: flat fields five to a row, under captions that head all groups but the first, and
        // the numbers below. Its rows are packed for all of it to fit under the title in the lowest window.
        constexpr int kBodyTop = kTitleTop + ui::kSidePageTitleHeight + ui::kSidePageGap;
        constexpr int kFieldWidth = 32;
        constexpr int kFieldHeight = 30;
        constexpr int kFieldStepX = 37;
        constexpr int kRowStep = 31;
        constexpr int kFieldColumns = 5;
        constexpr std::array<int, 4> kGroupY{0, 105, 179, 222}; // in UnitField::Group's order
        constexpr std::array<int, 3> kCaptionY{91, 165, 208};
        constexpr std::array<std::uint32_t, 3> kCaptions{
            data::kTextEditorInBarracks, data::kTextEditorInTownHall, data::kTextEditorAnimals};
        constexpr int kCaptionHeight = 14;
        constexpr int kNumberLabelY = 283;
        constexpr int kNumberLabelHeight = 13;
        constexpr int kNumberY = 296;
        constexpr int kNumberHeight = 20;
        constexpr int kNumberWidth = 84;
        constexpr std::int32_t kEraseSprite = 340; // GUI.rxx

        // One flat field with a picture, in place `index` of the group that starts at `y`.
        ui::ControlId addField(ui::UiTree& tree, ui::ControlId parent, int index, int y, std::int32_t sprite,
                               const std::string& hint) {
            const ui::Box box{index % kFieldColumns * kFieldStepX, y + index / kFieldColumns * kRowStep,
                              kFieldWidth, kFieldHeight};
            const ui::ControlId field = addPictureField(tree, box, tree.gui(sprite), parent).button;
            tree.control(field).hint = hint;
            return field;
        }

    }

    TownPage::TownPage(ui::UiTree& tree, const data::LocalizedTexts& texts, const content::SimData& sim)
        : EditorPage(tree), m_tree(tree), m_texts(texts), m_houses(buildMenuHouses(sim)),
          m_units(editorUnitFields(sim)), m_unitTool(sim.unitDat), m_build(tree, root()) {
        // The build page's own title line lands a little above the content, under the sub-tabs.
        m_build.place(tree, 0, kTitleTop - ui::kSidePageTop);
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            m_subButtons[i] =
                tree.addButton(subTabBox(static_cast<int>(i)), tree.gui(kSubSprites[i]), root());
            tree.control(m_subButtons[i]).hint = texts.text(kSubHints[i]);
        }
        m_unitsTitle = tree.addLabel({0, kTitleTop, ui::kSidePageWidth, ui::kSidePageTitleHeight}, {},
                                     ui::FontId::Outline, root(), ui::TextAlign::Center);
        addUnitsBody(tree);
    }

    void TownPage::addUnitsBody(ui::UiTree& tree) {
        m_unitsBody = tree.addPanel({0, kBodyTop, ui::kSidePageWidth, kNumberY + kNumberHeight}, root());
        std::array<int, 4> used{};
        for (const UnitField& unit : m_units) {
            const auto group = static_cast<std::size_t>(unit.group);
            m_unitButtons.push_back(addField(tree, m_unitsBody, used[group]++, kGroupY[group], unit.icon,
                                             m_texts.text(unit.nameText)));
        }
        m_erase = addField(tree, m_unitsBody, used[0], kGroupY[0], kEraseSprite,
                           m_texts.text(data::kTextEditorEraseUnits));
        for (std::size_t i = 0; i < kCaptions.size(); ++i) {
            tree.addLabel({0, kCaptionY[i], ui::kSidePageWidth, kCaptionHeight}, m_texts.text(kCaptions[i]),
                          ui::FontId::Grey, m_unitsBody);
        }
        const auto label = [&](int x, std::uint32_t text) {
            return tree.addLabel({x, kNumberLabelY, kNumberWidth, kNumberLabelHeight}, m_texts.text(text),
                                 ui::FontId::Grey, m_unitsBody, ui::TextAlign::Center);
        };
        const auto field = [&](std::optional<ui::NumberField>& number, int x, std::uint32_t text) {
            number.emplace(tree, ui::Box{x, kNumberY, kNumberWidth, kNumberHeight}, m_unitsBody);
            number->setHint(tree, m_texts.text(text));
        };
        constexpr int kSecondX = ui::kSidePageWidth - kNumberWidth;
        m_countLabel = label(0, data::kTextEditorCount);
        m_columnsLabel = label(kSecondX, data::kTextEditorColumns);
        m_fishLabel = label(0, data::kTextEditorFish);
        field(m_count, 0, data::kTextEditorCount);
        field(m_columns, kSecondX, data::kTextEditorColumns);
        field(m_fish, 0, data::kTextEditorFish);
    }

    void TownPage::handleUnits(const ui::UiUpdate& update, const platform::Input& input) {
        m_unitTool.setTurnBack(input.modifiersAtPress(platform::MouseButton::Right).ctrl);
        for (const ui::UiClick& click : update.clicks) {
            if (click.button != platform::MouseButton::Left) {
                continue;
            }
            if (click.control == m_erase) {
                if (m_unitTool.erasing()) {
                    m_unitTool.letGo();
                } else {
                    m_unitTool.chooseErase();
                }
            } else if (const auto picked = std::ranges::find(m_unitButtons, click.control);
                       picked != m_unitButtons.end()) {
                const UnitField& unit = m_units[static_cast<std::size_t>(picked - m_unitButtons.begin())];
                if (m_unitTool.unit() && m_unitTool.unit()->type == unit.type) {
                    m_unitTool.letGo();
                } else {
                    m_unitTool.choose(unit);
                }
            }
        }
        if (m_unitTool.warrior()) {
            m_unitTool.setCount(m_unitTool.count() + m_count->steps(m_tree, update, input));
            m_unitTool.setColumns(m_unitTool.columns() + m_columns->steps(m_tree, update, input));
        } else if (m_unitTool.unit() && m_unitTool.unit()->shoal) {
            m_unitTool.setFish(m_unitTool.fish() + m_fish->steps(m_tree, update, input));
        }
    }

    void TownPage::refreshUnits(ui::UiTree& tree, const EditorSession& session) {
        const std::optional<UnitField>& chosen = m_unitTool.unit();
        std::optional<data::Rgb8> color;
        if (session.player < session.document.playerCount()) {
            color = session.document.player(session.player).color;
        }
        for (std::size_t i = 0; i < m_units.size(); ++i) {
            ui::Control& field = tree.control(m_unitButtons[i]);
            field.down = chosen && chosen->type == m_units[i].type;
            if (m_units[i].kind != data::UnitKind::Animal) {
                field.teamColor = color;
            }
        }
        tree.control(m_erase).down = m_unitTool.erasing();
        tree.control(m_unitsTitle).text = m_texts.text(chosen                 ? chosen->nameText
                                                       : m_unitTool.erasing() ? data::kTextEditorEraseUnits
                                                                              : data::kTextEditorTownUnits);

        const bool warrior = m_unitTool.warrior();
        const bool shoal = chosen && chosen->shoal;
        tree.control(m_countLabel).visible = warrior;
        tree.control(m_columnsLabel).visible = warrior;
        tree.control(m_fishLabel).visible = shoal;
        m_count->setVisible(tree, warrior);
        m_columns->setVisible(tree, warrior);
        m_fish->setVisible(tree, shoal);
        m_count->show(tree, m_unitTool.count());
        m_columns->show(tree, m_unitTool.columns());
        m_fish->show(tree, m_unitTool.fish());
    }

    void TownPage::preset(const EditorShow& show) noexcept {
        if (show.page == EditorShow::Page::Houses) {
            m_chosen = Sub::Houses;
        } else if (show.page == EditorShow::Page::Units) {
            m_chosen = Sub::Units;
        }
        if (show.count) {
            m_unitTool.setCount(*show.count);
        }
        if (show.columns) {
            m_unitTool.setColumns(*show.columns);
        }
        if (show.fish) {
            m_unitTool.setFish(*show.fish);
        }
        if (show.direction) {
            m_unitTool.setDirection(static_cast<sim::Direction>(*show.direction));
        }
        if (show.unit) {
            const auto found =
                std::ranges::find(m_units, static_cast<sim::UnitType>(*show.unit), &UnitField::type);
            if (found != m_units.end()) {
                m_unitTool.choose(*found);
            }
        }
        if (m_chosen == Sub::Units) {
            if (show.build == ui::BuildMode::Erase) {
                m_unitTool.chooseErase();
            }
        } else if (show.house &&
                   std::ranges::find(m_houses, *show.house, &BuildHouse::type) != m_houses.end()) {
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
            handleUnits(update, input);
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
        if (m_chosen == Sub::Units) {
            const bool held = m_unitTool.usesLeftButton();
            m_unitTool.letGo();
            return held;
        }
        if (m_tool.mode() == ui::BuildMode::None) {
            return false;
        }
        m_tool.setMode(ui::BuildMode::None);
        return true;
    }

    void TownPage::refresh(ui::UiTree& tree, const EditorSession& session) {
        for (std::size_t i = 0; i < m_subButtons.size(); ++i) {
            tree.control(m_subButtons[i]).down = i == static_cast<std::size_t>(m_chosen);
        }
        tree.control(m_unitsTitle).visible = m_chosen == Sub::Units;
        tree.control(m_unitsBody).visible = m_chosen == Sub::Units;
        if (m_chosen != Sub::Houses) {
            m_build.apply(tree, m_texts, nullptr);
            refreshUnits(tree, session);
            return;
        }
        m_model.mode = m_tool.mode();
        m_model.house = m_tool.house();
        m_model.fieldNumber = static_cast<std::uint8_t>(m_tool.stage(sim::FieldKind::Corn) + 1);
        m_model.wineNumber = static_cast<std::uint8_t>(m_tool.stage(sim::FieldKind::Wine) + 1);
        const data::FieldStages& stages = session.display.world().fieldStages();
        const auto note = [&](std::uint8_t number, std::size_t count) {
            std::string text = m_texts.text(data::kTextEditorGrowthStage);
            // The number comes first in every language, then how many there are.
            for (const std::size_t value : {std::size_t{number}, count}) {
                if (const std::size_t at = text.find("%d"); at != std::string::npos) {
                    text.replace(at, 2, std::to_string(value));
                }
            }
            return text;
        };
        m_model.fieldNote = note(*m_model.fieldNumber, stages.corn.size());
        m_model.wineNote = note(*m_model.wineNumber, stages.wine.size());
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
