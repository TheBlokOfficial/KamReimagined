#pragma once

#include <cstdint>

// Construction progress shared by the hits (build_hit.cpp) and the assignment pass (build_assign.cpp).
namespace kr::sim::detail {

    // S14, S17: the band of site progress one build ware covers.
    inline constexpr std::int32_t kProgressPerWare = 50;

}
