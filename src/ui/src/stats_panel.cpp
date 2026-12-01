#include <kr/ui/panel_kit.hpp>
#include <kr/ui/stats_panel.hpp>

#include <algorithm>
#include <string>

namespace kr::ui {

    namespace {

        constexpr int kLabelHeight = 14;
        constexpr int kQuantityLabelY = 16;
        constexpr int kQuantityInset = 2; // the quantity's right edge is 2 px left of the icon's

        std::string wipText(int count) {
            return count > 0 ? "+" + std::to_string(count) : std::string{};
        }

        std::string quantityText(int count) {
            return count > 0 ? std::to_string(count) : "-";
        }

        bool shortage(const StatsRow& row) {
            if (!row.checksShortage || row.units.empty()) {
                return false;
            }
            int open = 0;
            for (const StatsHouse& house : row.houses) {
                open += house.open;
            }
            return open > row.units.front().quantity + row.units.front().training;
        }

        int blockWidth(const StatsRow& row) {
            return static_cast<int>(row.houses.size()) * kStatsHouseWidth +
                   static_cast<int>(row.units.size()) * kStatsUnitWidth;
        }

    }

    std::vector<StatsSpot> packStatsBlocks(std::span<const int> widths, int pageWidth, int lines) {
        std::vector<StatsSpot> spots;
        spots.reserve(widths.size());
        int line = 0;
        int x = 0;
        for (std::size_t i = 0; i < widths.size(); ++i) {
            spots.push_back({line, x});
            x += widths[i] + kStatsPad;
            const int remainingBlocks = static_cast<int>(widths.size() - i - 1);
            const bool last = remainingBlocks == 0;
            const bool needNoCompacting = remainingBlocks <= lines - line - 1;
            const bool overflows = !last && x + widths[i + 1] > pageWidth;
            if (needNoCompacting || overflows) {
                ++line;
                x = 0;
            }
        }
        return spots;
    }

    StatsPanel::StatsPanel(UiTree& tree) {
        m_page = addPage(tree, {0, 0, kStatsPageWidth, kStatsPageHeight});
        for (ControlId& bevel : m_bevels) {
            bevel = tree.addBevel({}, m_page);
            tree.control(bevel).visible = false;
        }
        for (Cell& cell : m_cells) {
            cell.icon = addIcon(tree, {}, m_page);
            cell.wip = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Right);
            cell.quantity = tree.addLabel({}, {}, FontId::Grey, m_page, TextAlign::Right);
            for (const ControlId id : {cell.icon, cell.wip, cell.quantity}) {
                tree.control(id).visible = false;
            }
        }
        m_showButton = tree.addFlatButton(
            {kStatsPageWidth - kStatsShowSize, 2 * kStatsLineHeight, kStatsShowSize, kStatsShowSize},
            tree.gui(kStatsShowSprite), m_page);
    }

    void StatsPanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void StatsPanel::apply(UiTree& tree, const StatsPanelModel* model) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        std::vector<int> widths;
        for (const StatsRow& row : model->rows) {
            widths.push_back(blockWidth(row));
        }
        const std::vector<StatsSpot> spots = packStatsBlocks(widths, kStatsPageWidth, kStatsLines);

        std::size_t cellIndex = 0;
        const auto putCell = [&](int x, int y, int width, std::int32_t sprite, const std::string& hint,
                                 int wip, const std::string& quantity, std::uint32_t quantityColor,
                                 const std::optional<data::Rgb8>& tint, bool clickable) {
            if (cellIndex >= m_cells.size()) {
                return;
            }
            const Cell& cell = m_cells[cellIndex++];
            Control& icon = tree.control(cell.icon);
            icon.box = {x, y, width, kStatsBlockHeight};
            icon.sprite = tree.gui(sprite);
            icon.hint = hint;
            icon.teamColor = tint;
            icon.interactive = clickable; // hover lift and the click
            icon.visible = true;
            Control& top = tree.control(cell.wip);
            top.box = {x, y, width, kLabelHeight};
            top.text = wipText(wip);
            top.visible = true;
            Control& bottom = tree.control(cell.quantity);
            bottom.box = {x, y + kQuantityLabelY, width - kQuantityInset, kLabelHeight};
            bottom.text = quantity;
            bottom.textColor = quantityColor;
            bottom.visible = true;
        };

        for (std::size_t i = 0; i < m_bevels.size(); ++i) {
            Control& bevel = tree.control(m_bevels[i]);
            bevel.visible = i < model->rows.size();
            if (bevel.visible) {
                bevel.box = {spots[i].x, spots[i].line * kStatsLineHeight, widths[i], kStatsBlockHeight};
            }
        }
        for (std::size_t i = 0; i < model->rows.size() && i < m_bevels.size(); ++i) {
            const StatsRow& row = model->rows[i];
            const int y = spots[i].line * kStatsLineHeight;
            int x = spots[i].x;
            for (const StatsHouse& house : row.houses) {
                putCell(x, y, kStatsHouseWidth, house.icon, house.name, house.wip,
                        quantityText(house.quantity), kWhite, std::nullopt, house.quantity + house.wip > 0);
                x += kStatsHouseWidth;
            }
            const bool lacking = shortage(row);
            bool first = true;
            for (const StatsUnit& unit : row.units) {
                // The orange quantity reads 0, not the dash (ST7).
                const bool orange = lacking && first;
                putCell(x, y, kStatsUnitWidth, unit.icon, unit.name, unit.training,
                        orange ? "0" : quantityText(unit.quantity), orange ? kStatsShortageColor : kWhite,
                        model->teamColor, false);
                first = false;
                x += kStatsUnitWidth;
            }
        }
        for (; cellIndex < m_cells.size(); ++cellIndex) {
            for (const ControlId id :
                 {m_cells[cellIndex].icon, m_cells[cellIndex].wip, m_cells[cellIndex].quantity}) {
                tree.control(id).visible = false;
            }
        }
    }

    std::optional<std::uint8_t> StatsPanel::houseOf(const UiClick& click,
                                                    const StatsPanelModel& model) const {
        // Cells are handed out in apply's order: rows, then each row's houses and units.
        std::size_t cellIndex = 0;
        for (std::size_t i = 0; i < model.rows.size() && i < m_bevels.size(); ++i) {
            for (const StatsHouse& house : model.rows[i].houses) {
                if (cellIndex >= m_cells.size()) {
                    return std::nullopt;
                }
                if (m_cells[cellIndex++].icon == click.control) {
                    return house.quantity + house.wip > 0 ? std::optional<std::uint8_t>(house.type)
                                                          : std::nullopt;
                }
            }
            cellIndex += model.rows[i].units.size();
        }
        return std::nullopt;
    }

}
