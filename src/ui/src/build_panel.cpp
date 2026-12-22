#include <kr/ui/build_panel.hpp>
#include <kr/ui/panel_kit.hpp>

#include <algorithm>
#include <string>

namespace kr::ui {

    namespace {

        // Relative to the page (economy-g2-build-ui.md 1).
        constexpr Box kPageBox{0, 0, kBuildPageWidth, kBuildPageHeight};
        constexpr Box kTitleBox{0, kSidePageTop, kBuildPageWidth, kSidePageTitleHeight};
        constexpr int kButtonSize = kSidePageIconSize;
        constexpr int kButtonStep = kSidePageIconStepX;
        constexpr int kInfoTop = kSidePageTop + kSidePageTitleHeight + kSidePageGap;
        constexpr Box kSelectedBox{0, kInfoTop, 32, 32};
        constexpr Box kWoodIconBox{67, kInfoTop, 32, 32};
        constexpr Box kWoodCountBox{97, kInfoTop + 10, 20, 20};
        constexpr Box kStoneIconBox{122, kInfoTop, 32, 32};
        constexpr Box kStoneCountBox{152, kInfoTop + 10, 20, 20};
        constexpr int kModeTop = kInfoTop + kButtonSize + kSidePageGap;
        constexpr GridSpec kHouseGrid{0, 120, kButtonStep, kSidePageIconStepY, kButtonSize, kButtonSize, 5};

        constexpr std::int32_t kWoodSprite = 353;
        constexpr std::int32_t kStoneSprite = 352;
        constexpr std::int32_t kLockedSprite = 41;
        constexpr std::int32_t kOpenSprite = 335;
        constexpr std::uint32_t kLockedHintText = 156;
        constexpr std::uint32_t kBuildHintText = 313;

        // Index = BuildMode of Road..Erase minus one; the order of BuildPanel::m_modeButtons.
        struct ModeSpec {
            BuildMode mode;
            int x;
            std::int32_t sprite;
            std::uint32_t titleText;
            std::uint32_t hintText;
            char keyName;
            std::uint8_t wood;
            std::uint8_t stone;
        };
        constexpr std::array<ModeSpec, 4> kModes{{{BuildMode::Road, 0, 335, 129, 130, 'Q', 0, 1},
                                                  {BuildMode::Field, 37, 337, 131, 132, 'W', 0, 0},
                                                  {BuildMode::Wine, 74, 336, 133, 134, 'E', 1, 0},
                                                  {BuildMode::Erase, 148, 340, 127, 128, 'R', 0, 0}}};

        std::string costText(int amount) {
            return amount > 0 ? std::to_string(amount) : "-";
        }

        const ModeSpec* specOf(BuildMode mode) {
            const auto found = std::ranges::find(kModes, mode, &ModeSpec::mode);
            return found == kModes.end() ? nullptr : &*found;
        }

    }

    BuildPanel::BuildPanel(UiTree& tree, ControlId parent) {
        m_page = addSidePage(tree, kPageBox, parent);
        m_title = tree.addLabel(kTitleBox, {}, FontId::Outline, m_page, TextAlign::Center);
        m_selected = addIcon(tree, kSelectedBox, m_page);
        m_woodIcon = addIcon(tree, kWoodIconBox, m_page);
        tree.control(m_woodIcon).sprite = tree.gui(kWoodSprite);
        m_woodCount = tree.addLabel(kWoodCountBox, {}, FontId::Outline, m_page);
        m_stoneIcon = addIcon(tree, kStoneIconBox, m_page);
        tree.control(m_stoneIcon).sprite = tree.gui(kStoneSprite);
        m_stoneCount = tree.addLabel(kStoneCountBox, {}, FontId::Outline, m_page);
        for (std::size_t i = 0; i < kModes.size(); ++i) {
            m_modeButtons[i] = tree.addFlatButton({kModes[i].x, kModeTop, kButtonSize, kButtonSize},
                                                  tree.gui(kModes[i].sprite), m_page);
        }
        for (std::size_t i = 0; i < m_modeNumbers.size(); ++i) {
            // Field and Wine are the second and third mode; the number sits in the button's lower right.
            const Box box{kModes[i + 1].x, kModeTop + kButtonSize - kSidePageTitleHeight, kButtonSize - 3,
                          kSidePageTitleHeight};
            m_modeNumbers[i] = tree.addLabel(box, {}, FontId::Outline, m_page, TextAlign::Right);
        }
        for (std::size_t i = 0; i < m_houseButtons.size(); ++i) {
            m_houseButtons[i] = tree.addFlatButton(gridBox(kHouseGrid, i), render::kNoUiSprite, m_page);
            tree.control(m_houseButtons[i]).visible = false;
        }
    }

    void BuildPanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void BuildPanel::apply(UiTree& tree, const data::LocalizedTexts& texts,
                           const BuildPanelModel* model) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        std::string title;
        std::int32_t image = kOpenSprite;
        int wood = 0;
        int stone = 0;
        if (const ModeSpec* spec = specOf(model->mode)) {
            title = texts.text(spec->titleText);
            image = spec->sprite;
            wood = spec->wood;
            stone = spec->stone;
        }
        for (std::size_t i = 0; i < model->entries.size() && i < m_houseButtons.size(); ++i) {
            const BuildEntry& entry = model->entries[i];
            const bool selected = model->mode == BuildMode::House && entry.type == model->house;
            if (selected) {
                title = entry.name;
                image = entry.icon;
                wood = entry.woodCost;
                stone = entry.stoneCost;
            }
        }
        Control& titleLabel = tree.control(m_title);
        titleLabel.text = title;
        tree.control(m_selected).sprite = tree.gui(image);
        tree.control(m_woodCount).text = costText(wood);
        tree.control(m_stoneCount).text = costText(stone);

        for (std::size_t i = 0; i < kModes.size(); ++i) {
            Control& button = tree.control(m_modeButtons[i]);
            button.down = model->mode == kModes[i].mode;
            std::string name = texts.text(kModes[i].hintText);
            if (kModes[i].mode == BuildMode::Field) {
                name += model->fieldNote;
            } else if (kModes[i].mode == BuildMode::Wine) {
                name += model->wineNote;
            }
            button.hint = hintWithKey(name, kModes[i].keyName);
        }
        const std::array numbers{model->fieldNumber, model->wineNumber};
        for (std::size_t i = 0; i < m_modeNumbers.size(); ++i) {
            tree.control(m_modeNumbers[i]).text = numbers[i] ? std::to_string(*numbers[i]) : std::string{};
        }
        for (std::size_t i = 0; i < m_houseButtons.size(); ++i) {
            Control& button = tree.control(m_houseButtons[i]);
            button.visible = i < model->entries.size();
            if (!button.visible) {
                continue;
            }
            const BuildEntry& entry = model->entries[i];
            button.sprite = tree.gui(entry.available ? entry.icon : kLockedSprite);
            button.down = entry.available && model->mode == BuildMode::House && entry.type == model->house;
            button.hint =
                entry.available ? entry.name + " " + texts.text(kBuildHintText) : texts.text(kLockedHintText);
        }
    }

    std::optional<BuildAction> BuildPanel::actionOf(const UiClick& click) const {
        for (std::size_t i = 0; i < m_modeButtons.size(); ++i) {
            if (click.control == m_modeButtons[i]) {
                return BuildAction{kModes[i].mode, 0};
            }
        }
        for (std::size_t i = 0; i < m_houseButtons.size(); ++i) {
            if (click.control == m_houseButtons[i]) {
                return BuildAction{BuildMode::House, i};
            }
        }
        return std::nullopt;
    }

}
