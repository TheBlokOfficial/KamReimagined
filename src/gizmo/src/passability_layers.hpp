#pragma once

#include <kr/gizmo/registry.hpp>

namespace kr::gizmo {

    // Adds one layer per passability, each tinting every tile as passable or not.
    void addPassabilityLayers(Registry& registry);

}
