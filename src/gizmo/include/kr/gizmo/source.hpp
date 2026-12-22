#pragma once

#include <cstdint>

namespace kr::sim {
    class PassabilityCache;
    class Terrain;
    class World;
}

namespace kr::gizmo {

    // The data layers read: borrowed pointers, valid for the duration of the call they are passed to. A null
    // member hides the layers that need it. The pointers are const, so composing changes no state.
    struct Source {
        const sim::Terrain* terrain = nullptr;
        const sim::PassabilityCache* passability = nullptr;
        const sim::World* world = nullptr;
        // Derived from `passability` by withMainWalkArea(): the id of its largest walk area, 0 when not
        // derived. Valid only for the areas it was derived from.
        std::uint32_t mainWalkArea = 0;
    };

    // `source` with mainWalkArea filled in, unchanged without passability. It scans the whole map, so a
    // caller that reads many tiles derives it once; without it every tile of an area scans again. Of equally
    // large areas the one with the lowest id wins.
    [[nodiscard]] Source withMainWalkArea(const Source& source);

    // Bit set of the Source members a layer reads.
    using Needs = std::uint8_t;
    inline constexpr Needs kNeedsTerrain = 1;
    inline constexpr Needs kNeedsPassability = 2;
    inline constexpr Needs kNeedsWorld = 4;

}
