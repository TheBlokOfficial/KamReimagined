#pragma once

#include <kr/game/unit_pick.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // What the right button released over `tile` orders the selected group to attack (ADR-0011 pkt 15,
    // ADR-0010 pkt 8, 11): the enemy `unit` under the pointer, which comes before the house, else the enemy
    // house covering `tile`. Nothing unless the selection is a living group of `hand` and the target is an
    // enemy of `hand` on a tile `hand` sees, or an enemy house `hand` remembers there (a ghost,
    // FogState::seenHouseAt); never on a tile `hand` has not explored. The same answer shows the Attack
    // cursor; the sim still rejects an order its gate does not accept (a melee group in a fight), as Remake
    // does.
    [[nodiscard]] std::optional<sim::Command> attackTargetAt(const sim::World& world, std::uint8_t hand,
                                                             const std::optional<GroupSelection>& selection,
                                                             sim::EntityId<sim::Unit> unit,
                                                             sim::TilePos tile);

}
