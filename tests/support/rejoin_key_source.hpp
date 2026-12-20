#pragma once

#include <cstdint>

namespace kr::testing {

    // A deterministic source of nonzero, distinct keys for one test room.
    inline auto testRejoinKeys() {
        return [key = std::uint64_t{0}]() mutable { return ++key; };
    }

}
