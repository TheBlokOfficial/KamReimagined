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
    };

    // Bit set of the Source members a layer reads.
    using Needs = std::uint8_t;
    inline constexpr Needs kNeedsTerrain = 1;
    inline constexpr Needs kNeedsPassability = 2;
    inline constexpr Needs kNeedsWorld = 4;

}
