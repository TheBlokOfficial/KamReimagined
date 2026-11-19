#include <kr/ui/army_panel.hpp>
#include <kr/ui/house_panel.hpp>
#include <kr/ui/panel_kit.hpp>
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
        // economy-g3-production.md O8: an order row is the minus button, the count, the plus button and a
        // ware row, in the row's coordinates.
        constexpr Box kOrderMinusBox{0, 1, 20, 19};
        constexpr Box kOrderPlusBox{46, 1, 20, 19};
        constexpr Box kOrderNumberBox{13, 4, 40, 15};
        constexpr Box kOrderWareBox{68, 0, 112, kRowHeight};
        // The "Cost:" block under the order rows: Remake packs its rows closer than the line pitch.
        constexpr int kCostCaptionOffset = 2;
        constexpr int kCostRowLift = 6;
        constexpr int kExhaustedOffset = 5; // under the last line, from its slot's top
        constexpr int kExhaustedHeight = 60;
        constexpr int kCostIconWidth = 20;
        constexpr int kCostNameTop = 4;
        constexpr int kCellWidth = 32;
        constexpr int kCellHeight = 36;
        constexpr int kCellsTop = kCommonTop + 19; // the store page starts at y=76
        constexpr GridSpec kCellGrid{2, kCellsTop, 36, 42, kCellWidth, kCellHeight, 5};
        constexpr int kCellIconLift = 6; // the icon rises over the counter
        constexpr int kCounterTop = 22;
        // Image_Store_NotAccept: a 12x12 red triangle at (20, 0) of a refused cell (D8).
        constexpr Box kRefusedBox{20, 0, 12, 12};
        constexpr std::int32_t kRefusedIcon = 49;
        constexpr int kRefusedSize = 12; // the same triangle at the right of an armor workshop's input row
        // Image_Store_NotAllowTakeOut: a 12x12 orange triangle at (0, 0) of a cell whose take-out is refused.
        constexpr Box kNoTakeOutBox{0, 0, 12, 12};
        constexpr std::int32_t kNoTakeOutIcon = 676;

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
        constexpr Box kDeliveryBox{0, 42, 30, 30};
        constexpr std::array<std::int32_t, 3> kDeliveryIcons{37, 38, 664}; // Delivery, Closed, TakeOut
        constexpr std::uint32_t kDeliveryHintText = 153;
        // economy-g5-market-panel.md D9: the worker button replaces the worker icon on a complete house, with
        // the refused triangle at its top right while the house is closed for its worker.
        constexpr Box kCloseWorkerBox{60, 42, 30, 30};
        constexpr Box kClosedMarkBox{78, 42, 12, 12};
        // economy-g5-market-panel.md P10: the woodcutter's mode button and the three mode entries. Remake
        // gives no entry spacing: 16 px entries fill the button's height and a little more, so the
        // output lines move down by kWoodcutterLineShift to clear them.
        constexpr Box kWoodcutterModeBox{0, 64, 32, 32};
        constexpr int kWoodcutterEntryX = 38;
        constexpr int kWoodcutterEntryY = 64;
        constexpr int kWoodcutterEntryStep = 16;
        constexpr int kWoodcutterLineShift = 34;
        constexpr std::array<std::int32_t, 3> kWoodcutterIcons{310, 51, 666}; // plant and fell, fell, plant
        constexpr std::array<std::uint32_t, 3> kWoodcutterTexts{616, 617, 1028};
        constexpr Box kConfirmLabelBox{0, 130, kPageWidth, 50};
        constexpr Box kDestroyBox{0, 185, kPageWidth, 30};
        constexpr Box kCancelBox{0, 220, kPageWidth, 30};
        constexpr std::uint32_t kConfirmText = 143;
        constexpr std::uint32_t kDestroyText = 142;
        constexpr std::uint32_t kDestroyHintText = 144;
        constexpr std::uint32_t kCancelText = 135;

        // economy-g4-people-ui.md 1: the school's chooser, in the house page's coordinates (Remake's rows
        // plus the common section's 76). Like Remake, the buttons end at 338, past the 332 px page: the
        // toolkit neither clips nor hit-tests children against the page box.
        constexpr int kSchoolTop = kCommonTop;
        // The "house needs" caption: Remake's label sits at y=2 with no offset, ours draws kCaptionOffset
        // below its line panel.
        constexpr int kSchoolCaptionY = kSchoolTop + 2 - kCaptionOffset;
        constexpr int kSchoolGoldY = kSchoolTop + 21; // the gold ware row
        constexpr Box kSchoolNameBox{0, kSchoolTop + 116, kPageWidth, 30};
        constexpr int kSchoolScrollY = kSchoolTop + 136;
        constexpr int kSchoolButtonY = kSchoolTop + 222;
        constexpr int kSchoolColumnX[3] = {0, 62, 124};
        constexpr int kSchoolScrollWidth = 54;
        constexpr int kSchoolScrollHeight = 80;
        constexpr int kSchoolButtonHeight = 40;
        constexpr std::int32_t kSchoolPreviousIcon = 35; // GUI.rxx
        constexpr std::int32_t kSchoolTrainIcon = 42;
        constexpr std::int32_t kSchoolNextIcon = 36;
        constexpr std::uint32_t kSchoolPreviousHintText = 151;
        constexpr std::uint32_t kSchoolTrainHintText = 152;
        constexpr std::uint32_t kSchoolNextHintText = 150;
        constexpr Box kSchoolTraineeBox{0, kSchoolTop + 48, 32, 32};
        constexpr Box kSchoolProgressBox{34, kSchoolTop + 54, 146, 20};
        constexpr int kSchoolWaitingY = kSchoolTop + 80;
        constexpr int kSchoolWaitingStep = 36;
        constexpr int kSchoolWaitingSize = 32;
        constexpr std::int32_t kSchoolNoTraineeIcon = 41; // GUI.rxx: a question mark
        constexpr std::uint32_t kSchoolTraineeHintText = 136;

        // economy-g4-barracks.md 2: the barracks page, in the house page's coordinates.
        constexpr int kBarracksTop = kCommonTop;
        constexpr int kBarracksWareX = 31;
        constexpr int kBarracksWareY = kBarracksTop + 8;
        constexpr int kBarracksWareStepY = 42;
        constexpr int kBarracksWarePerRow = 6;
        constexpr int kBarracksWareWidth = 28;
        constexpr int kBarracksWareHeight = 38;
        constexpr int kBarracksIconOffset = 1;
        constexpr int kBarracksCounterTop = 24;
        constexpr Box kBarracksRecruitBox{155, kBarracksTop + 50, kBarracksWareWidth, kBarracksWareHeight};
        constexpr Box kBarracksRefusedBox{16, 0, 12, 12}; // the red triangle of a refused cell (D8)
        constexpr Box kBarracksNameBox{0, kBarracksTop + 96, kPageWidth, 30};
        constexpr int kBarracksScrollY = kBarracksTop + 116;
        constexpr int kBarracksButtonY = kBarracksTop + 222;
        constexpr std::uint32_t kBarracksPreviousHintText = 147;
        constexpr std::uint32_t kBarracksNextHintText = 148;
        constexpr std::uint32_t kBarracksEquipHintText = 149;

        // economy-g5-market-panel.md Panel (MK 3): the market page, in the house page's coordinates.
        constexpr int kMarketCellWidth = 26;
        constexpr int kMarketCellHeight = 31;
        constexpr int kMarketFrameHeight = 30;
        constexpr int kMarketPerRow = 6;
        constexpr int kMarketCellStepX = 31;
        constexpr int kMarketCellStepY = 35;
        constexpr int kMarketCellsTop = kCommonTop + 12;
        constexpr int kMarketRatioY = kCommonTop + 187;
        constexpr int kMarketSlotY = kCommonTop + 207;
        constexpr int kMarketSlotRightX = 144;
        constexpr int kMarketSlotWidth = 36;
        constexpr int kMarketSlotHeight = 40;
        constexpr int kMarketButtonY = kCommonTop + 217;
        constexpr int kMarketButtonSize = 20;
        constexpr int kMarketAmountWidth = 50;
        constexpr int kMarketAmountCentres[2] = {53, 127};
        constexpr std::uint32_t kMarketFromFrameColor = 0xFF00FF00U; // ABGR: green
        constexpr std::uint32_t kMarketToFrameColor = 0xFFFF8000U;   // blue
        constexpr std::uint32_t kMarketFromHintText = 364;
        constexpr std::uint32_t kMarketToHintText = 365;
        constexpr std::uint32_t kMarketPlusHintText = 603;
        constexpr std::uint32_t kMarketMinusHintText = 604;

        render::UiSpriteId iconOf(const UiTree& tree, std::int32_t number) {
            return number > 0 ? tree.gui(number) : render::kNoUiSprite;
        }

    }

    HousePanel::HousePanel(UiTree& tree) {
        m_page = addPage(tree, kPageBox);
        m_flag = tree.addImage(kFlagBox, render::kNoUiSprite, m_page);
        tree.control(m_flag).interactive = true; // the hint needs the pointer
        m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
        m_logo = addIcon(tree, kLogoBox, m_page); // before the bar: the bar overlaps it by 2 px, drawn on top
        m_bar = tree.addPercentBar(kHealthBarBox, m_page);
        m_worker = addIcon(tree, kWorkerBox, m_page);
        m_siteLabel = tree.addLabel(kSiteLabelBox, {}, FontId::Grey, m_page, TextAlign::Center);
        m_woodIcon = addIcon(tree, {kWoodX, kSiteIconY, kSiteIconSize, kSiteIconSize}, m_page);
        m_stoneIcon = addIcon(tree, {kStoneX, kSiteIconY, kSiteIconSize, kSiteIconSize}, m_page);
        const auto addCount = [&tree, this](int centre) {
            return tree.addLabel({centre - kSiteCountWidth / 2, kSiteCountY, kSiteCountWidth, 15}, {},
                                 FontId::Grey, m_page, TextAlign::Center);
        };
        m_woodCount = addCount(kWoodX + kSiteIconSize / 2);
        m_stoneCount = addCount(kStoneX + kSiteIconSize / 2);
        m_repair = tree.addButton(kRepairBox, render::kNoUiSprite, m_page);
        m_delivery = tree.addButton(kDeliveryBox, render::kNoUiSprite, m_page);
        m_closeWorker = tree.addButton(kCloseWorkerBox, render::kNoUiSprite, m_page);
        m_closedMark = tree.addImage(kClosedMarkBox, iconOf(tree, kRefusedIcon), m_page); // over the button
        m_woodcutterMode = tree.addButton(kWoodcutterModeBox, render::kNoUiSprite, m_page);
        for (std::size_t i = 0; i < m_woodcutterEntries.size(); ++i) {
            const int width = kPageWidth - kWoodcutterEntryX;
            m_woodcutterEntries[i] = tree.addFlatButton(
                {kWoodcutterEntryX, kWoodcutterEntryY + static_cast<int>(i) * kWoodcutterEntryStep, width,
                 kWoodcutterEntryStep},
                render::kNoUiSprite, m_page);
            m_woodcutterLabels[i] = tree.addLabel({4, 1, width - 8, kWoodcutterEntryStep - 2}, {},
                                                  FontId::Grey, m_woodcutterEntries[i], TextAlign::Left);
        }
        m_confirmLabel = tree.addLabel(kConfirmLabelBox, {}, FontId::Grey, m_page, TextAlign::Center);
        tree.control(m_confirmLabel).wrap = true;
        m_destroy = tree.addButton(kDestroyBox, render::kNoUiSprite, m_page);
        m_cancel = tree.addButton(kCancelBox, render::kNoUiSprite, m_page);
        m_schoolName = tree.addLabel(kSchoolNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
        for (std::size_t i = 0; i < m_schoolScrolls.size(); ++i) {
            m_schoolScrolls[i] =
                tree.addImage({kSchoolColumnX[i], kSchoolScrollY, kSchoolScrollWidth, kSchoolScrollHeight},
                              render::kNoUiSprite, m_page);
        }
        const auto addSchoolButton = [&tree, this](int column, std::int32_t icon) {
            return tree.addButton(
                {kSchoolColumnX[column], kSchoolButtonY, kSchoolScrollWidth, kSchoolButtonHeight},
                iconOf(tree, icon), m_page);
        };
        m_schoolPrevious = addSchoolButton(0, kSchoolPreviousIcon);
        m_schoolTrain = addSchoolButton(1, kSchoolTrainIcon);
        m_schoolNext = addSchoolButton(2, kSchoolNextIcon);
        m_schoolTrainee = tree.addButton(kSchoolTraineeBox, render::kNoUiSprite, m_page);
        m_schoolProgress = tree.addPercentBar(kSchoolProgressBox, m_page);
        for (std::size_t i = 0; i < m_schoolWaiting.size(); ++i) {
            m_schoolWaiting[i] = tree.addFlatButton({static_cast<int>(i) * kSchoolWaitingStep,
                                                     kSchoolWaitingY, kSchoolWaitingSize, kSchoolWaitingSize},
                                                    render::kNoUiSprite, m_page);
        }
        const auto addBarracksCell = [&tree, this](const Box& box) {
            Cell cell;
            cell.panel = tree.addPanel(box, m_page);
            tree.control(cell.panel).visible = false;
            cell.bevel = tree.addFlatButton({0, 0, box.width, box.height}, render::kNoUiSprite, cell.panel);
            cell.image =
                addIcon(tree, {kBarracksIconOffset, kBarracksIconOffset, box.width, box.height}, cell.panel);
            cell.label = tree.addLabel({0, kBarracksCounterTop, box.width, 14}, {}, FontId::Game, cell.panel,
                                       TextAlign::Center);
            cell.refused = tree.addImage(kBarracksRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);
            cell.noTakeOut = tree.addImage(kNoTakeOutBox, iconOf(tree, kNoTakeOutIcon), cell.panel);
            tree.control(cell.noTakeOut).visible = false; // the recruit cell never shows it
            return cell;
        };
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            const int column = static_cast<int>(i) % kBarracksWarePerRow;
            const int row = static_cast<int>(i) / kBarracksWarePerRow;
            m_barracksWares[i] =
                addBarracksCell({column * kBarracksWareX, kBarracksWareY + row * kBarracksWareStepY,
                                 kBarracksWareWidth, kBarracksWareHeight});
        }
        m_barracksRecruitCell = addBarracksCell(kBarracksRecruitBox);
        tree.control(m_barracksRecruitCell.bevel).down = true;
        m_barracksName = tree.addLabel(kBarracksNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
        for (std::size_t i = 0; i < m_barracksScrolls.size(); ++i) {
            m_barracksScrolls[i] =
                tree.addImage({kSchoolColumnX[i], kBarracksScrollY, kSchoolScrollWidth, kSchoolScrollHeight},
                              render::kNoUiSprite, m_page);
        }
        const auto addBarracksButton = [&tree, this](int column, std::int32_t icon) {
            return tree.addButton(
                {kSchoolColumnX[column], kBarracksButtonY, kSchoolScrollWidth, kSchoolButtonHeight},
                iconOf(tree, icon), m_page);
        };
        m_barracksPrevious = addBarracksButton(0, kSchoolPreviousIcon);
        m_barracksEquip = addBarracksButton(1, kSchoolTrainIcon);
        m_barracksNext = addBarracksButton(2, kSchoolNextIcon);
        for (Line& line : m_lines) {
            line = buildLine(tree, m_page, {0, 0, kPageWidth, kRowHeight});
        }
        for (OrderRow& row : m_orders) {
            row.panel = tree.addPanel({0, 0, kPageWidth, kRowHeight}, m_page);
            tree.control(row.panel).visible = false;
            row.minus = tree.addButton(kOrderMinusBox, render::kNoUiSprite, row.panel);
            tree.control(row.minus).text = "-";
            row.plus = tree.addButton(kOrderPlusBox, render::kNoUiSprite, row.panel);
            tree.control(row.plus).text = "+";
            row.number = tree.addLabel(kOrderNumberBox, {}, FontId::Grey, row.panel, TextAlign::Center);
            row.ware = buildLine(tree, row.panel, kOrderWareBox);
        }
        m_costsCaption = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Center);
        tree.control(m_costsCaption).visible = false;
        m_exhausted = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Left);
        tree.control(m_exhausted).wrap = true;
        tree.control(m_exhausted).visible = false;
        for (CostRow& row : m_costs) {
            row.panel = tree.addPanel({0, 0, kPageWidth, kRowHeight}, m_page);
            tree.control(row.panel).visible = false;
            row.bevel = tree.addBevel({0, 0, kPageWidth, kRowHeight}, row.panel);
            row.label = tree.addLabel({0, kCostNameTop, kPageWidth - kCostIconWidth, 15}, {}, FontId::Game,
                                      row.panel, TextAlign::Left);
            tree.control(row.label).textColor = kRowNameColor;
            for (std::size_t i = 0; i < row.icons.size(); ++i) {
                const int x = kPageWidth - static_cast<int>(row.icons.size() - i) * kCostIconWidth;
                row.icons[i] = addIcon(tree, {x, 0, kCostIconWidth, kRowHeight}, row.panel);
            }
        }
        for (std::size_t i = 0; i < m_cells.size(); ++i) {
            Cell& cell = m_cells[i];
            cell.panel = tree.addPanel(gridBox(kCellGrid, i), m_page);
            tree.control(cell.panel).visible = false;
            // TKMButtonFlat: its bevel and 0x40 hover veil lie under the icon and the counter.
            cell.bevel = tree.addFlatButton({0, 0, kCellWidth, kCellHeight}, render::kNoUiSprite, cell.panel);
            cell.image = addIcon(tree, {0, -kCellIconLift, kCellWidth, kCellHeight}, cell.panel);
            cell.label = tree.addLabel({0, kCounterTop, kCellWidth, 14}, {}, FontId::Game, cell.panel,
                                       TextAlign::Center);
            // No hint, so clicks pass to the cell as through Remake's non-hitable image.
            cell.refused = tree.addImage(kRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);
            cell.noTakeOut = tree.addImage(kNoTakeOutBox, iconOf(tree, kNoTakeOutIcon), cell.panel);
        }
        // The market page. Remake's frames are TKMShape outlines; the toolkit has no sprite for them.
        const auto addMarketCell = [&tree, this](const Box& box, int iconHeight) {
            Cell cell;
            cell.panel = tree.addPanel(box, m_page);
            tree.control(cell.panel).visible = false;
            cell.bevel = tree.addFlatButton({0, 0, box.width, box.height}, render::kNoUiSprite, cell.panel);
            cell.image = addIcon(tree, {0, -kCellIconLift, box.width, iconHeight}, cell.panel);
            cell.label = tree.addLabel({0, box.height - 14, box.width, 14}, {}, FontId::Game, cell.panel,
                                       TextAlign::Center);
            return cell;
        };
        for (std::size_t i = 0; i < m_marketWares.size(); ++i) {
            const int column = static_cast<int>(i) % kMarketPerRow;
            const int row = static_cast<int>(i) / kMarketPerRow;
            m_marketWares[i] =
                addMarketCell({column * kMarketCellStepX, kMarketCellsTop + row * kMarketCellStepY,
                               kMarketCellWidth, kMarketCellHeight},
                              kMarketCellHeight);
        }
        m_marketFromFrame = tree.addFrame({0, 0, kMarketCellWidth, kMarketFrameHeight}, m_page);
        tree.control(m_marketFromFrame).frameColor = kMarketFromFrameColor;
        tree.control(m_marketFromFrame).visible = false;
        m_marketToFrame = tree.addFrame({0, 0, kMarketCellWidth, kMarketFrameHeight}, m_page);
        tree.control(m_marketToFrame).frameColor = kMarketToFrameColor;
        tree.control(m_marketToFrame).visible = false;
        m_marketFromRatio =
            tree.addLabel({0, kMarketRatioY, kPageWidth / 2, 15}, {}, FontId::Grey, m_page, TextAlign::Left);
        m_marketToRatio = tree.addLabel({kPageWidth / 2, kMarketRatioY, kPageWidth / 2, 15}, {}, FontId::Grey,
                                        m_page, TextAlign::Right);
        m_marketFromSlot =
            addMarketCell({0, kMarketSlotY, kMarketSlotWidth, kMarketSlotHeight}, kMarketSlotHeight);
        m_marketToSlot = addMarketCell({kMarketSlotRightX, kMarketSlotY, kMarketSlotWidth, kMarketSlotHeight},
                                       kMarketSlotHeight);
        const auto addAmount = [&tree, this](int centre) {
            return tree.addLabel(
                {centre - kMarketAmountWidth / 2, kMarketButtonY + 3, kMarketAmountWidth, 15}, {},
                FontId::Grey, m_page, TextAlign::Center);
        };
        m_marketFromAmount = addAmount(kMarketAmountCentres[0]);
        m_marketToAmount = addAmount(kMarketAmountCentres[1]);
        m_marketMinus = tree.addButton({70, kMarketButtonY, kMarketButtonSize, kMarketButtonSize},
                                       render::kNoUiSprite, m_page);
        tree.control(m_marketMinus).text = "-";
        m_marketPlus = tree.addButton({90, kMarketButtonY, kMarketButtonSize, kMarketButtonSize},
                                      render::kNoUiSprite, m_page);
        tree.control(m_marketPlus).text = "+";
    }

    void HousePanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void HousePanel::apply(UiTree& tree, const data::LocalizedTexts& texts, const HousePanelModel* model,
                           int flagFrame) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        Control& flag = tree.control(m_flag);
        flag.sprite = tree.assets().atlas.flag(flagFrame);
        flag.teamColor = model->teamColor;
        flag.hint = ownerHint(texts, model->ownerName);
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
        Control& delivery = tree.control(m_delivery);
        delivery.visible = model->delivery.has_value() && !confirm;
        if (model->delivery) {
            delivery.sprite = iconOf(tree, kDeliveryIcons[std::min<std::size_t>(*model->delivery, 2)]);
            delivery.hint = texts.text(kDeliveryHintText);
        }
        const bool woodcutter = model->woodcutter.has_value() && !confirm && !model->site;
        const std::size_t woodcutterChosen =
            woodcutter ? std::min<std::size_t>(model->woodcutter->mode, 2) : 0;
        Control& modeButton = tree.control(m_woodcutterMode);
        modeButton.visible = woodcutter;
        if (woodcutter) {
            modeButton.sprite = iconOf(tree, kWoodcutterIcons[woodcutterChosen]);
            modeButton.hint = texts.text(kWoodcutterTexts[woodcutterChosen]);
        }
        for (std::size_t i = 0; i < m_woodcutterEntries.size(); ++i) {
            Control& entry = tree.control(m_woodcutterEntries[i]);
            entry.visible = woodcutter;
            entry.down = i == woodcutterChosen;
            if (woodcutter) {
                tree.control(m_woodcutterLabels[i]).text = texts.text(kWoodcutterTexts[i]);
            }
        }
        if (site) {
            tree.control(m_woodIcon).sprite = iconOf(tree, kWoodIcon);
            tree.control(m_stoneIcon).sprite = iconOf(tree, kStoneIcon);
            tree.control(m_siteLabel).text = model->site->label;
            tree.control(m_woodCount).text = model->site->wood;
            tree.control(m_stoneCount).text = model->site->stone;
        }
        const bool school = model->school.has_value() && !confirm && !model->site;
        for (const ControlId id : {m_schoolName, m_schoolPrevious, m_schoolTrain, m_schoolNext,
                                   m_schoolTrainee, m_schoolProgress}) {
            tree.control(id).visible = school;
        }
        for (const ControlId id : m_schoolWaiting) {
            tree.control(id).visible = school;
        }
        for (std::size_t i = 0; i < m_schoolScrolls.size(); ++i) {
            Control& scroll = tree.control(m_schoolScrolls[i]);
            scroll.visible = school && model->school->scrolls[i] > 0;
            scroll.enabled =
                i == 1; // the side scrolls are disabled in Remake: drawn at a third of the brightness
            if (scroll.visible) {
                scroll.sprite = iconOf(tree, model->school->scrolls[i]);
                scroll.teamColor = model->teamColor;
            }
        }
        if (school) {
            tree.control(m_schoolName).text = model->school->unitName;
            Control& previous = tree.control(m_schoolPrevious);
            previous.enabled = model->school->canPrevious;
            previous.hint = texts.text(kSchoolPreviousHintText);
            Control& train = tree.control(m_schoolTrain);
            train.enabled = model->school->canTrain;
            train.hint = texts.text(kSchoolTrainHintText);
            Control& next = tree.control(m_schoolNext);
            next.enabled = model->school->canNext;
            next.hint = texts.text(kSchoolNextHintText);
            Control& trainee = tree.control(m_schoolTrainee);
            trainee.sprite = iconOf(tree, model->school->traineeIcon > 0 ? model->school->traineeIcon
                                                                         : kSchoolNoTraineeIcon);
            trainee.teamColor = model->teamColor;
            trainee.hint = texts.text(kSchoolTraineeHintText);
            tree.control(m_schoolProgress).percent = model->school->progress;
            for (std::size_t i = 0; i < m_schoolWaiting.size(); ++i) {
                Control& waiting = tree.control(m_schoolWaiting[i]);
                waiting.sprite = iconOf(tree, model->school->waitingIcons[i]);
                waiting.teamColor = model->teamColor;
                waiting.hint = model->school->waitingHints[i];
            }
        }
        const bool barracks = model->barracks.has_value() && !confirm && !model->site;
        for (const ControlId id : {m_barracksName, m_barracksPrevious, m_barracksEquip, m_barracksNext}) {
            tree.control(id).visible = barracks;
        }
        for (std::size_t i = 0; i < m_barracksScrolls.size(); ++i) {
            Control& scroll = tree.control(m_barracksScrolls[i]);
            scroll.visible = barracks && model->barracks->scrolls[i] > 0;
            scroll.enabled = i == 1;
            if (scroll.visible) {
                scroll.sprite = iconOf(tree, model->barracks->scrolls[i]);
                scroll.teamColor = model->teamColor;
            }
        }
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            const Cell& cell = m_barracksWares[i];
            const bool used = barracks && i < model->barracks->wares.size();
            tree.control(cell.panel).visible = used;
            if (used) {
                const BarracksWare& data = model->barracks->wares[i];
                tree.control(cell.bevel).hint = data.hint;
                tree.control(cell.bevel).down = data.pressed;
                tree.control(cell.image).sprite = iconOf(tree, data.icon);
                tree.control(cell.label).text = data.counter;
                tree.control(cell.refused).visible = data.notAccept;
                tree.control(cell.noTakeOut).visible = data.notTakeOut;
                m_barracksWareIds[i] = data.ware;
            }
        }
        tree.control(m_barracksRecruitCell.panel).visible = barracks;
        if (barracks) {
            const BarracksPage& page = *model->barracks;
            tree.control(m_barracksName).text = page.unitName;
            Control& previous = tree.control(m_barracksPrevious);
            previous.enabled = page.canPrevious;
            previous.hint = texts.text(kBarracksPreviousHintText);
            Control& equip = tree.control(m_barracksEquip);
            equip.enabled = page.canEquip;
            equip.hint = texts.text(kBarracksEquipHintText);
            Control& next = tree.control(m_barracksNext);
            next.enabled = page.canNext;
            next.hint = texts.text(kBarracksNextHintText);
            tree.control(m_barracksRecruitCell.bevel).hint = page.recruitHint;
            Control& recruit = tree.control(m_barracksRecruitCell.image);
            recruit.sprite = iconOf(tree, page.recruitIcon);
            recruit.teamColor = model->teamColor;
            tree.control(m_barracksRecruitCell.label).text = page.recruitCounter;
            tree.control(m_barracksRecruitCell.refused).visible = page.recruitRefused;
        }
        const bool market = model->market.has_value() && !confirm && !model->site;
        for (const ControlId id : {m_marketFromRatio, m_marketToRatio, m_marketFromAmount, m_marketToAmount,
                                   m_marketMinus, m_marketPlus}) {
            tree.control(id).visible = market;
        }
        for (std::size_t i = 0; i < m_marketWares.size(); ++i) {
            const Cell& cell = m_marketWares[i];
            const bool used = market && i < model->market->cells.size();
            tree.control(cell.panel).visible = used;
            if (used) {
                const StoreCell& data = model->market->cells[i];
                const bool chosen = static_cast<std::int32_t>(i) == model->market->from ||
                                    static_cast<std::int32_t>(i) == model->market->to;
                tree.control(cell.bevel).hint = data.hint;
                tree.control(cell.bevel).enabled = !model->market->locked || chosen;
                tree.control(cell.image).sprite = iconOf(tree, data.icon);
                tree.control(cell.label).text = data.counter;
            }
        }
        const auto applyFrame = [&](ControlId frame, std::int32_t ware) {
            Control& control = tree.control(frame);
            control.visible = market && ware >= 0 && static_cast<std::size_t>(ware) < m_marketWares.size();
            if (control.visible) {
                const Box& cell = tree.control(m_marketWares[static_cast<std::size_t>(ware)].panel).box;
                control.box = Box{cell.x, cell.y, kMarketCellWidth, kMarketFrameHeight};
            }
        };
        const auto applySlot = [&](const Cell& slot, std::int32_t icon, const std::string& counter,
                                   std::uint32_t hintText) {
            tree.control(slot.panel).visible = market;
            tree.control(slot.bevel).hint = texts.text(hintText);
            tree.control(slot.image).sprite = iconOf(tree, icon);
            tree.control(slot.label).text = counter;
        };
        applyFrame(m_marketFromFrame, market ? model->market->from : -1);
        applyFrame(m_marketToFrame, market ? model->market->to : -1);
        applySlot(m_marketFromSlot, market ? model->market->fromIcon : 0,
                  market ? model->market->fromCounter : std::string(), kMarketFromHintText);
        applySlot(m_marketToSlot, market ? model->market->toIcon : 0,
                  market ? model->market->toCounter : std::string(), kMarketToHintText);
        if (market) {
            const MarketPage& page = *model->market;
            tree.control(m_marketFromRatio).text = page.fromRatio;
            tree.control(m_marketToRatio).text = page.toRatio;
            tree.control(m_marketFromAmount).text = page.fromAmount;
            tree.control(m_marketToAmount).text = page.toAmount;
            Control& minus = tree.control(m_marketMinus);
            minus.enabled = page.canAmount;
            minus.hint = texts.text(kMarketMinusHintText);
            Control& plus = tree.control(m_marketPlus);
            plus.enabled = page.canAmount;
            plus.hint = texts.text(kMarketPlusHintText);
        }
        const bool store = !model->store.empty() || market;
        Control& worker = tree.control(m_worker);
        const bool closeButton = model->closedForWorker.has_value() && !confirm && !model->site;
        worker.visible = (model->site || !store) && model->workerIcon > 0 && !closeButton;
        const std::int32_t shownIcon = model->hungryIcon > 0 ? model->hungryIcon : model->workerIcon;
        worker.sprite = iconOf(tree, shownIcon);
        worker.enabled = model->hasWorker && model->hungryIcon == 0;
        Control& closeWorker = tree.control(m_closeWorker);
        closeWorker.visible = closeButton;
        tree.control(m_closedMark).visible = closeButton && *model->closedForWorker;
        if (closeButton) {
            closeWorker.sprite = iconOf(tree, shownIcon);
            closeWorker.teamColor = model->teamColor;
            // D9: grey while closed and while open without a worker; hungry greys it too (the click stays).
            closeWorker.imageEnabled = !*model->closedForWorker && model->hasWorker && model->hungryIcon == 0;
            closeWorker.hint = model->workerHint;
        }
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            const Line& line = m_lines[i];
            const bool used = !confirm && !model->site && !store && i < model->lines.size();
            tree.control(line.panel).visible = used;
            m_lineWares[i] = used && !model->lines[i].caption ? model->lines[i].ware : -1;
            if (used) {
                applyLine(tree, line, model->lines[i], static_cast<int>(i));
                if (school) {
                    tree.control(line.panel).box.y = i == 0 ? kSchoolCaptionY : kSchoolGoldY;
                }
                if (woodcutter) {
                    tree.control(line.panel).box.y += kWoodcutterLineShift;
                }
            }
        }
        std::size_t shown = 0;
        for (std::size_t slot = 0; slot < m_orders.size(); ++slot) {
            const OrderRow& row = m_orders[slot];
            const HouseOrderRow& data = model->orders[slot];
            const bool used = data.visible && !confirm && !model->site && !store;
            tree.control(row.panel).visible = used;
            if (used) {
                tree.control(row.panel).box.y =
                    kCommonTop + kLineBase + static_cast<int>(model->orderLine + shown++) * kLineHeight;
                tree.control(row.number).text = std::to_string(data.order);
                fillRow(tree, row.ware, data.title, data.icon, data.count);
            }
        }
        const bool costs = !model->costsCaption.empty() && !confirm && !model->site && !store;
        tree.control(m_costsCaption).visible = costs;
        if (costs) {
            Control& caption = tree.control(m_costsCaption);
            caption.text = model->costsCaption;
            caption.textColor = kWhite;
            caption.box =
                Box{0,
                    kCommonTop + kLineBase + static_cast<int>(model->orderLine + shown) * kLineHeight +
                        kCostCaptionOffset,
                    kPageWidth, 15};
        }
        const bool exhausted = !model->exhaustedText.empty() && !confirm && !model->site && !store;
        tree.control(m_exhausted).visible = exhausted;
        if (exhausted) {
            Control& label = tree.control(m_exhausted);
            label.text = model->exhaustedText;
            label.textColor = kWhite;
            label.box =
                Box{0,
                    kCommonTop + kLineBase + static_cast<int>(model->lines.size() + shown) * kLineHeight +
                        kExhaustedOffset + (woodcutter ? kWoodcutterLineShift : 0),
                    kPageWidth, kExhaustedHeight};
        }
        for (std::size_t slot = 0; slot < m_costs.size(); ++slot) {
            const CostRow& row = m_costs[slot];
            const HouseCostRow& data = model->costs[slot];
            const bool used = costs && data.visible;
            tree.control(row.panel).visible = used;
            if (used) {
                tree.control(row.panel).box.y =
                    kCommonTop + kLineBase +
                    static_cast<int>(model->orderLine + shown + 1 + slot) * kLineHeight -
                    2 * static_cast<int>(slot + 1) - kCostRowLift;
                tree.control(row.bevel).hint = data.title;
                tree.control(row.label).text = data.title;
                for (std::size_t i = 0; i < row.icons.size(); ++i) {
                    Control& icon = tree.control(row.icons[i]);
                    icon.visible = data.icons[i] > 0;
                    icon.sprite = iconOf(tree, data.icons[i]);
                }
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
                tree.control(cell.refused).visible = data.notAccept;
                tree.control(cell.noTakeOut).visible = data.notTakeOut;
            }
        }
    }

    std::optional<HousePanelAction> HousePanel::actionOf(const UiClick& click) const {
        if (click.control == m_repair) {
            return HousePanelAction{HouseAction::ToggleRepair};
        }
        if (click.control == m_delivery) {
            return HousePanelAction{HouseAction::CycleDelivery};
        }
        if (click.control == m_closeWorker) {
            return HousePanelAction{HouseAction::ToggleClosed};
        }
        if (click.control == m_woodcutterMode) {
            return HousePanelAction{HouseAction::CycleWoodcutter};
        }
        for (std::size_t i = 0; i < m_woodcutterEntries.size(); ++i) {
            if (click.control == m_woodcutterEntries[i]) {
                return HousePanelAction{HouseAction::WoodcutterMode, static_cast<std::uint8_t>(i)};
            }
        }
        if (click.control == m_destroy) {
            return HousePanelAction{HouseAction::ConfirmDemolish};
        }
        if (click.control == m_cancel) {
            return HousePanelAction{HouseAction::CancelDemolish};
        }
        if (click.control == m_schoolPrevious) {
            return HousePanelAction{HouseAction::SchoolPrevious};
        }
        if (click.control == m_schoolTrain) {
            return HousePanelAction{HouseAction::SchoolTrain};
        }
        if (click.control == m_schoolNext) {
            return HousePanelAction{HouseAction::SchoolNext};
        }
        if (click.control == m_barracksPrevious) {
            return HousePanelAction{HouseAction::BarracksPrevious};
        }
        if (click.control == m_barracksEquip) {
            return HousePanelAction{HouseAction::BarracksEquip};
        }
        if (click.control == m_barracksNext) {
            return HousePanelAction{HouseAction::BarracksNext};
        }
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            if (click.control == m_barracksWares[i].bevel) {
                return HousePanelAction{HouseAction::BarracksWare, m_barracksWareIds[i]};
            }
        }
        if (click.control == m_barracksRecruitCell.bevel) {
            return HousePanelAction{HouseAction::BarracksRecruit};
        }
        if (click.control == m_schoolTrainee) {
            return HousePanelAction{HouseAction::SchoolSlot, 0};
        }
        for (std::size_t i = 0; i < m_schoolWaiting.size(); ++i) {
            if (click.control == m_schoolWaiting[i]) {
                return HousePanelAction{HouseAction::SchoolSlot, static_cast<std::uint8_t>(i + 1)};
            }
        }
        if (click.control == m_marketMinus) {
            return HousePanelAction{HouseAction::MarketMinus};
        }
        if (click.control == m_marketPlus) {
            return HousePanelAction{HouseAction::MarketPlus};
        }
        for (std::size_t ware = 0; ware < m_marketWares.size(); ++ware) {
            if (click.control == m_marketWares[ware].bevel) {
                return HousePanelAction{HouseAction::MarketWare, static_cast<std::uint8_t>(ware)};
            }
        }
        for (std::size_t ware = 0; ware < m_cells.size(); ++ware) {
            if (click.control == m_cells[ware].bevel) {
                return HousePanelAction{HouseAction::StoreWare, static_cast<std::uint8_t>(ware)};
            }
        }
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            if (m_lineWares[i] >= 0 && click.control == m_lines[i].bevel) {
                return HousePanelAction{HouseAction::InputWare, static_cast<std::uint8_t>(m_lineWares[i])};
            }
        }
        for (std::size_t slot = 0; slot < m_orders.size(); ++slot) {
            if (click.control == m_orders[slot].minus) {
                return HousePanelAction{HouseAction::OrderMinus, static_cast<std::uint8_t>(slot)};
            }
            if (click.control == m_orders[slot].plus) {
                return HousePanelAction{HouseAction::OrderPlus, static_cast<std::uint8_t>(slot)};
            }
        }
        return std::nullopt;
    }

    HousePanel::Line HousePanel::buildLine(UiTree& tree, ControlId parent, const Box& box) {
        Line line;
        line.panel = tree.addPanel(box, parent);
        tree.control(line.panel).visible = false;
        line.bevel = tree.addBevel({0, 0, box.width, box.height}, line.panel);
        line.label = tree.addLabel({}, {}, FontId::Grey, line.panel);
        // Controls draw in creation order, so the leftmost copy is created first and the rightmost lands
        // on top.
        for (std::size_t i = line.icons.size(); i-- > 0;) {
            const int x = box.width - kIconRight - static_cast<int>(i) * kIconSize;
            line.icons[i] = addIcon(tree, {x, 3, kIconSize, kIconSize}, line.panel);
        }
        line.refused = tree.addImage({box.width - kRefusedSize, 2, kRefusedSize, kRefusedSize},
                                     iconOf(tree, kRefusedIcon), line.panel);
        tree.control(line.refused).visible = false;
        return line;
    }

    void HousePanel::fillRow(UiTree& tree, const Line& line, const std::string& title, std::int32_t icon,
                             std::int32_t count) {
        tree.control(line.bevel).visible = true;
        tree.control(line.bevel).hint = title;
        Control& label = tree.control(line.label);
        label.text = title;
        label.font = FontId::Game;
        label.align = TextAlign::Left;
        label.textColor = kRowNameColor;
        label.box = Box{4, 3, tree.control(line.panel).box.width - 8, 15};
        for (std::size_t i = 0; i < line.icons.size(); ++i) {
            Control& control = tree.control(line.icons[i]);
            control.visible = static_cast<std::int32_t>(i) < count;
            control.sprite = iconOf(tree, icon);
        }
    }

    void HousePanel::applyLine(UiTree& tree, const Line& line, const HouseLine& data, int index) {
        tree.control(line.panel).box.y = kCommonTop + kLineBase + index * kLineHeight;
        if (!data.caption) {
            fillRow(tree, line, data.text, data.icon, data.count);
            tree.control(line.refused).visible = data.ware >= 0 && data.refused;
            return;
        }
        tree.control(line.refused).visible = false;
        tree.control(line.bevel).visible = false;
        tree.control(line.bevel).hint.clear();
        Control& label = tree.control(line.label);
        label.text = data.text;
        label.font = FontId::Grey;
        label.align = TextAlign::Center;
        label.textColor = kWhite;
        label.box = Box{0, kCaptionOffset, kPageWidth, 15};
        for (const ControlId icon : line.icons) {
            tree.control(icon).visible = false;
            tree.control(icon).sprite = iconOf(tree, data.icon);
        }
    }

}
