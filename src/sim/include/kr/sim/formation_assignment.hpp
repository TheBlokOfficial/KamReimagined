#pragma once

#include <kr/sim/direction.hpp>

#include <cstdint>
#include <span>
#include <vector>

// Which member of a group walks to which formation slot (ADR-0009 point 6, ADR-0040 point 1). A pure function
// over tiles, so the group order, the formation change and the reorder after a death all share one rule and
// test it in isolation.
namespace kr::sim {

    // Member standing on each slot after a reorder: result[slot] = index into `members`, a permutation.
    // Index 0 of both is the leader, who holds the flag and is never moved off slot 0. The others claim in
    // turn along the approach vector v = sum(orderTile - member) over the non-leaders, or the facing vector
    // of `facing` when that sum is zero or `afterDeath` is set: the member with the largest projection
    // member.v first (ties: the smaller signed cross member x v, then the lower index) takes the free slot
    // with the largest slot.v (ties: the smallest |(slot - member) x v|, then the lower slot index). Equal
    // slot tiles stay distinct slots. Integer-only and deterministic, O(n^2). Precondition: members.size()
    // == slots.size().
    [[nodiscard]] std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
                                                                 std::span<const TilePos> slots,
                                                                 TilePos orderTile, Direction facing,
                                                                 bool afterDeath);

}
