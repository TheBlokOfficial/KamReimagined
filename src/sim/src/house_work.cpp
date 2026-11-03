#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

// A worker's indoor production cycle (economy-g1-production.md C1, C2, C6; economy-work-task.md E4 §1-2).

namespace kr::sim {

    namespace {

        // C1: a product whose output slot holds this many blocks the start.
        constexpr std::uint16_t kMaxWareOut = 5;

        // The slot of `ware` among a house type's input or output wares, or kHouseWareSlots without one.
        [[nodiscard]] std::size_t slotOf(const std::vector<std::uint8_t>& slots, std::uint8_t ware) noexcept {
            const auto slot = static_cast<std::size_t>(std::ranges::find(slots, ware) - slots.begin());
            return slot < slots.size() ? std::min(slot, data::kHouseWareSlots) : data::kHouseWareSlots;
        }

        // C1: an indoor plan (the field work is G1-7's), its inputs in the house and each product's output
        // below kMaxWareOut.
        [[nodiscard]] bool canStart(const House& house, const data::HouseEconomy& economy) noexcept {
            if (!economy.fieldWork.empty() || economy.houseSteps.empty()) {
                return false;
            }
            for (const data::WareAmount& input : economy.consumes) {
                const std::size_t slot = slotOf(economy.inputs, input.ware);
                if (slot == data::kHouseWareSlots || house.wareIn[slot] < input.count) {
                    return false;
                }
            }
            return std::ranges::all_of(economy.produces, [&](std::uint8_t ware) {
                const std::size_t slot = slotOf(economy.outputs, ware);
                return slot != data::kHouseWareSlots && house.wareOut[slot] < kMaxWareOut;
            });
        }

        // C2: Ti = frames * repeat, both integers, so KaM Remake's Round never has a fraction here.
        [[nodiscard]] std::uint32_t stepTicks(const data::HouseEconomy& economy, std::size_t step) noexcept {
            const data::WorkHouseStep& houseStep = economy.houseSteps[step];
            return std::uint32_t{economy.workFrames[static_cast<std::size_t>(houseStep.action)]} *
                   houseStep.repeat;
        }

        // The wait before step `step` starts its successor: T0-1 for the first, Ti-2 after, at least 1.
        [[nodiscard]] std::uint32_t stepWait(const data::HouseEconomy& economy, std::size_t step) noexcept {
            const std::uint32_t ticks = stepTicks(economy, step);
            const std::uint32_t cut = step == 0 ? 1 : 2;
            return ticks > cut ? ticks - cut : 1;
        }

    }

    // After updateGoHome, so the stay after the entry ends in the tick the first ask comes (W7): a task
    // released in a tick is followed by the next one in the same tick (E4 §2).
    void World::updateWork(Unit& unit) {
        if (!unit.insideHouse || unit.home.empty()) {
            return;
        }
        if (std::holds_alternative<NoTask>(unit.task)) {
            unit.task = WorkTask{};
        }
        auto* task = std::get_if<WorkTask>(&unit.task);
        if (task == nullptr || (task->ticksLeft > 0 && --task->ticksLeft > 0)) {
            return;
        }
        House& house = *m_houses.get(unit.home);
        // assignWorker gave the unit this home only for a type with an economy entry.
        const data::HouseEconomy& economy = m_houseEconomy[house.type];
        if (task->phase == WorkPhase::Rest) {
            if (!canStart(house, economy)) {
                *task = WorkTask{
                    .ticksLeft =
                        static_cast<std::uint32_t>(std::max<std::int32_t>(economy.workerRest, 1)) * 10};
                return;
            }
            // C2, C6: the inputs go now and never come back.
            for (const data::WareAmount& input : economy.consumes) {
                house.wareIn[slotOf(economy.inputs, input.ware)] -= input.count;
            }
            house.workState = HouseWorkState::Work;
            *task = WorkTask{.phase = WorkPhase::Work, .step = 0, .ticksLeft = stepWait(economy, 0)};
            return;
        }
        ++task->step;
        if (task->step < economy.houseSteps.size()) {
            task->ticksLeft = stepWait(economy, task->step);
            return;
        }
        if (task->step == economy.houseSteps.size()) {
            task->ticksLeft = 1;
            return;
        }
        // canStart found every product's slot.
        for (const std::uint8_t ware : economy.produces) {
            std::uint16_t& out = house.wareOut[slotOf(economy.outputs, ware)];
            out = static_cast<std::uint16_t>(std::clamp(out + economy.resProduction, 0, 0xFFFF));
        }
        house.workState = HouseWorkState::Idle;
        *task = WorkTask{.ticksLeft = static_cast<std::uint32_t>(std::max(economy.workerRest * 10 - 1, 1))};
    }

}
