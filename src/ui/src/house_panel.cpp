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
        constexpr std::uint32_t kLogoHintText = 1185; // "Go to selected house"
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
        // The woodcutter's mode button and the radio group of its three modes sit under the output line, at
        // 64 px below the common page's top and 9 px in from the page's left edge; the exhausted message
        // follows the group.
        constexpr int kWoodcutterControlsY = kCommonTop + 64;
        constexpr Box kWoodcutterModeBox{9, kWoodcutterControlsY, 32, 32};
        constexpr Box kWoodcutterRadioBox{47, kWoodcutterControlsY, 142, 48};
        constexpr int kWoodcutterExhaustedY = kWoodcutterControlsY + 48 + 5;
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
        // The chooser's buttons: previous, act (train or equip), next.
        constexpr std::array<std::int32_t, 3> kChooserIcons{35, 42, 36}; // GUI.rxx
        constexpr std::array<std::array<std::uint32_t, 3>, 2> kChooserHintTexts{
            {{151, 152, 150}, {147, 149, 148}}}; // the school's, the barracks'
        constexpr std::array<HouseAction, 3> kChooserActions{
            HouseAction::ChooserPrevious, HouseAction::ChooserAct, HouseAction::ChooserNext};
        constexpr std::size_t kSchoolChooser = 0;
        constexpr std::size_t kBarracksChooser = 1;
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
        constexpr int kBarracksIconX = 1;
        constexpr int kBarracksIconY = 1 - kCellIconLift; // the icon rises over the counter
        constexpr int kBarracksCounterY = 25;             // H/2 + 4 + the caption offset 2 of the cell
        constexpr Box kBarracksRecruitBox{155, kBarracksTop + 50, kBarracksWareWidth, kBarracksWareHeight};
        constexpr Box kBarracksRefusedBox{16, 0, 12, 12}; // the red triangle of a refused cell (D8)
        constexpr Box kBarracksNameBox{0, kBarracksTop + 96, kPageWidth, 30};
        constexpr int kBarracksScrollY = kBarracksTop + 116;
        constexpr int kBarracksButtonY = kBarracksTop + 222;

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
        constexpr int kMarketIconY = -5; // the cell's texture offset 1 less the caption's rise of 6
        constexpr int kMarketFrameWidth = 2;
        constexpr std::int32_t kMarketNoWareIcon = 41; // a slot without a chosen ware: GUI.rxx question mark
        constexpr std::uint32_t kMarketFromFrameColor = 0xFF00B000U; // ABGR: dark green
        constexpr std::uint32_t kMarketToFrameColor = 0xFF0000B0U;   // dark red
        constexpr std::uint32_t kMarketFromHintText = 364;
        constexpr std::uint32_t kMarketToHintText = 365;
        constexpr std::uint32_t kMarketPlusHintText = 603;
        constexpr std::uint32_t kMarketMinusHintText = 604;
        constexpr std::uint32_t kOrderMinusHintText = 145;
        constexpr std::uint32_t kOrderPlusHintText = 146;

        // The editor's controls: the health steps over the bar, the amount row under the cells.
        constexpr Box kHealthMinusBox{120, 32, 27, 18};
        constexpr Box kHealthPlusBox{148, 32, 27, 18};
        // A stock row is an order row with more room for the number: a house may hold five digits of a ware.
        constexpr Box kStockMinusBox{0, 1, 18, 19};
        constexpr Box kStockNumberBox{18, 4, 36, 15};
        constexpr Box kStockPlusBox{54, 1, 18, 19};
        constexpr Box kStockWareBox{74, 0, 106, kRowHeight};
        constexpr int kStorePickY = kCellsTop + 5 * 42 + 40;
        constexpr int kBarracksPickY = kCommonTop + 96;
        constexpr Box kFlagPointBox{20, kBarracksPickY + 48, 140, 30};
        constexpr std::uint32_t kPickFrameColor = 0xFFFFFFFFU;

        // Remake's IntToKStr(n, 1000): from a thousand on, whole thousands and a "k".
        std::string orderCountText(std::int32_t count) {
            return count < 1000 ? std::to_string(count) : std::to_string(count / 1000) + "k";
        }

        render::UiSpriteId iconOf(const UiTree& tree, std::int32_t number) {
            return number > 0 ? tree.gui(number) : render::kNoUiSprite;
        }

    }

    HousePanel::HousePanel(UiTree& tree, ControlId parent) {
        m_page = addSidePage(tree, kPageBox, parent);
        m_flag = tree.addImage(kFlagBox, render::kNoUiSprite, m_page);
        tree.control(m_flag).interactive = true; // the hint needs the pointer
        m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
        m_logo = addIcon(tree, kLogoBox, m_page); // before the bar: the bar overlaps it by 2 px, drawn on top
        tree.control(m_logo).interactive = true;  // hover lift and the click that centres the camera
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
        m_woodcutterMode = tree.addFlatButton(kWoodcutterModeBox, render::kNoUiSprite, m_page);
        m_woodcutterRadio = tree.addRadioGroup(kWoodcutterRadioBox, m_page);
        tree.control(m_woodcutterRadio).font = FontId::Grey;
        tree.control(m_woodcutterRadio).edgeAlpha = 1.0F;
        m_confirmLabel = tree.addLabel(kConfirmLabelBox, {}, FontId::Grey, m_page, TextAlign::Center);
        tree.control(m_confirmLabel).wrap = true;
        m_destroy = tree.addButton(kDestroyBox, render::kNoUiSprite, m_page);
        m_cancel = tree.addButton(kCancelBox, render::kNoUiSprite, m_page);
        const auto addChooser = [&tree, this](Chooser& chooser, const Box& nameBox, int scrollY,
                                              int buttonY) {
            chooser.name = tree.addLabel(nameBox, {}, FontId::Outline, m_page, TextAlign::Center);
            for (std::size_t i = 0; i < chooser.scrolls.size(); ++i) {
                chooser.scrolls[i] =
                    tree.addImage({kSchoolColumnX[i], scrollY, kSchoolScrollWidth, kSchoolScrollHeight},
                                  render::kNoUiSprite, m_page);
            }
            for (std::size_t i = 0; i < chooser.buttons.size(); ++i) {
                chooser.buttons[i] =
                    tree.addButton({kSchoolColumnX[i], buttonY, kSchoolScrollWidth, kSchoolButtonHeight},
                                   iconOf(tree, kChooserIcons[i]), m_page);
            }
        };
        addChooser(m_choosers[kSchoolChooser], kSchoolNameBox, kSchoolScrollY, kSchoolButtonY);
        m_schoolTrainee = tree.addButton(kSchoolTraineeBox, render::kNoUiSprite, m_page);
        m_schoolProgress = tree.addPercentBar(kSchoolProgressBox, m_page);
        for (std::size_t i = 0; i < m_schoolWaiting.size(); ++i) {
            m_schoolWaiting[i] = tree.addFlatButton({static_cast<int>(i) * kSchoolWaitingStep,
                                                     kSchoolWaitingY, kSchoolWaitingSize, kSchoolWaitingSize},
                                                    render::kNoUiSprite, m_page);
        }
        // A ware cell of the store, barracks or market page; the pages differ in the icon's place and in the
        // triangles (none at the market). A flat button: its bevel and hover veil lie under the icon and
        // the counter.
        const auto addCell = [&tree, this](const Box& box, int iconX, int iconY, const Box& refused) {
            Cell cell;
            cell.panel = tree.addPanel(box, m_page);
            tree.control(cell.panel).visible = false;
            cell.bevel = tree.addFlatButton({0, 0, box.width, box.height}, render::kNoUiSprite, cell.panel);
            cell.image = addIcon(tree, {iconX, iconY, box.width, box.height}, cell.panel);
            cell.label = tree.addLabel({0, box.height / 2 + 4, box.width, 14}, {}, FontId::Game, cell.panel,
                                       TextAlign::Center);
            if (refused.width > 0) {
                // No hint, so the triangle takes no pointer and clicks reach the cell under it.
                cell.refused = tree.addImage(refused, iconOf(tree, kRefusedIcon), cell.panel);
                cell.noTakeOut = tree.addImage(kNoTakeOutBox, iconOf(tree, kNoTakeOutIcon), cell.panel);
                tree.control(cell.noTakeOut).visible = false; // the recruit cell never shows it
            }
            return cell;
        };
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            const int column = static_cast<int>(i) % kBarracksWarePerRow;
            const int row = static_cast<int>(i) / kBarracksWarePerRow;
            m_barracksWares[i] = addCell({column * kBarracksWareX, kBarracksWareY + row * kBarracksWareStepY,
                                          kBarracksWareWidth, kBarracksWareHeight},
                                         kBarracksIconX, kBarracksIconY, kBarracksRefusedBox);
            tree.control(m_barracksWares[i].label).box.y = kBarracksCounterY;
        }
        m_barracksRecruitCell =
            addCell(kBarracksRecruitBox, kBarracksIconX, kBarracksIconY, kBarracksRefusedBox);
        tree.control(m_barracksRecruitCell.label).box.y = kBarracksCounterY;
        tree.control(m_barracksRecruitCell.bevel).down = true;
        addChooser(m_choosers[kBarracksChooser], kBarracksNameBox, kBarracksScrollY, kBarracksButtonY);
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
            for (const ControlId id : {row.minus, row.plus}) {
                tree.control(id).repeats = true;
                tree.control(id).wheels = true;
            }
            tree.control(row.ware.bevel).wheels = true;
        }
        m_costsCaption = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Center);
        tree.control(m_costsCaption).visible = false;
        m_exhausted = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Left);
        tree.control(m_exhausted).wrap = true;
        tree.control(m_exhausted).visible = false;
        for (CostRow& row : m_costs) {
            row.panel = tree.addPanel({0, 0, kPageWidth, kRowHeight}, m_page);
            tree.control(row.panel).visible = false;
            row.label = tree.addLabel({0, kCostNameTop, kPageWidth - kCostIconWidth, 15}, {}, FontId::Grey,
                                      row.panel, TextAlign::Left);
            tree.control(row.label).textColor = kWhite;
            for (std::size_t i = 0; i < row.icons.size(); ++i) {
                const int x = kPageWidth - static_cast<int>(row.icons.size() - i) * kCostIconWidth;
                row.icons[i] = addIcon(tree, {x, 0, kCostIconWidth, kRowHeight}, row.panel);
            }
        }
        for (std::size_t i = 0; i < m_cells.size(); ++i) {
            m_cells[i] = addCell(gridBox(kCellGrid, i), 0, -kCellIconLift, kRefusedBox);
        }
        // The market page. Its frames are drawn outlines: there is no sprite for them.
        const auto addMarketCell = [&addCell](const Box& box) { return addCell(box, 0, kMarketIconY, {}); };
        for (std::size_t i = 0; i < m_marketWares.size(); ++i) {
            const int column = static_cast<int>(i) % kMarketPerRow;
            const int row = static_cast<int>(i) / kMarketPerRow;
            m_marketWares[i] =
                addMarketCell({column * kMarketCellStepX, kMarketCellsTop + row * kMarketCellStepY,
                               kMarketCellWidth, kMarketCellHeight});
        }
        m_marketFromFrame = tree.addFrame({0, 0, kMarketCellWidth, kMarketFrameHeight}, m_page);
        tree.control(m_marketFromFrame).frameColor = kMarketFromFrameColor;
        tree.control(m_marketFromFrame).frameWidth = kMarketFrameWidth;
        tree.control(m_marketFromFrame).visible = false;
        m_marketToFrame = tree.addFrame({0, 0, kMarketCellWidth, kMarketFrameHeight}, m_page);
        tree.control(m_marketToFrame).frameColor = kMarketToFrameColor;
        tree.control(m_marketToFrame).frameWidth = kMarketFrameWidth;
        tree.control(m_marketToFrame).visible = false;
        m_marketFromRatio =
            tree.addLabel({0, kMarketRatioY, kPageWidth / 2, 15}, {}, FontId::Grey, m_page, TextAlign::Left);
        m_marketToRatio = tree.addLabel({kPageWidth / 2, kMarketRatioY, kPageWidth / 2, 15}, {}, FontId::Grey,
                                        m_page, TextAlign::Right);
        m_marketFromSlot = addMarketCell({0, kMarketSlotY, kMarketSlotWidth, kMarketSlotHeight});
        m_marketToSlot =
            addMarketCell({kMarketSlotRightX, kMarketSlotY, kMarketSlotWidth, kMarketSlotHeight});
        const auto addSlotFrame = [&tree, this](int x, std::uint32_t color) {
            const ControlId frame =
                tree.addFrame({x, kMarketSlotY, kMarketSlotWidth, kMarketSlotHeight}, m_page);
            tree.control(frame).frameColor = color;
            tree.control(frame).frameWidth = kMarketFrameWidth;
            tree.control(frame).visible = false;
            return frame;
        };
        m_marketFromSlotFrame = addSlotFrame(0, kMarketFromFrameColor);
        m_marketToSlotFrame = addSlotFrame(kMarketSlotRightX, kMarketToFrameColor);
        const auto addAmount = [&tree, this](int centre) {
            return tree.addLabel({centre - kMarketAmountWidth / 2, kMarketButtonY, kMarketAmountWidth, 15},
                                 {}, FontId::Grey, m_page, TextAlign::Center);
        };
        m_marketFromAmount = addAmount(kMarketAmountCentres[0]);
        m_marketToAmount = addAmount(kMarketAmountCentres[1]);
        m_marketMinus = tree.addButton({70, kMarketButtonY, kMarketButtonSize, kMarketButtonSize},
                                       render::kNoUiSprite, m_page);
        tree.control(m_marketMinus).text = "-";
        m_marketPlus = tree.addButton({90, kMarketButtonY, kMarketButtonSize, kMarketButtonSize},
                                      render::kNoUiSprite, m_page);
        tree.control(m_marketPlus).text = "+";

        const auto addStep = [&tree](const Box& box, const char* sign, ControlId parentId) {
            const ControlId id = tree.addButton(box, render::kNoUiSprite, parentId);
            tree.control(id).text = sign;
            return id;
        };
        m_healthSteps = {addStep(kHealthMinusBox, "-", m_page), addStep(kHealthPlusBox, "+", m_page)};
        for (OrderRow& row : m_stockRows) {
            row.panel = tree.addPanel({0, 0, kPageWidth, kRowHeight}, m_page);
            tree.control(row.panel).visible = false;
            row.minus = addStep(kStockMinusBox, "-", row.panel);
            row.plus = addStep(kStockPlusBox, "+", row.panel);
            row.number = tree.addLabel(kStockNumberBox, {}, FontId::Grey, row.panel, TextAlign::Center);
            row.ware = buildLine(tree, row.panel, kStockWareBox);
        }
        m_pickFrame = tree.addFrame({}, m_page);
        tree.control(m_pickFrame).frameColor = kPickFrameColor;
        tree.control(m_pickFrame).frameWidth = kMarketFrameWidth;
        m_pickTitle = tree.addLabel({0, 0, kPageWidth, 15}, {}, FontId::Grey, m_page, TextAlign::Center);
        m_pickNumber = tree.addLabel({60, 0, 60, 15}, {}, FontId::Grey, m_page, TextAlign::Center);
        m_pickSteps = {addStep({30, 0, 28, 20}, "-", m_page), addStep({122, 0, 28, 20}, "+", m_page)};
        m_flagButton = tree.addButton(kFlagPointBox, render::kNoUiSprite, m_page);
        for (const ControlId id : {m_healthSteps.minus, m_healthSteps.plus, m_pickFrame, m_pickTitle,
                                   m_pickNumber, m_pickSteps.minus, m_pickSteps.plus, m_flagButton}) {
            tree.control(id).visible = false;
        }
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
        Control& logo = tree.control(m_logo);
        logo.sprite = iconOf(tree, model->logoIcon);
        logo.hint = texts.text(kLogoHintText);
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
            repair.enabled = model->repairEnabled;
        }
        Control& delivery = tree.control(m_delivery);
        delivery.visible = model->delivery.has_value() && !confirm;
        if (model->delivery) {
            delivery.enabled = model->deliveryEnabled;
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
        }
        tree.control(m_woodcutterRadio).visible = woodcutter;
        if (woodcutter) {
            tree.setRadioItems(m_woodcutterRadio,
                               {texts.text(kWoodcutterTexts[0]), texts.text(kWoodcutterTexts[1]),
                                texts.text(kWoodcutterTexts[2])});
            tree.setRadioSelected(m_woodcutterRadio, static_cast<int>(woodcutterChosen));
        }
        if (site) {
            tree.control(m_woodIcon).sprite = iconOf(tree, kWoodIcon);
            tree.control(m_stoneIcon).sprite = iconOf(tree, kStoneIcon);
            tree.control(m_siteLabel).text = model->site->label;
            tree.control(m_woodCount).text = model->site->wood;
            tree.control(m_stoneCount).text = model->site->stone;
        }
        // The chooser of the school or the barracks; no page hides it.
        const auto applyChooser = [&](std::size_t index, const UnitChooser* page) {
            const Chooser& controls = m_choosers[index];
            const bool shown = page != nullptr;
            tree.control(controls.name).visible = shown;
            for (std::size_t i = 0; i < controls.scrolls.size(); ++i) {
                Control& scroll = tree.control(controls.scrolls[i]);
                scroll.visible = shown && page->scrolls[i] > 0;
                // Only the middle scroll, the chosen unit, is lit; disabled ones are drawn at a third of the
                // brightness.
                scroll.enabled = i == 1 && shown && !page->locked;
                if (scroll.visible) {
                    scroll.sprite = iconOf(tree, page->scrolls[i]);
                    scroll.teamColor = model->teamColor;
                }
            }
            for (std::size_t i = 0; i < controls.buttons.size(); ++i) {
                Control& button = tree.control(controls.buttons[i]);
                button.visible = shown;
                if (shown) {
                    button.enabled = i == 0 ? page->canPrevious : i == 1 ? page->canAct : page->canNext;
                    button.hint = texts.text(kChooserHintTexts[index][i]);
                }
            }
            if (shown) {
                tree.control(controls.name).text = page->unitName;
            }
        };
        const bool school = model->school.has_value() && !confirm && !model->site;
        applyChooser(kSchoolChooser, school ? &model->school->chooser : nullptr);
        for (const ControlId id : {m_schoolTrainee, m_schoolProgress}) {
            tree.control(id).visible = school;
        }
        for (const ControlId id : m_schoolWaiting) {
            tree.control(id).visible = school;
        }
        if (school) {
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
        applyChooser(kBarracksChooser,
                     barracks && model->barracks->training ? &model->barracks->chooser : nullptr);
        // A ware cell: the market has no triangles.
        const auto applyCell = [&tree](const Cell& cell, const WareCell& data) {
            tree.control(cell.bevel).hint = data.hint;
            tree.control(cell.bevel).down = data.pressed;
            tree.control(cell.image).sprite = iconOf(tree, data.icon);
            tree.control(cell.label).text = data.counter;
            if (cell.refused != kNoControl) {
                tree.control(cell.refused).visible = data.notAccept;
                tree.control(cell.noTakeOut).visible = data.notTakeOut;
            }
        };
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            const bool used = barracks && i < model->barracks->wares.size();
            tree.control(m_barracksWares[i].panel).visible = used;
            if (used) {
                applyCell(m_barracksWares[i], model->barracks->wares[i]);
                m_barracksWareIds[i] = model->barracks->wares[i].ware;
            }
        }
        tree.control(m_barracksRecruitCell.panel).visible = barracks;
        if (barracks) {
            const BarracksPage& page = *model->barracks;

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
                const bool chosen = static_cast<std::int32_t>(i) == model->market->from ||
                                    static_cast<std::int32_t>(i) == model->market->to;
                applyCell(cell, model->market->cells[i]);
                tree.control(cell.bevel).enabled =
                    !model->market->cells[i].blocked && (!model->market->locked || chosen);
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
            tree.control(slot.image).sprite = iconOf(tree, icon > 0 ? icon : kMarketNoWareIcon);
            tree.control(slot.label).text = counter;
        };
        tree.control(m_marketFromSlotFrame).visible = market;
        tree.control(m_marketToSlotFrame).visible = market;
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
        worker.sprite = iconOf(tree, model->workerIcon); // only the button takes the hungry worker's inn icon
        worker.teamColor = model->teamColor;
        worker.hint = model->workerName;
        worker.enabled =
            true; // the image is never greyed: a barracks shows its recruit with no worker inside
        Control& closeWorker = tree.control(m_closeWorker);
        closeWorker.visible = closeButton;
        tree.control(m_closedMark).visible = closeButton && *model->closedForWorker;
        if (closeButton) {
            closeWorker.sprite = iconOf(tree, shownIcon);
            closeWorker.teamColor = model->teamColor;
            // D9: the icon is grey while closed and while open without a worker; a hungry worker only
            // disables the button, which dims it under the overlay at full brightness.
            closeWorker.imageEnabled = !*model->closedForWorker && model->hasWorker;
            closeWorker.enabled = model->workerButtonEnabled;
            closeWorker.hint = model->workerHint;
        }
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            const Line& line = m_lines[i];
            const bool listed = !confirm && !model->site && !store && i < model->lines.size();
            const bool stepped = listed && model->lines[i].stock.has_value();
            const bool used = listed && !stepped;
            tree.control(line.panel).visible = used;
            const OrderRow& stockRow = m_stockRows[i];
            tree.control(stockRow.panel).visible = stepped;
            if (stepped) {
                const HouseLine& data = model->lines[i];
                tree.control(stockRow.panel).box.y =
                    kCommonTop + kLineBase + static_cast<int>(i) * kLineHeight;
                tree.control(stockRow.number).text = std::to_string(*data.stock);
                tree.control(stockRow.ware.panel).visible = true;
                // No ware icons: they would cover the name in so narrow a row, and the number says it all.
                fillRow(tree, stockRow.ware, data.text, data.icon, 0);
            }
            m_lineWares[i] = used && !model->lines[i].caption ? model->lines[i].ware : -1;
            if (used) {
                applyLine(tree, line, model->lines[i], static_cast<int>(i));
                if (school) {
                    tree.control(line.panel).box.y = i == 0 ? kSchoolCaptionY : kSchoolGoldY;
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
                tree.control(row.number).text = orderCountText(data.order);
                tree.control(row.minus).hint = texts.text(kOrderMinusHintText);
                tree.control(row.plus).hint = texts.text(kOrderPlusHintText);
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
            label.box = Box{0,
                            woodcutter ? kWoodcutterExhaustedY
                                       : kCommonTop + kLineBase +
                                             static_cast<int>(model->lines.size() + shown) * kLineHeight +
                                             kExhaustedOffset,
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
                applyCell(cell, model->store[i]);
            }
        }
        for (const ControlId id : {m_healthSteps.minus, m_healthSteps.plus}) {
            tree.control(id).visible = model->healthSteps;
        }
        const bool picking = model->pick.has_value();
        for (const ControlId id :
             {m_pickFrame, m_pickTitle, m_pickNumber, m_pickSteps.minus, m_pickSteps.plus}) {
            tree.control(id).visible = picking;
        }
        if (picking) {
            const HousePick& pick = *model->pick;
            const Cell* chosen = &m_barracksRecruitCell;
            if (pick.ware && !model->store.empty() && *pick.ware < m_cells.size()) {
                chosen = &m_cells[*pick.ware];
            } else if (pick.ware && barracks) {
                for (std::size_t i = 0; i < model->barracks->wares.size(); ++i) {
                    if (model->barracks->wares[i].ware == *pick.ware) {
                        chosen = &m_barracksWares[i];
                    }
                }
            }
            tree.control(m_pickFrame).box = tree.control(chosen->panel).box;
            const int y = barracks ? kBarracksPickY : kStorePickY;
            Control& title = tree.control(m_pickTitle);
            title.text = pick.title;
            title.box.y = y;
            Control& number = tree.control(m_pickNumber);
            number.text = std::to_string(pick.amount);
            number.box.y = y + 21;
            tree.control(m_pickSteps.minus).box.y = y + 18;
            tree.control(m_pickSteps.plus).box.y = y + 18;
        }
        Control& flagPoint = tree.control(m_flagButton);
        flagPoint.visible = model->flagButton.has_value();
        if (model->flagButton) {
            flagPoint.text = model->flagText;
            flagPoint.down = *model->flagButton;
        }
    }

    std::optional<HousePanelAction> HousePanel::radioActionOf(const UiRadioChange& change) const {
        if (change.control == m_woodcutterRadio && change.index >= 0) {
            return HousePanelAction{HouseAction::WoodcutterMode, static_cast<std::uint8_t>(change.index)};
        }
        return std::nullopt;
    }

    std::optional<HousePanelAction> HousePanel::wheelActionOf(const UiWheel& wheel) const {
        for (std::size_t slot = 0; slot < m_orders.size(); ++slot) {
            const OrderRow& row = m_orders[slot];
            if (wheel.control == row.minus || wheel.control == row.plus || wheel.control == row.ware.bevel) {
                return HousePanelAction{HouseAction::OrderPlus, static_cast<std::uint8_t>(slot)};
            }
        }
        return std::nullopt;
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
        if (click.control == m_flagButton) {
            return HousePanelAction{HouseAction::FlagPoint};
        }
        if (click.control == m_logo) {
            return HousePanelAction{HouseAction::CentreHouse};
        }
        if (click.control == m_woodcutterMode) {
            return HousePanelAction{HouseAction::CycleWoodcutter};
        }
        if (click.control == m_destroy) {
            return HousePanelAction{HouseAction::ConfirmDemolish};
        }
        if (click.control == m_cancel) {
            return HousePanelAction{HouseAction::CancelDemolish};
        }
        for (std::size_t chooser = 0; chooser < m_choosers.size(); ++chooser) {
            for (std::size_t i = 0; i < kChooserActions.size(); ++i) {
                if (click.control == m_choosers[chooser].buttons[i]) {
                    return HousePanelAction{kChooserActions[i], static_cast<std::uint8_t>(chooser)};
                }
            }
        }
        for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
            if (click.control == m_barracksWares[i].bevel) {
                return HousePanelAction{HouseAction::WareCell, m_barracksWareIds[i]};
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
                return HousePanelAction{HouseAction::WareCell, static_cast<std::uint8_t>(ware)};
            }
        }
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            if (m_lineWares[i] >= 0 && click.control == m_lines[i].toggle) {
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
        line.toggle = tree.addFlatButton({0, 0, box.width, box.height}, render::kNoUiSprite, line.panel);
        tree.control(line.toggle).visible = false;
        line.label = tree.addLabel({}, {}, FontId::Grey, line.panel);
        // Controls draw in creation order, so the leftmost copy is created first and the rightmost lands
        // on top.
        for (std::size_t i = line.icons.size(); i-- > 0;) {
            const int x = box.width - kIconRight - static_cast<int>(i) * kIconSize;
            line.icons[i] = addIcon(tree, {x, 3, kIconSize, kIconSize}, line.panel);
        }
        line.refused = tree.addImage({box.width - kRefusedSize, 0, kRefusedSize, kRefusedSize},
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
            // A row the player clicks is a flat button: its veil shows under the pointer.
            const bool clickable = data.ware >= 0;
            tree.control(line.bevel).visible = !clickable;
            tree.control(line.toggle).visible = clickable;
            tree.control(line.toggle).hint = data.text;
            tree.control(line.refused).visible = clickable && data.refused;
            return;
        }
        tree.control(line.refused).visible = false;
        tree.control(line.toggle).visible = false;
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
