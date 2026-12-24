#pragma once

#include <kr/mapgen/pencil_plan.hpp>

#include <span>
#include <string>

// One SVG sheet of pencil plans, in map proportions, with a Polish caption over each. `width` and `height`
// of the picture are returned in pixels.
struct PlanSheet {
    std::string svg;
    int width = 0;
    int height = 0;
};

// All plans must have the same map size.
[[nodiscard]] PlanSheet drawPlanSheet(std::span<const kr::mapgen::pencil::Plan> plans);
