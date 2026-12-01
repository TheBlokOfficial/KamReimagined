#include <kr/ui/panel_kit.hpp>
#include <kr/ui/stats_panel.hpp>

#include <algorithm>
#include <string>

namespace kr::ui {

    namespace {

        constexpr int kLabelHeight = 14;
        constexpr int kQuantityLabelY = 16;
        constexpr int kQuantityInset = 2;          // the quantity's right edge is 2 px left of the icon's
        constexpr std::int32_t kLockedSprite = 41; // GUI.rxx: the padlock of the build menu

        struct Tile {
            int x = 0;
            int width = 0;
            bool wide = false;
        };

        // The tiles of a row from its left edge: houses, then units. A wide tile is a block of its own, so a
        // pad separates it from either neighbour, as between any two blocks.
        std::vector<Tile> tilesOf(const StatsRow& row) {
            std::vector<Tile> tiles;
            const auto add = [&tiles](bool wide) {
                int x = 0;
                if (!tiles.empty()) {
                    const Tile& last = tiles.back();
                    x = last.x + last.width + (wide || last.wide ? kStatsPad : 0);
                }
                tiles.push_back({x, wide ? 2 * kStatsTileWidth : kStatsTileWidth, wide});
            };
            for (std::size_t i = 0; i < row.houses.size(); ++i) {
                add(false);
            }
            for (const StatsUnit& unit : row.units) {
                add(unit.idle.has_value());
            }
            return tiles;
        }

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

        int blockWidth(const std::vector<Tile>& tiles) {
            return tiles.empty() ? 0 : tiles.back().x + tiles.back().width;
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
        m_page = addSidePage(tree, {0, 0, kStatsPageWidth, kStatsPageHeight});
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
        m_showButton =
            tree.addFlatButton({kStatsPageWidth - kStatsShowSize, 0, kStatsShowSize, kStatsShowSize},
                               tree.gui(kStatsShowSprite), m_page);
    }

    void StatsPanel::place(UiTree& tree, int x, int y) const {
        placePage(tree, m_page, x, y);
    }

    void StatsPanel::apply(UiTree& tree, const StatsPanelModel* model) const {
        if (!showPage(tree, m_page, model != nullptr)) {
            return;
        }
        std::vector<std::vector<Tile>> tiles;
        std::vector<int> widths;
        for (const StatsRow& row : model->rows) {
            tiles.push_back(tilesOf(row));
            widths.push_back(blockWidth(tiles.back()));
        }
        const std::vector<StatsSpot> spots = packStatsBlocks(widths, kStatsPageWidth, kStatsLines);
        const auto lineY = [](int line) { return kSidePageTop + line * kStatsLineHeight; };
        tree.control(m_showButton).box.y = lineY(spots.empty() ? 0 : spots.back().line);

        std::size_t cellIndex = 0;
        const auto putCell = [&](int x, int y, int width, std::int32_t sprite, const std::string& hint,
                                 int wip, const std::string& quantity, std::uint32_t quantityColor,
                                 const std::optional<data::Rgb8>& tint, bool clickable, bool wide = false) {
            if (cellIndex >= m_cells.size()) {
                return;
            }
            const Cell& cell = m_cells[cellIndex++];
            Control& icon = tree.control(cell.icon);
            // A wide tile keeps its icon where a single tile draws it; the right half holds "idle/total",
            // starting right after the icon.
            const int iconWidth = wide ? kStatsTileWidth : width;
            icon.box = {x, y, iconWidth, kStatsBlockHeight};
            icon.sprite = tree.gui(sprite);
            icon.hint = hint;
            icon.teamColor = tint;
            icon.interactive = clickable; // hover lift and the click
            icon.visible = true;
            Control& top = tree.control(cell.wip);
            top.box = {x, y, iconWidth, kLabelHeight};
            top.text = wipText(wip);
            top.visible = true;
            Control& bottom = tree.control(cell.quantity);
            bottom.align = wide ? TextAlign::Left : TextAlign::Right;
            bottom.box = wide ? Box{x + iconWidth, y + kQuantityLabelY, width - iconWidth, kLabelHeight}
                              : Box{x, y + kQuantityLabelY, width - kQuantityInset, kLabelHeight};
            bottom.text = quantity;
            bottom.textColor = quantityColor;
            bottom.visible = true;
        };

        // One bevel per run of single tiles and one per wide tile.
        std::size_t bevelIndex = 0;
        for (std::size_t i = 0; i < model->rows.size(); ++i) {
            const int y = lineY(spots[i].line);
            for (std::size_t t = 0; t < tiles[i].size(); ++t) {
                const Tile& tile = tiles[i][t];
                const bool extends = t > 0 && !tile.wide && !tiles[i][t - 1].wide;
                if (extends) {
                    Control& bevel = tree.control(m_bevels[bevelIndex - 1]);
                    bevel.box.width = spots[i].x + tile.x + tile.width - bevel.box.x;
                } else if (bevelIndex < m_bevels.size()) {
                    tree.control(m_bevels[bevelIndex++]).box = {spots[i].x + tile.x, y, tile.width,
                                                                kStatsBlockHeight};
                }
            }
        }
        for (std::size_t b = 0; b < m_bevels.size(); ++b) {
            tree.control(m_bevels[b]).visible = b < bevelIndex;
        }
        for (std::size_t i = 0; i < model->rows.size() && i < m_bevels.size(); ++i) {
            const StatsRow& row = model->rows[i];
            const int y = lineY(spots[i].line);
            std::size_t tileIndex = 0;
            for (const StatsHouse& house : row.houses) {
                putCell(spots[i].x + tiles[i][tileIndex++].x, y, kStatsTileWidth,
                        house.locked ? kLockedSprite : house.icon, house.name, house.wip,
                        quantityText(house.quantity), kWhite, std::nullopt, house.quantity + house.wip > 0);
            }
            const bool lacking = shortage(row);
            bool first = true;
            for (const StatsUnit& unit : row.units) {
                // The orange quantity reads 0, not the dash (ST7).
                const bool orange = lacking && first;
                const std::string quantity =
                    unit.idle ? std::to_string(*unit.idle) + "/" + std::to_string(unit.quantity)
                    : orange  ? "0"
                              : quantityText(unit.quantity);
                const Tile& tile = tiles[i][tileIndex++];
                putCell(spots[i].x + tile.x, y, tile.width, unit.icon, unit.name, unit.training, quantity,
                        orange ? kStatsShortageColor : kWhite, model->teamColor, false,
                        unit.idle.has_value());
                first = false;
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
