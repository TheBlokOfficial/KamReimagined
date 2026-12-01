#include <kr/ui/panel_kit.hpp>
#include <kr/ui/stats_panel.hpp>

#include <algorithm>
#include <string>

namespace kr::ui {

    namespace {

        constexpr int kLabelHeight = 14;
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

        // The summary row, the one with the double tiles, is taller than the rest.
        int blockHeight(const std::vector<Tile>& tiles) {
            return std::ranges::any_of(tiles, [](const Tile& tile) { return tile.wide; })
                       ? kStatsSummaryHeight
                       : kStatsBlockHeight;
        }

    }

    std::vector<StatsSpot> packStatsBlocks(std::span<const StatsBlock> blocks, int pageWidth) {
        std::vector<StatsSpot> spots;
        spots.reserve(blocks.size());
        int line = 0;
        int x = 0;
        int y = 0;
        int rowHeight = 0;
        for (const StatsBlock& block : blocks) {
            if (!spots.empty() && (block.sectionStart || x + block.width > pageWidth)) {
                y += rowHeight + kStatsPad + (block.sectionStart ? kStatsSectionGap : 0);
                x = 0;
                rowHeight = 0;
                ++line;
            }
            spots.push_back({line, x, y});
            x += block.width + kStatsPad;
            rowHeight = std::max(rowHeight, block.height);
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
        std::vector<StatsBlock> blocks;
        for (const StatsRow& row : model->rows) {
            tiles.push_back(tilesOf(row));
            blocks.push_back({blockWidth(tiles.back()), blockHeight(tiles.back()), row.sectionStart});
        }
        const std::vector<StatsSpot> spots = packStatsBlocks(blocks, kStatsPageWidth);
        // The button follows the first block, the summary row, on the next grid column.
        Control& show = tree.control(m_showButton);
        show.box.x = spots.empty() ? 0 : spots.front().x + blocks.front().width + kStatsPad;
        show.box.y = kSidePageTop;

        std::size_t cellIndex = 0;
        const auto putCell = [&](int x, int y, int width, int height, std::int32_t sprite,
                                 const std::string& hint, int wip, const std::string& quantity,
                                 std::uint32_t quantityColor, const std::optional<data::Rgb8>& tint,
                                 bool clickable, bool wide = false) {
            if (cellIndex >= m_cells.size()) {
                return;
            }
            const Cell& cell = m_cells[cellIndex++];
            Control& icon = tree.control(cell.icon);
            // A wide tile keeps its icon where a single tile draws it; "idle/total" starts at the tile's own
            // left, where a single tile's number sits, and runs on into the second tile.
            const int iconWidth = wide ? kStatsTileWidth : width;
            icon.box = {x, y, iconWidth, height};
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
            const int quantityY = y + height - kLabelHeight;
            bottom.box = wide ? Box{x, quantityY, width, kLabelHeight}
                              : Box{x, quantityY, width - kQuantityInset, kLabelHeight};
            bottom.text = quantity;
            bottom.textColor = quantityColor;
            bottom.visible = true;
        };

        // One bevel per run of single tiles and one per wide tile.
        std::size_t bevelIndex = 0;
        for (std::size_t i = 0; i < model->rows.size(); ++i) {
            const int y = kSidePageTop + spots[i].y;
            const int height = blocks[i].height;
            for (std::size_t t = 0; t < tiles[i].size(); ++t) {
                const Tile& tile = tiles[i][t];
                const bool extends = t > 0 && !tile.wide && !tiles[i][t - 1].wide;
                if (extends) {
                    Control& bevel = tree.control(m_bevels[bevelIndex - 1]);
                    bevel.box.width = spots[i].x + tile.x + tile.width - bevel.box.x;
                } else if (bevelIndex < m_bevels.size()) {
                    tree.control(m_bevels[bevelIndex++]).box = {spots[i].x + tile.x, y, tile.width, height};
                }
            }
        }
        for (std::size_t b = 0; b < m_bevels.size(); ++b) {
            tree.control(m_bevels[b]).visible = b < bevelIndex;
        }
        for (std::size_t i = 0; i < model->rows.size() && i < m_bevels.size(); ++i) {
            const StatsRow& row = model->rows[i];
            const int y = kSidePageTop + spots[i].y;
            const int height = blocks[i].height;
            std::size_t tileIndex = 0;
            for (const StatsHouse& house : row.houses) {
                putCell(spots[i].x + tiles[i][tileIndex++].x, y, kStatsTileWidth, height,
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
                putCell(spots[i].x + tile.x, y, tile.width, height, unit.icon, unit.name, unit.training,
                        quantity, orange ? kStatsShortageColor : kWhite, model->teamColor, false,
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
