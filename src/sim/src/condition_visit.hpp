#pragma once

#include <kr/sim/goal.hpp>

#include <cstdint>

namespace kr::sim {

    // A condition tree, as goals and mission events keep it: the node count, then every field of every node,
    // whatever its kind uses, so the layout does not depend on the values.
    template <class Ar, class Nodes> void visitConditionNodes(Ar& ar, Nodes& nodes) {
        auto nodeCount = static_cast<std::uint32_t>(nodes.size());
        ar.count(nodeCount, kMaxGoalNodes);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                nodes.resize(nodeCount);
            }
        }
        for (auto& node : nodes) {
            ar.value(node.kind);
            ar.value(node.op);
            ar.value(node.hand);
            ar.value(node.outcome);
            ar.value(node.value);
            ar.value(node.houses);
            ar.value(node.units);
            ar.value(node.size);
        }
    }

}
