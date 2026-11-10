#include <kr/ui/army_panel.hpp>
#include <kr/ui/house_panel.hpp>
#include <kr/ui/text_layout.hpp>

#include <string>

namespace kr::ui {

    namespace {

        // Relative to the page (combat-ui-hp-owner.md 2-3); the flag sits at (0,17) in a house page.
        constexpr int kPageWidth = 180;
        constexpr Box kPageBox{0, 0, kPageWidth, 332}; // Panel_House
        constexpr Box kNameBox{0, 14, kPageWidth, 30}; // the unit panel's label height
        constexpr Box kFlagBox{0, 17, 20, 13};
        constexpr Box kHealthBarBox{120, 50, 55, 15};

        // economy-house-panel-layout.md 1-2; y below is that of Panel_House_Common (76) plus the offset.
        constexpr Box kWorkerBox{60, 41, 32, 32};
        constexpr Box kLogoBox{90, 41, 32, 32};
        constexpr int kCommonTop = 76;
        constexpr int kLineBase = 2;
        constexpr int kLineHeight = 25;
        constexpr int kRowHeight = 21;
        constexpr int kCaptionOffset = 6;
        constexpr int kIconSize = 14;
        constexpr int kIconRight = 18; // the first icon's left edge, from the row's right edge
        constexpr std::uint32_t kRowNameColor = 0xFFE0E0E0U;
        constexpr int kCellWidth = 32;
        constexpr int kCellHeight = 36;
        constexpr int kCellColumns = 5;
        constexpr int kCellGapX = 36;
        constexpr int kCellGapY = 42;
        constexpr int kCellsLeft = 2;
        constexpr int kCellsTop = kCommonTop + 19; // the store page starts at y=76
        constexpr int kCellIconLift = 6;           // the icon rises over the counter
        constexpr int kCounterTop = 22;

        // economy-g2-build-ui.md H1: the site page, in the house page's coordinates.
        constexpr Box kSiteLabelBox{0, 110, kPageWidth, 15};
        constexpr int kSiteIconSize = 40;
        constexpr int kSiteIconY = 170;
        constexpr int kWoodX = 40;
        constexpr int kStoneX = 100;
        constexpr int kSiteCountY = 210;
        constexpr int kSiteCountWidth = 60;
        constexpr std::int32_t kWoodIcon = 655; // GUI.rxx
        constexpr std::int32_t kStoneIcon = 654;

        // H3 and H4, in the house page's coordinates.
        constexpr Box kRepairBox{30, 42, 30, 30};
        constexpr std::int32_t kRepairOnIcon = 39; // GUI.rxx
        constexpr std::int32_t kRepairOffIcon = 40;
        constexpr std::uint32_t kRepairHintText = 155;
        constexpr Box kConfirmLabelBox{0, 130, kPageWidth, 50};
        constexpr Box kDestroyBox{0, 185, kPageWidth, 30};
        constexpr Box kCancelBox{0, 220, kPageWidth, 30};
        constexpr std::uint32_t kConfirmText = 143;
        constexpr std::uint32_t kDestroyText = 142;
        constexpr std::uint32_t kDestroyHintText = 144;
        constexpr std::uint32_t kCancelText = 135;

        constexpr std::uint32_t kPlayerFlagHintText = 1113; // TX_PLAYER_FLAG_HINT, "Owner: %s"

        render::UiSpriteId iconOf(const UiTree& tree, std::int32_t number) {
            return number > 0 ? tree.gui(number) : render::kNoUiSprite;
        }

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
        // No anchors: the sprite is drawn at its own size, centred in the box, never stretched.
        const auto addIcon = [&tree](Box box, ControlId parent) {
            const ControlId icon = tree.addImage(box, render::kNoUiSprite, parent);
            tree.control(icon).anchors = {false, false, false, false};
            return icon;
        };
        m_logo = addIcon(kLogoBox, m_page); // before the bar: the bar overlaps it by 2 px and draws on top
        m_bar = tree.addPercentBar(kHealthBarBox, m_page);
        m_worker = addIcon(kWorkerBox, m_page);
        m_siteLabel = tree.addLabel(kSiteLabelBox, {}, FontId::Grey, m_page);
        tree.control(m_siteLabel).align = TextAlign::Center;
        m_woodIcon = addIcon({kWoodX, kSiteIconY, kSiteIconSize, kSiteIconSize}, m_page);
        m_stoneIcon = addIcon({kStoneX, kSiteIconY, kSiteIconSize, kSiteIconSize}, m_page);
        const auto addCount = [&tree, this](int centre) {
            const ControlId count = tree.addLabel(
                {centre - kSiteCountWidth / 2, kSiteCountY, kSiteCountWidth, 15}, {}, FontId::Grey, m_page);
            tree.control(count).align = TextAlign::Center;
            return count;
        };
        m_woodCount = addCount(kWoodX + kSiteIconSize / 2);
        m_stoneCount = addCount(kStoneX + kSiteIconSize / 2);
        m_repair = tree.addButton(kRepairBox, render::kNoUiSprite, m_page);
        m_confirmLabel = tree.addLabel(kConfirmLabelBox, {}, FontId::Grey, m_page);
        tree.control(m_confirmLabel).align = TextAlign::Center;
        tree.control(m_confirmLabel).wrap = true;
        m_destroy = tree.addButton(kDestroyBox, render::kNoUiSprite, m_page);
        m_cancel = tree.addButton(kCancelBox, render::kNoUiSprite, m_page);
        for (Line& line : m_lines) {
            line.panel = tree.addPanel({0, 0, kPageWidth, kRowHeight}, m_page);
            tree.control(line.panel).visible = false;
            line.bevel = tree.addBevel({0, 0, kPageWidth, kRowHeight}, line.panel);
            line.label = tree.addLabel({}, {}, FontId::Grey, line.panel);
            // Controls draw in creation order, so the leftmost copy is created first and the rightmost lands
            // on top.
            for (std::size_t i = line.icons.size(); i-- > 0;) {
                const int x = kPageWidth - kIconRight - static_cast<int>(i) * kIconSize;
                line.icons[i] = addIcon({x, 3, kIconSize, kIconSize}, line.panel);
            }
        }
        for (std::size_t i = 0; i < m_cells.size(); ++i) {
            Cell& cell = m_cells[i];
            const int column = static_cast<int>(i) % kCellColumns;
            const int row = static_cast<int>(i) / kCellColumns;
            cell.panel = tree.addPanel(
                {kCellsLeft + column * kCellGapX, kCellsTop + row * kCellGapY, kCellWidth, kCellHeight},
                m_page);
            tree.control(cell.panel).visible = false;
            // TKMButtonFlat: its bevel and 0x40 hover veil lie under the icon and the counter.
            cell.bevel = tree.addFlatButton({0, 0, kCellWidth, kCellHeight}, render::kNoUiSprite, cell.panel);
            cell.image = addIcon({0, -kCellIconLift, kCellWidth, kCellHeight}, cell.panel);
            cell.label = tree.addLabel({0, kCounterTop, kCellWidth, 14}, {}, FontId::Game, cell.panel);
            tree.control(cell.label).align = TextAlign::Center;
        }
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
        Control& name = tree.control(m_name);
        name.text = model->name;
        const UiFont& font = tree.assets().fonts[static_cast<std::size_t>(FontId::Outline)];
        const int nameWidth =
            font.font != nullptr ? measureText(*font.font, font.atlasSet, model->name).width : 0;
        name.box.x = unitNameOffset(nameWidth);
        Control& bar = tree.control(m_bar);
        bar.percent = model->health;
        bar.text = model->healthCaption;
        tree.control(m_logo).sprite = iconOf(tree, model->logoIcon);
        const bool confirm = model->confirmDemolish;
        const bool site = model->site.has_value() && !confirm;
        for (const ControlId id : {m_siteLabel, m_woodIcon, m_stoneIcon, m_woodCount, m_stoneCount}) {
            tree.control(id).visible = site;
        }
        for (const ControlId id : {m_confirmLabel, m_destroy, m_cancel}) {
            tree.control(id).visible = confirm;
        }
        if (confirm) {
            tree.control(m_confirmLabel).text = texts.text(kConfirmText);
            tree.control(m_destroy).text = texts.text(kDestroyText);
            tree.control(m_destroy).hint = texts.text(kDestroyHintText);
            tree.control(m_cancel).text = texts.text(kCancelText);
        }
        Control& repair = tree.control(m_repair);
        repair.visible = model->repair.has_value() && !confirm;
        if (model->repair) {
            repair.sprite = iconOf(tree, *model->repair ? kRepairOnIcon : kRepairOffIcon);
            repair.hint = texts.text(kRepairHintText);
        }
        if (site) {
            tree.control(m_woodIcon).sprite = iconOf(tree, kWoodIcon);
            tree.control(m_stoneIcon).sprite = iconOf(tree, kStoneIcon);
            tree.control(m_siteLabel).text = model->site->label;
            tree.control(m_woodCount).text = model->site->wood;
            tree.control(m_stoneCount).text = model->site->stone;
        }
        const bool store = !model->store.empty();
        Control& worker = tree.control(m_worker);
        worker.visible = (model->site || !store) && model->workerIcon > 0;
        worker.sprite = iconOf(tree, model->workerIcon);
        worker.enabled = model->hasWorker;
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            const Line& line = m_lines[i];
            const bool used = !confirm && !model->site && !store && i < model->lines.size();
            tree.control(line.panel).visible = used;
            if (used) {
                applyLine(tree, line, model->lines[i], static_cast<int>(i));
            }
        }
        for (std::size_t i = 0; i < m_cells.size(); ++i) {
            const Cell& cell = m_cells[i];
            const bool used = !confirm && i < model->store.size();
            tree.control(cell.panel).visible = used;
            if (used) {
                const StoreCell& data = model->store[i];
                tree.control(cell.bevel).hint = data.hint;
                tree.control(cell.image).sprite = iconOf(tree, data.icon);
                tree.control(cell.label).text = data.counter;
            }
        }
    }

    std::optional<HouseAction> HousePanel::actionOf(const UiClick& click) const {
        if (click.control == m_repair) {
            return HouseAction::ToggleRepair;
        }
        if (click.control == m_destroy) {
            return HouseAction::ConfirmDemolish;
        }
        if (click.control == m_cancel) {
            return HouseAction::CancelDemolish;
        }
        return std::nullopt;
    }

    void HousePanel::applyLine(UiTree& tree, const Line& line, const HouseLine& data, int index) {
        tree.control(line.panel).box.y = kCommonTop + kLineBase + index * kLineHeight;
        tree.control(line.bevel).visible = !data.caption;
        tree.control(line.bevel).hint = data.caption ? std::string() : data.text;
        Control& label = tree.control(line.label);
        label.text = data.text;
        label.font = data.caption ? FontId::Grey : FontId::Game;
        label.align = data.caption ? TextAlign::Center : TextAlign::Left;
        label.textColor = data.caption ? kWhite : kRowNameColor;
        label.box = data.caption ? Box{0, kCaptionOffset, kPageWidth, 15} : Box{4, 3, kPageWidth - 8, 15};
        for (std::size_t i = 0; i < line.icons.size(); ++i) {
            Control& icon = tree.control(line.icons[i]);
            icon.visible = !data.caption && static_cast<std::int32_t>(i) < data.count;
            icon.sprite = iconOf(tree, data.icon);
        }
    }

}
