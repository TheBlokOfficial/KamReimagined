#pragma once

#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace kr::game {

    // The read side of the command queue (command-feedback-recon): the house as it will be once the queued
    // commands of its owner ran, so a panel shows a click at once, in normal play and during the active pause
    // (deviations #59), and a second click computes from the first one's value. Nothing is stored: the copy
    // is rebuilt from World::pendingCommands() on each call. Absolute commands fold last-write-wins, deltas
    // sum with the sim's clamp. Each command runs through the sim's own rule (World::applyToHouse,
    // World::accepts), so one the sim would drop (foreign or unfinished house, wrong type, bad ware) is
    // skipped, and one it still rejects at its tick leaves the queue: the view falls back to the sim state
    // without a trace.
    //
    // Covered: SetRepair, SetClosedForWorker, SetDeliveryMode, SetWoodcutterMode, SetHouseAccept,
    // SetHouseTakeOut, SetBarracksRecruitAccept, SetWareOrder, SetMarketWares, SetRallyPoint, and below
    // SetUnitChoice and SetWareDistribution. Not SetMarketAmount: the sim trades at once, so the result
    // needs its exchange.
    //
    // Empty when `id` is not a living house.
    [[nodiscard]] std::optional<sim::House> pendingHouse(const sim::World& world,
                                                         sim::EntityId<sim::House> id);

    // World::unitChoice and World::wareDistribution with `hand`'s queued SetUnitChoice and
    // SetWareDistribution folded in.
    [[nodiscard]] sim::UnitType pendingUnitChoice(const sim::World& world, std::uint8_t hand,
                                                  sim::UnitChooser chooser);
    [[nodiscard]] std::uint8_t pendingWareDistribution(const sim::World& world, std::uint8_t hand,
                                                       std::size_t row, std::size_t slot);

}
