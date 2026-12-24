#pragma once

#include "pencil_work.hpp"

#include <optional>

namespace kr::mapgen::pencil::detail {

    // A course from edge to edge through the middle half of the map, with widths.
    [[nodiscard]] Line drawFirstCourse(const Plan& plan, core::RandomStream& random);

    // Whether the line has two stretches, far enough apart, that can each take a crossing.
    [[nodiscard]] bool takesTwoCrossings(const Plan& plan, const Line& line);

    // One draw of the second barrier beside `plan.lines[0]`, keeping clear of the homes; nothing when the
    // draw does not fit.
    [[nodiscard]] std::optional<Line> drawLaterLine(const Work& work, core::RandomStream& random,
                                                    LineKind kind);

}
