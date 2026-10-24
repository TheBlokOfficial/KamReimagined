#pragma once

#include <kr/sim/direction.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/walk_connect.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace kr::sim {

    // The value of a tile outside the corridor or cut off from the target.
    inline constexpr std::uint32_t kFlowUnreachable = std::numeric_limits<std::uint32_t>::max();
    // Step costs of the field and the slot maps (ADR-0013 pkt 7).
    inline constexpr std::uint32_t kFlowStraight = 10;
    inline constexpr std::uint32_t kFlowDiagonal = 14;

    // Everything a FlowField is built from but the slot order of the targets, which only picks the slot maps.
    struct FlowInputs {
        std::vector<TilePos> route;   // Group::flowRoute
        std::vector<TilePos> targets; // every slot's target, in tile index order, each once
        TilePos startMin;             // Group::flowStartMin, flowStartMax
        TilePos startMax;
        std::int32_t halfWidth = 0; // FlowRules::corridorHalfWidth
        std::int32_t margin = 0;    // FlowRules::formationMargin
        Passability passability = Passability::Walk;
        std::uint64_t epoch = 0; // World's passability epoch

        friend bool operator==(const FlowInputs&, const FlowInputs&) = default;
    };

    // ADR-0013 pkt 6-7: the corridor, the multi-source march field over it and one distance map per target
    // inside the arrival zone, plus an approach map over the corridor for each part of the zone a wall cuts
    // off from zone tiles the field reaches, by integer Dijkstra with the Pathfinder's neighbours and
    // diagonal rule. A cache and a pure function of its inputs: never saved or hashed, rebuilt whenever an
    // input differs. The field is kept in the 8x8 blocks the corridor touches, so a diagonal route costs no
    // dense rectangle.
    class FlowField {
    public:
        // Rebuilds everything when `inputs` (its targets taken from `slotTargets`) differ from the last
        // build; otherwise only maps the slots to the existing slot maps, as a swap of targets changes no
        // map.
        void update(const PassabilityCache& map, FlowInputs inputs,
                    std::span<const std::optional<TilePos>> slotTargets);

        // The slot map of `slot`'s target where it covers `tile`, the field elsewhere in the corridor.
        [[nodiscard]] std::uint32_t value(std::size_t slot, TilePos tile) const noexcept;
        // Whether the slot map of `slot`'s target covers `tile`: the arrival zone, or the whole corridor when
        // the target's part of the zone has an approach map (a wall in the formation whose way round lies
        // beyond the margin). Off that part the value is the approach lifted above the slot map.
        [[nodiscard]] bool slotMapCovers(std::size_t slot, TilePos tile) const noexcept;
        // The march field: the distance to the nearest target within the corridor.
        [[nodiscard]] std::uint32_t fieldValue(TilePos tile) const noexcept;
        [[nodiscard]] bool inCorridor(TilePos tile) const noexcept;
        // The target formation's rectangle grown by the margin, clipped to the map; inside the corridor.
        [[nodiscard]] bool inArrivalZone(TilePos tile) const noexcept;

    private:
        static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
        struct Block {
            std::uint64_t corridor = 0; // bit 8 * (y % 8) + x % 8
            std::array<std::uint32_t, 64> values{};
        };

        void build(const PassabilityCache& map);
        void mark(TileRect rect);
        // The index into m_field of the tile's block; kNone outside the corridor's blocks.
        [[nodiscard]] std::uint32_t blockAt(TilePos tile) const noexcept;

        bool m_built = false;
        FlowInputs m_inputs;
        TileRect m_zone;   // the arrival zone
        TileRect m_blocks; // in blocks: the corridor's bounding box
        std::vector<std::uint32_t>
            m_blockIndex; // per block of m_blocks, row-major: index into m_field or kNone
        std::vector<Block> m_field;
        std::vector<std::uint32_t> m_slotMaps;   // per target, its zone-sized map, row-major
        std::vector<std::uint32_t> m_slotTarget; // per slot, index into m_inputs.targets or kNone
        struct Approach {
            std::uint32_t map = kNone; // the approach map of the target's zone component, or kNone
            std::uint32_t offset = 0;  // the largest finite value of the target's slot map
        };
        std::vector<Approach> m_approach; // per target
        // Per zone component with an approach map, the distance to it over the corridor: m_field.size()
        // blocks in m_field's order.
        std::vector<std::array<std::uint32_t, 64>> m_approachMaps;
    };

}
