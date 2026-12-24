#pragma once

#include "pencil_work.hpp"

#include <optional>

namespace kr::mapgen::pencil::detail {

    // How far a line goes: from edge to edge, from the edge to an end inside, or wholly inside.
    enum class Reach : std::uint8_t { Across, FromEdge, Inside };

    [[nodiscard]] Reach drawReach(core::RandomStream& random);

    // Both ends on the map's edge.
    [[nodiscard]] bool cutsMap(const Line& line);

    // One draw of the first line's course, with widths and ends; nothing when an end that should lie
    // inside the map does not.
    [[nodiscard]] std::optional<Line> drawFirstCourse(const Plan& plan, core::RandomStream& random,
                                                      Reach reach);

    // Whether the line can take its crossings: two, far apart, where it cuts the map; one for a river that
    // can be walked round.
    [[nodiscard]] bool takesCrossings(const Plan& plan, const Line& line);

    // One draw of a later line beside those of the plan, keeping clear of them and of the homes; it may
    // rest on one of them unless it cuts the map. With `serving`, a range is drawn to pass north of a
    // settlement and carry its mines. Nothing when the draw does not fit.
    [[nodiscard]] std::optional<Line> drawLaterLine(const Work& work, core::RandomStream& random,
                                                    LineKind kind, Reach reach, bool serving);

}
