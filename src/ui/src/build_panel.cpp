#include <kr/ui/build_panel.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace kr::ui {

    namespace {

        // Relative to the page (economy-g2-build-ui.md 1).
        constexpr Box kPageBox{0, 0, kBuildPageWidth, kBuildPageHeight};
        constexpr Box kTitleBox{0, 10, kBuildPageWidth, 30};
        constexpr Box kSelectedBox{(kBuildPageWidth - 32) / 2, 40, 32, 32};
        constexpr Box kWoodIconBox{67, 40, 32, 32};
        constexpr Box kWoodCountBox{97, 50, 20, 20};
        constexpr Box kStoneIconBox{122, 40, 32, 32};
        constexpr Box kStoneCountBox{152, 50, 20, 20};
        constexpr int kButtonSize = 33;
        constexpr int kButtonStep = 37;
        constexpr int kModeTop = 80;
        constexpr int kGridTop = 120;
        constexpr int kGridColumns = 5;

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

        // Same format as the army panel's key hints: a text with %s gets the key there, any other gets
        // the ` ('<key>')` suffix.
        std::string hintWithKey(std::string text, char key) {
            constexpr std::string_view kSlot = "%s";
            bool named = false;
            for (std::size_t at = text.find(kSlot); at != std::string::npos; at = text.find(kSlot, at + 1)) {
                text.replace(at, kSlot.size(), 1, key);
                named = true;
            }
            if (!named) {
                text += std::string(" ('") + key + "')";
            }
            return text;
        }

        std::string costText(int amount) {
            return amount > 0 ? std::to_string(amount) : "-";
        }

        const ModeSpec* specOf(BuildMode mode) {
            const auto found = std::ranges::find(kModes, mode, &ModeSpec::mode);
            return found == kModes.end() ? nullptr : &*found;
        }

    }

    BuildPanel::BuildPanel(UiTree& tree) {
        m_page = tree.addPanel(kPageBox);
        tree.control(m_page).visible = false;
        m_title = tree.addLabel(kTitleBox, {}, FontId::Outline, m_page);
        tree.control(m_title).align = TextAlign::Center;
        // Anchors on all sides stretch an icon to its box, whatever the sprite's own size.
        const auto addIcon = [&tree, this](Box box) {
            const ControlId icon = tree.addImage(box, render::kNoUiSprite, m_page);
            tree.control(icon).anchors = {true, true, true, true};
            return icon;
        };
        m_selected = addIcon(kSelectedBox);
        m_woodIcon = addIcon(kWoodIconBox);
        tree.control(m_woodIcon).sprite = tree.gui(kWoodSprite);
        m_woodCount = tree.addLabel(kWoodCountBox, {}, FontId::Outline, m_page);
        m_stoneIcon = addIcon(kStoneIconBox);
        tree.control(m_stoneIcon).sprite = tree.gui(kStoneSprite);
        m_stoneCount = tree.addLabel(kStoneCountBox, {}, FontId::Outline, m_page);
        for (std::size_t i = 0; i < kModes.size(); ++i) {
            m_modeButtons[i] = tree.addButton({kModes[i].x, kModeTop, kButtonSize, kButtonSize},
                                              tree.gui(kModes[i].sprite), m_page);
        }
        for (std::size_t i = 0; i < m_houseButtons.size(); ++i) {
            const int column = static_cast<int>(i) % kGridColumns;
            const int row = static_cast<int>(i) / kGridColumns;
            m_houseButtons[i] =
                tree.addButton({column * kButtonStep, kGridTop + row * kButtonStep, kButtonSize, kButtonSize},
                               render::kNoUiSprite, m_page);
            tree.control(m_houseButtons[i]).visible = false;
        }
    }

    void BuildPanel::place(UiTree& tree, int x, int y) const {
        Box& box = tree.control(m_page).box;
        box.x = x;
        box.y = y;
    }

    void BuildPanel::apply(UiTree& tree, const data::LocalizedTexts& texts,
                           const BuildPanelModel* model) const {
        tree.control(m_page).visible = model != nullptr;
        if (model == nullptr) {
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
            button.hint = hintWithKey(texts.text(kModes[i].hintText), kModes[i].keyName);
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
