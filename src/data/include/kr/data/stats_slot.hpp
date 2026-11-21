#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::data {

    // Where a house or unit type stands on the statistics page (economy-g5-stats.md Q1): a row, and a
    // position within the row among the types of the same kind (houses or units). Absent: not on the page.
    struct StatsSlot {
        std::uint8_t row = 0;
        std::uint8_t position = 0;
    };

    // The types of `types` that have a statsSlot, grouped by row (index = row) and ordered by position
    // within a row; each entry is an index into `types`. The result runs to the last row any type names.
    template <typename Type>
    std::vector<std::vector<std::size_t>> groupByStatsRow(const std::vector<Type>& types) {
        std::vector<std::vector<std::size_t>> rows;
        for (std::size_t i = 0; i < types.size(); ++i) {
            if (const auto& slot = types[i].statsSlot) {
                rows.resize(std::max<std::size_t>(rows.size(), slot->row + std::size_t{1}));
                rows[slot->row].push_back(i);
            }
        }
        for (auto& row : rows) {
            std::ranges::sort(row, {}, [&](std::size_t i) { return types[i].statsSlot->position; });
        }
        return rows;
    }

}