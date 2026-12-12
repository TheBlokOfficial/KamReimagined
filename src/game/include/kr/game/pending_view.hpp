#pragma once

#include <kr/sim/build_query.hpp>
#include <kr/sim/world.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace kr::game {

    // The read side of the command queue (command-feedback recon, in git history): the house as it will be
    // once the queued commands of its owner ran, so a panel shows a click at once, in normal play and during
    // the active pause (deviations #59), and a second click computes from the first one's value. Nothing is
    // stored: the copy is rebuilt from the queue argument on each call (callers pass
    // World::pendingCommands(), plus any command not yet in the world's queue). Absolute commands fold
    // last-write-wins, deltas sum with the sim's clamp. Each command runs through the sim's own rule
    // (World::applyToHouse, World::accepts), so one the sim would drop (foreign or unfinished house, wrong
    // type, bad ware) is skipped, and one it still rejects at its tick leaves the queue: the view falls back
    // to the sim state without a trace.
    //
    // Covered: SetRepair, SetClosedForWorker, SetDeliveryMode, SetWoodcutterMode, SetHouseAccept,
    // SetHouseTakeOut, SetBarracksRecruitAccept, SetWareOrder, SetMarketWares, SetRallyPoint, and below
    // SetUnitChoice and SetWareDistribution. Not SetMarketAmount: the sim trades at once, so the result
    // needs its exchange.
    //
    // Empty when `id` is not a living house.
    [[nodiscard]] std::optional<sim::House> pendingHouse(const sim::World& world,
                                                         std::span<const sim::IssuedCommand> queue,
                                                         sim::EntityId<sim::House> id);

    // A field plan command's result on one tile of one hand: the plan it leaves there, or none when it
    // removes it.
    struct FieldPlanChange {
        std::uint8_t hand = 0;
        sim::TilePos tile;
        std::optional<sim::PlanKind> kind;
    };

    // The plans as they will be once the queued plan commands ran (PlaceHousePlan, RemoveHousePlan,
    // AddFieldPlan, RemoveFieldPlan, of every hand, in queue order). It is the placement query's input, so a
    // new command is checked against the queue by the sim's own rule (checkHousePlan, canPlanField): a
    // second plan on a tile already planned in the queue is refused as it is on a real plan. A queued
    // command the sim refuses at its tick is refused here at the same point of the queue, so it leaves no
    // ghost. The ghosts (houses, field changes) are what the ground decals draw. Valid while `world` lives
    // and its queue is unchanged.
    class PendingPlans final : public sim::BuildQueryInputs {
    public:
        PendingPlans(const sim::World& world, std::span<const sim::IssuedCommand> queue);

        [[nodiscard]] std::span<const sim::PlanOnTile> plansAt(sim::TilePos tile) const noexcept override;
        // The world's own (sim::WorldBuildInputs), as the queue reveals nothing.
        [[nodiscard]] bool revealed(std::uint8_t hand, sim::TilePos tile) const noexcept override;
        // The hand's view of the ground, as the sim's plan commands read it.
        [[nodiscard]] bool live() const noexcept override { return false; }

        // House plans the queue adds, and the world's own that it removes.
        [[nodiscard]] std::span<const sim::HousePlan> addedHouses() const noexcept { return m_added; }
        [[nodiscard]] std::span<const sim::HousePlan> removedHouses() const noexcept { return m_removed; }
        [[nodiscard]] std::span<const FieldPlanChange> fieldChanges() const noexcept { return m_fields; }

    private:
        std::vector<sim::PlanOnTile>& touch(sim::TilePos tile);
        void placeHouse(std::uint8_t hand, const sim::PlaceHousePlan& command);
        void removeHouse(std::uint8_t hand, sim::TilePos tile);
        void changeField(std::uint8_t hand, sim::TilePos tile, std::optional<sim::PlanKind> kind);
        // The on-map footprint tiles of `plan`, as the sim indexes them.
        [[nodiscard]] std::vector<sim::TilePos> footprint(const sim::HousePlan& plan) const;

        const sim::World* m_world;
        std::map<std::pair<std::int32_t, std::int32_t>, std::vector<sim::PlanOnTile>> m_tiles;
        std::vector<sim::HousePlan> m_added;
        std::vector<sim::HousePlan> m_removed;
        std::vector<FieldPlanChange> m_fields;
    };

    // World::unitChoice and World::wareDistribution with `hand`'s queued SetUnitChoice and
    // SetWareDistribution in queue folded in.
    [[nodiscard]] sim::UnitType pendingUnitChoice(const sim::World& world,
                                                  std::span<const sim::IssuedCommand> queue,
                                                  std::uint8_t hand, sim::UnitChooser chooser);
    [[nodiscard]] std::uint8_t pendingWareDistribution(const sim::World& world,
                                                       std::span<const sim::IssuedCommand> queue,
                                                       std::uint8_t hand, std::size_t row, std::size_t slot);

}
