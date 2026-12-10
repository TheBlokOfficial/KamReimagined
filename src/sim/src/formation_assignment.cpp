#include <kr/sim/formation_assignment.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <tuple>
#include <utility>

namespace kr::sim {

    namespace {

        struct Vector64 {
            std::int64_t x = 0;
            std::int64_t y = 0;
        };

        std::int64_t dot(TilePos p, Vector64 v) noexcept {
            return std::int64_t{p.x} * v.x + std::int64_t{p.y} * v.y;
        }

        std::int64_t cross(TilePos p, Vector64 v) noexcept {
            return std::int64_t{p.x} * v.y - std::int64_t{p.y} * v.x;
        }

        Vector64 claimVector(std::span<const TilePos> members, TilePos orderTile, Direction facing,
                             bool afterDeath) noexcept {
            Vector64 v;
            // A reform on the spot keeps the leader on the order tile; its sum would point along the old
            // facing, so the new one decides.
            if (!afterDeath && members.front() != orderTile) {
                for (std::size_t i = 1; i < members.size(); ++i) {
                    v.x += std::int64_t{orderTile.x} - members[i].x;
                    v.y += std::int64_t{orderTile.y} - members[i].y;
                }
            }
            if (v.x == 0 && v.y == 0) {
                const TilePos step = neighbour({}, facing);
                v = {step.x, step.y};
            }
            return v;
        }

        // Places the sorted keys `items` on distinct entries of the sorted keys `targets` without crossing,
        // with the least sum of |item - target|; returns the target index of each item. O(items x targets).
        std::vector<std::size_t> placeInOrder(const std::vector<std::int64_t>& items,
                                              const std::vector<std::int64_t>& targets) {
            constexpr std::int64_t kInfinity = std::numeric_limits<std::int64_t>::max();
            const std::size_t m = items.size();
            const std::size_t k = targets.size();
            // best[i * (k + 1) + j]: the first i items on the first j targets.
            std::vector<std::int64_t> best((m + 1) * (k + 1), kInfinity);
            const auto at = [&](std::size_t i, std::size_t j) -> std::int64_t& {
                return best[i * (k + 1) + j];
            };
            for (std::size_t j = 0; j <= k; ++j) {
                at(0, j) = 0;
            }
            for (std::size_t i = 1; i <= m; ++i) {
                for (std::size_t j = i; j <= k; ++j) {
                    const std::int64_t take = at(i - 1, j - 1) + std::abs(items[i - 1] - targets[j - 1]);
                    at(i, j) = std::min(at(i, j - 1), take);
                }
            }
            std::vector<std::size_t> placed(m, 0);
            std::size_t j = k;
            for (std::size_t i = m; i > 0; --i) {
                while (j > i && at(i, j) == at(i, j - 1)) {
                    --j;
                }
                placed[i - 1] = j - 1;
                --j;
            }
            return placed;
        }

    }

    std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
                                                   std::span<const TilePos> slots, TilePos orderTile,
                                                   Direction facing, bool afterDeath) {
        assert(members.size() == slots.size());
        const std::size_t count = members.size();
        std::vector<std::int32_t> result(count, 0);
        if (count <= 1) {
            return result;
        }
        const Vector64 v = claimVector(members, orderTile, facing, afterDeath);

        // Projection, not straight-line distance, orders the claims: the front of the group claims the front
        // slots, so a pure translation keeps every row intact.
        std::vector<std::size_t> pending;
        std::vector<std::size_t> slotOrder;
        for (std::size_t i = 1; i < count; ++i) {
            pending.push_back(i);
            slotOrder.push_back(i);
        }
        std::ranges::sort(pending, [&](std::size_t a, std::size_t b) {
            return std::tuple{-dot(members[a], v), cross(members[a], v), a} <
                   std::tuple{-dot(members[b], v), cross(members[b], v), b};
        });
        std::ranges::sort(slotOrder, [&](std::size_t a, std::size_t b) {
            return std::tuple{-dot(slots[a], v), cross(slots[a], v), a} <
                   std::tuple{-dot(slots[b], v), cross(slots[b], v), b};
        });
        // Members matched to slots in lateral order never cross; equal keys keep the claim order.
        const auto byLateral = [&](std::vector<std::size_t>& chosen) {
            std::ranges::stable_sort(chosen, [&](std::size_t a, std::size_t b) {
                return cross(members[a], v) < cross(members[b], v);
            });
        };

        // One depth of slots at a time: the members with the largest projections fill it.
        for (std::size_t first = 0; first < slotOrder.size();) {
            std::size_t end = first;
            while (end < slotOrder.size() &&
                   dot(slots[slotOrder[end]], v) == dot(slots[slotOrder[first]], v)) {
                ++end;
            }
            const std::size_t levelSize = end - first;
            const std::int64_t threshold = dot(members[pending[levelSize - 1]], v);
            std::size_t strict = 0;
            while (dot(members[pending[strict]], v) > threshold) {
                ++strict;
            }
            std::size_t tieEnd = strict;
            while (tieEnd < pending.size() && dot(members[pending[tieEnd]], v) == threshold) {
                ++tieEnd;
            }

            std::vector<std::size_t> chosen(pending.begin(),
                                            pending.begin() + static_cast<std::ptrdiff_t>(strict));
            std::vector<std::size_t> levelSlots(slotOrder.begin() + static_cast<std::ptrdiff_t>(first),
                                                slotOrder.begin() + static_cast<std::ptrdiff_t>(end));
            std::vector<bool> used(pending.size(), false);
            std::fill_n(used.begin(), strict, true);
            if (tieEnd == levelSize) {
                chosen.insert(chosen.end(), pending.begin() + static_cast<std::ptrdiff_t>(strict),
                              pending.begin() + static_cast<std::ptrdiff_t>(tieEnd));
                std::fill(used.begin(), used.begin() + static_cast<std::ptrdiff_t>(tieEnd), true);
                byLateral(chosen);
                for (std::size_t i = 0; i < levelSize; ++i) {
                    result[levelSlots[i]] = static_cast<std::int32_t>(chosen[i]);
                }
            } else {
                // More equally deep members than free slots: the deeper ones keep their lateral order with
                // the least sideways travel, and each slot left over goes to the nearest of the others.
                byLateral(chosen);
                std::vector<std::int64_t> chosenKeys;
                std::vector<std::int64_t> slotKeys;
                for (const std::size_t member : chosen) {
                    chosenKeys.push_back(cross(members[member], v));
                }
                for (const std::size_t slot : levelSlots) {
                    slotKeys.push_back(cross(slots[slot], v));
                }
                const std::vector<std::size_t> placed = placeInOrder(chosenKeys, slotKeys);
                std::vector<bool> filled(levelSize, false);
                for (std::size_t i = 0; i < chosen.size(); ++i) {
                    filled[placed[i]] = true;
                    result[levelSlots[placed[i]]] = static_cast<std::int32_t>(chosen[i]);
                }
                std::vector<std::size_t> holes;
                std::vector<std::size_t> fillers;
                for (std::size_t s = 0; s < levelSize; ++s) {
                    if (filled[s]) {
                        continue;
                    }
                    holes.push_back(levelSlots[s]);
                    const TilePos hole = slots[levelSlots[s]];
                    std::size_t nearest = tieEnd;
                    std::int64_t nearestDistance = 0;
                    for (std::size_t c = strict; c < tieEnd; ++c) {
                        const TilePos p = members[pending[c]];
                        const std::int64_t dx = std::int64_t{hole.x} - p.x;
                        const std::int64_t dy = std::int64_t{hole.y} - p.y;
                        if (!used[c] && (nearest == tieEnd || dx * dx + dy * dy < nearestDistance)) {
                            nearest = c;
                            nearestDistance = dx * dx + dy * dy;
                        }
                    }
                    used[nearest] = true;
                    fillers.push_back(pending[nearest]);
                }
                byLateral(fillers);
                for (std::size_t i = 0; i < holes.size(); ++i) {
                    result[holes[i]] = static_cast<std::int32_t>(fillers[i]);
                }
            }

            std::vector<std::size_t> rest;
            for (std::size_t c = 0; c < pending.size(); ++c) {
                if (!used[c]) {
                    rest.push_back(pending[c]);
                }
            }
            pending = std::move(rest);
            first = end;
        }
        return result;
    }

}
