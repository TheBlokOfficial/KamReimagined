#pragma once

#include <kr/core/binary_stream.hpp>
#include <kr/data/anim_loop.hpp>

namespace kr::data {

    // Shared by the houses.dat and unit.dat readers, which store the loop in the same 70-byte layout.
    inline void readAnimLoop(core::BinaryReader& reader, AnimLoop& loop) noexcept {
        for (auto& step : loop.steps) {
            step = reader.readI16();
        }
        loop.count = reader.readU16(); // i16 in the file; a negative count shows up as > 30
        loop.moveX = reader.readI32();
        loop.moveY = reader.readI32();
    }

    [[nodiscard]] inline bool animCountInRange(const AnimLoop& loop) noexcept {
        return loop.count <= kAnimLoopMaxSteps;
    }

}
