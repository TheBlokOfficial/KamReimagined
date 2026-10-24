#include <kr/sim/flow_field.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <functional>
#include <queue>
#include <utility>
#include <variant>

namespace kr::sim {

    namespace {

        constexpr std::int32_t kBlockShift = 3; // 8x8 tiles per block

        // Tile index order: row by row.
        [[nodiscard]] bool tileBefore(TilePos a, TilePos b) noexcept {
            return a.y != b.y ? a.y < b.y : a.x < b.x;
        }

        [[nodiscard]] bool contains(const TileRect& rect, TilePos tile) noexcept {
            return tile.x >= rect.x0 && tile.y >= rect.y0 && tile.x < rect.x1 && tile.y < rect.y1;
        }

        [[nodiscard]] TileRect clip(TileRect rect, const PassabilityCache& map) noexcept {
            rect = {std::max(rect.x0, 0), std::max(rect.y0, 0), std::min(rect.x1, map.width()),
                    std::min(rect.y1, map.height())};
            return rect.x0 < rect.x1 && rect.y0 < rect.y1 ? rect : TileRect{};
        }

        // The smallest rectangle holding both; an empty one adds nothing.
        [[nodiscard]] TileRect unite(TileRect a, TileRect b) noexcept {
            if (a.x0 >= a.x1) {
                return b;
            }
            if (b.x0 >= b.x1) {
                return a;
            }
            return {std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
        }

        [[nodiscard]] TileRect square(TilePos tile, std::int32_t radius) noexcept {
            return {tile.x - radius, tile.y - radius, tile.x + radius + 1, tile.y + radius + 1};
        }

        [[nodiscard]] std::uint32_t bitOf(TilePos tile) noexcept {
            return static_cast<std::uint32_t>(((tile.y & 7) << kBlockShift) | (tile.x & 7));
        }

        // Integer Dijkstra from `sources` over the tiles `cell` gives a value for (nullptr: outside the
        // domain), all kFlowUnreachable before. A step into a tile needs what the Pathfinder needs: the tile
        // passable and a diagonal steppable. Distances are unique, so the heap's order among equal keys (by
        // tile index) changes no value.
        template <class Cell>
        void spread(const PassabilityCache& map, Passability passability, std::span<const TilePos> sources,
                    Cell cell) {
            using Entry = std::pair<std::uint32_t, std::uint32_t>; // distance, tile index
            std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
            const auto width = static_cast<std::uint32_t>(map.width());
            const auto passable = [&](TilePos tile) {
                return tile.x >= 0 && tile.y >= 0 && tile.x < map.width() && tile.y < map.height() &&
                       map.passable(tile.x, tile.y, passability);
            };
            const auto index = [width](TilePos tile) {
                return static_cast<std::uint32_t>(tile.y) * width + static_cast<std::uint32_t>(tile.x);
            };
            for (const TilePos source : sources) {
                if (std::uint32_t* value = passable(source) ? cell(source) : nullptr; value != nullptr) {
                    *value = 0;
                    open.emplace(0, index(source));
                }
            }
            while (!open.empty()) {
                const auto [distance, at] = open.top();
                open.pop();
                const TilePos tile{static_cast<std::int32_t>(at % width),
                                   static_cast<std::int32_t>(at / width)};
                if (distance > *cell(tile)) {
                    continue; // a stale entry of a tile reached again more cheaply
                }
                for (std::int32_t d = 0; d < kDirectionCount; ++d) {
                    const auto direction = static_cast<Direction>(d);
                    const TilePos from = neighbour(tile, direction);
                    std::uint32_t* value =
                        passable(from) && map.canStepDiagonal(from, tile) ? cell(from) : nullptr;
                    const std::uint32_t cost =
                        distance + (isDiagonal(direction) ? kFlowDiagonal : kFlowStraight);
                    if (value != nullptr && cost < *value) {
                        *value = cost;
                        open.emplace(cost, index(from));
                    }
                }
            }
        }

    }

    void FlowField::update(const PassabilityCache& map, FlowInputs inputs,
                           std::span<const std::optional<TilePos>> slotTargets) {
        inputs.targets.clear();
        for (const std::optional<TilePos>& target : slotTargets) {
            if (target) {
                inputs.targets.push_back(*target);
            }
        }
        std::ranges::sort(inputs.targets, tileBefore);
        const auto duplicates = std::ranges::unique(inputs.targets);
        inputs.targets.erase(duplicates.begin(), duplicates.end());
        if (!m_built || inputs != m_inputs) {
            m_inputs = std::move(inputs);
            build(map);
        }
        m_slotTarget.assign(slotTargets.size(), kNone);
        for (std::size_t slot = 0; slot < slotTargets.size(); ++slot) {
            if (slotTargets[slot]) {
                m_slotTarget[slot] = static_cast<std::uint32_t>(
                    std::ranges::lower_bound(m_inputs.targets, *slotTargets[slot], tileBefore) -
                    m_inputs.targets.begin());
            }
        }
    }

    void FlowField::build(const PassabilityCache& map) {
        m_built = true;
        const FlowInputs& in = m_inputs;
        m_zone = {};
        for (const TilePos target : in.targets) {
            m_zone = unite(m_zone, square(target, 0));
        }
        if (!in.targets.empty()) {
            m_zone = clip(
                {m_zone.x0 - in.margin, m_zone.y0 - in.margin, m_zone.x1 + in.margin, m_zone.y1 + in.margin},
                map);
        }
        const TileRect start =
            clip({in.startMin.x, in.startMin.y, in.startMax.x + 1, in.startMax.y + 1}, map);
        TileRect bounds = unite(m_zone, start);
        for (const TilePos tile : in.route) {
            bounds = unite(bounds, clip(square(tile, in.halfWidth), map));
        }
        m_blocks = {bounds.x0 >> kBlockShift, bounds.y0 >> kBlockShift, ((bounds.x1 - 1) >> kBlockShift) + 1,
                    ((bounds.y1 - 1) >> kBlockShift) + 1};
        m_blockIndex.assign(static_cast<std::size_t>(m_blocks.x1 - m_blocks.x0) *
                                static_cast<std::size_t>(m_blocks.y1 - m_blocks.y0),
                            kNone);
        m_field.clear();
        mark(m_zone);
        mark(start);
        for (const TilePos tile : in.route) {
            mark(clip(square(tile, in.halfWidth), map));
        }
        spread(map, in.passability, in.targets, [this](TilePos tile) -> std::uint32_t* {
            const std::uint32_t block = blockAt(tile);
            return block != kNone && ((m_field[block].corridor >> bitOf(tile)) & 1U) != 0
                       ? &m_field[block].values[bitOf(tile)]
                       : nullptr;
        });

        // One map per target, not per slot: a swap of targets between slots keeps every map.
        const auto zoneWidth = static_cast<std::size_t>(m_zone.x1 - m_zone.x0);
        const std::size_t zoneArea = zoneWidth * static_cast<std::size_t>(m_zone.y1 - m_zone.y0);
        m_slotMaps.assign(in.targets.size() * zoneArea, kFlowUnreachable);
        m_approach.assign(in.targets.size(), {});
        m_approachMaps.clear();
        std::array<std::uint32_t, 64> unreachable{};
        unreachable.fill(kFlowUnreachable);
        const auto zoneAt = [&](std::size_t target, TilePos tile) {
            return m_slotMaps[target * zoneArea + static_cast<std::size_t>(tile.y - m_zone.y0) * zoneWidth +
                              static_cast<std::size_t>(tile.x - m_zone.x0)];
        };
        // A target of each zone component found so far, and its approach map or kNone. A slot map is finite
        // exactly on its target's component, as the zone-limited spread is the flood fill.
        std::vector<std::pair<std::size_t, std::uint32_t>> components;
        for (std::size_t target = 0; target < in.targets.size(); ++target) {
            std::uint32_t* const values = m_slotMaps.data() + target * zoneArea;
            spread(map, in.passability, std::span(&in.targets[target], 1),
                   [&](TilePos tile) -> std::uint32_t* {
                       return contains(m_zone, tile)
                                  ? values + static_cast<std::size_t>(tile.y - m_zone.y0) * zoneWidth +
                                        static_cast<std::size_t>(tile.x - m_zone.x0)
                                  : nullptr;
                   });
            Approach& approach = m_approach[target];
            for (std::size_t i = 0; i < zoneArea; ++i) {
                approach.offset =
                    values[i] != kFlowUnreachable ? std::max(approach.offset, values[i]) : approach.offset;
            }
            const auto same = std::ranges::find_if(components, [&](const auto& component) {
                return zoneAt(component.first, in.targets[target]) != kFlowUnreachable;
            });
            if (same != components.end()) {
                approach.map = same->second;
                continue;
            }
            // A wall inside the formation can leave the way round beyond the margin. A zone tile the field
            // reaches but the component does not would trap a member there: the approach map leads it over
            // the corridor back into its target's component.
            components.emplace_back(target, kNone);
            std::vector<TilePos> sources;
            bool cutOff = false;
            for (std::int32_t y = m_zone.y0; y < m_zone.y1; ++y) {
                for (std::int32_t x = m_zone.x0; x < m_zone.x1; ++x) {
                    if (zoneAt(target, {x, y}) != kFlowUnreachable) {
                        sources.push_back({x, y});
                    } else {
                        cutOff = cutOff || fieldValue({x, y}) != kFlowUnreachable;
                    }
                }
            }
            if (!cutOff) {
                continue;
            }
            const std::size_t first = m_approachMaps.size();
            m_approachMaps.resize(first + m_field.size(), unreachable);
            spread(map, in.passability, sources, [&](TilePos tile) -> std::uint32_t* {
                return inCorridor(tile) ? &m_approachMaps[first + blockAt(tile)][bitOf(tile)] : nullptr;
            });
            // Kept only if it reaches such a tile: a river with no crossing in the corridor needs none.
            bool reaches = false;
            for (std::int32_t y = m_zone.y0; y < m_zone.y1; ++y) {
                for (std::int32_t x = m_zone.x0; x < m_zone.x1; ++x) {
                    reaches = reaches ||
                              (zoneAt(target, {x, y}) == kFlowUnreachable &&
                               m_approachMaps[first + blockAt({x, y})][bitOf({x, y})] != kFlowUnreachable);
                }
            }
            if (!reaches) {
                m_approachMaps.resize(first);
                continue;
            }
            approach.map = static_cast<std::uint32_t>(first / m_field.size());
            components.back().second = approach.map;
        }
    }

    void FlowField::mark(TileRect rect) {
        const auto blocksWide = static_cast<std::size_t>(m_blocks.x1 - m_blocks.x0);
        for (std::int32_t y = rect.y0; y < rect.y1; ++y) {
            for (std::int32_t x = rect.x0; x < rect.x1; ++x) {
                std::uint32_t& block =
                    m_blockIndex[static_cast<std::size_t>((y >> kBlockShift) - m_blocks.y0) * blocksWide +
                                 static_cast<std::size_t>((x >> kBlockShift) - m_blocks.x0)];
                if (block == kNone) {
                    block = static_cast<std::uint32_t>(m_field.size());
                    m_field.emplace_back().values.fill(kFlowUnreachable);
                }
                m_field[block].corridor |= std::uint64_t{1} << bitOf({x, y});
            }
        }
    }

    std::uint32_t FlowField::blockAt(TilePos tile) const noexcept {
        const TilePos block{tile.x >> kBlockShift, tile.y >> kBlockShift};
        if (tile.x < 0 || tile.y < 0 || !contains(m_blocks, block)) {
            return kNone;
        }
        return m_blockIndex[static_cast<std::size_t>(block.y - m_blocks.y0) *
                                static_cast<std::size_t>(m_blocks.x1 - m_blocks.x0) +
                            static_cast<std::size_t>(block.x - m_blocks.x0)];
    }

    bool FlowField::inCorridor(TilePos tile) const noexcept {
        const std::uint32_t block = blockAt(tile);
        return block != kNone && ((m_field[block].corridor >> bitOf(tile)) & 1U) != 0;
    }

    bool FlowField::inArrivalZone(TilePos tile) const noexcept {
        return contains(m_zone, tile);
    }

    std::uint32_t FlowField::fieldValue(TilePos tile) const noexcept {
        return inCorridor(tile) ? m_field[blockAt(tile)].values[bitOf(tile)] : kFlowUnreachable;
    }

    bool FlowField::slotMapCovers(std::size_t slot, TilePos tile) const noexcept {
        return slot < m_slotTarget.size() && m_slotTarget[slot] != kNone &&
               (inArrivalZone(tile) || m_approach[m_slotTarget[slot]].map != kNone);
    }

    std::uint32_t FlowField::value(std::size_t slot, TilePos tile) const noexcept {
        if (!slotMapCovers(slot, tile)) {
            return fieldValue(tile);
        }
        const Approach approach = m_approach[m_slotTarget[slot]];
        if (inArrivalZone(tile)) {
            const auto zoneWidth = static_cast<std::size_t>(m_zone.x1 - m_zone.x0);
            const auto zoneHeight = static_cast<std::size_t>(m_zone.y1 - m_zone.y0);
            const std::uint32_t value =
                m_slotMaps[(m_slotTarget[slot] * zoneHeight + static_cast<std::size_t>(tile.y - m_zone.y0)) *
                               zoneWidth +
                           static_cast<std::size_t>(tile.x - m_zone.x0)];
            if (value != kFlowUnreachable || approach.map == kNone) {
                return value;
            }
        }
        // Off the target's component: the approach lifted above the whole slot map, so that entering the
        // component always lowers the value and the order's potential (ADR-0013 pkt 12) stays monotone.
        const std::uint32_t value =
            inCorridor(tile) ? m_approachMaps[approach.map * m_field.size() + blockAt(tile)][bitOf(tile)]
                             : kFlowUnreachable;
        return value == kFlowUnreachable ? value : value + approach.offset;
    }

    const FlowField* World::flowField(EntityId<Group> id) const {
        const Group* group = m_groups.get(id);
        if (group == nullptr) {
            m_flowFields.erase(id.slot); // the slot's group is gone; a new one there starts from nothing
            return nullptr;
        }
        if (m_movementMode != MovementMode::Flow || group->members.empty()) {
            return nullptr;
        }
        std::vector<std::optional<TilePos>> targets;
        targets.reserve(group->members.size());
        for (const EntityId<Unit> member : group->members) {
            const Unit* unit = m_units.get(member);
            const auto* task = unit != nullptr ? std::get_if<MemberOrderTask>(&unit->task) : nullptr;
            targets.push_back(task != nullptr ? std::optional{task->orderTile} : std::nullopt);
        }
        const Unit* leader = m_units.get(group->members.front());
        const data::FlowRules rules = groupRules().flow;
        FlowField& field = m_flowFields[id.slot];
        field.update(m_passability,
                     {.route = group->flowRoute,
                      .targets = {},
                      .startMin = group->flowStartMin,
                      .startMax = group->flowStartMax,
                      .halfWidth = rules.corridorHalfWidth,
                      .margin = rules.formationMargin,
                      .passability = leader != nullptr ? passabilityOf(leader->type) : Passability::Walk,
                      .epoch = m_passabilityEpoch},
                     targets);
        return &field;
    }

}
