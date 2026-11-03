#include <kr/core/isqrt.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <variant>
#include <vector>

// A worker's indoor production cycle (economy-g1-production.md C1, C2, C6; economy-work-task.md E4 §1-2)
// and a woodcutter's field-work plan (T1-T4; economy-trees.md §1).

namespace kr::sim {

    namespace {

        // C1: a product whose output slot holds this many blocks the start.
        constexpr std::uint16_t kMaxWareOut = 5;
        // T1: KaM Remake's woodcutter MiningRange, in tiles from the house entrance.
        constexpr std::int32_t kWoodcutterRange = 10;
        // T3: felling wins outright above this many trees.
        constexpr std::size_t kChopAlwaysAbove = 8;

        // A tree to fell or a spot to plant, with the tile the woodcutter stands on.
        struct FieldSpot {
            TilePos target;
            TilePos stand;
        };

        // T4: a weighted draw, weight 100 / distance from `centre` to the stand tile and 200 on the centre,
        // in 1/256 steps: isqrt of the squared distance times 256^2 is the distance times 256.
        [[nodiscard]] const FieldSpot& pickSpot(const std::vector<FieldSpot>& spots, TilePos centre,
                                                core::RandomStream& random) {
            std::vector<std::int32_t> weights;
            std::int32_t total = 0;
            for (const FieldSpot& spot : spots) {
                const std::int64_t dx = spot.stand.x - centre.x;
                const std::int64_t dy = spot.stand.y - centre.y;
                const auto squared = static_cast<std::uint64_t>(dx * dx + dy * dy);
                weights.push_back(
                    squared == 0
                        ? 200 * 256
                        : static_cast<std::int32_t>(100U * 256U * 256U / core::isqrt(squared * 256U * 256U)));
                total += weights.back();
            }
            std::int32_t roll = random.below(total);
            std::size_t index = 0;
            while (roll >= weights[index]) {
                roll -= weights[index++];
            }
            return spots[index];
        }

        // The slot of `ware` among a house type's input or output wares, or kHouseWareSlots without one.
        [[nodiscard]] std::size_t slotOf(const std::vector<std::uint8_t>& slots, std::uint8_t ware) noexcept {
            const auto slot = static_cast<std::size_t>(std::ranges::find(slots, ware) - slots.begin());
            return slot < slots.size() ? std::min(slot, data::kHouseWareSlots) : data::kHouseWareSlots;
        }

        // C1: an indoor plan, its inputs in the house and each product's output below kMaxWareOut.
        [[nodiscard]] bool canStart(const House& house, const data::HouseEconomy& economy) noexcept {
            if (economy.houseSteps.empty()) {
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

    // KaM Remake ChooseCuttingDirection: of the four tiles around the tree's vertex, in the order up-left,
    // up, left, the tree's own, the reachable one whose centre is nearest the vertex's height; one in the
    // vertex's row lower than the vertex loses to any other ("the axe would hit the ground"). Heights are
    // compared as four times the centre, the sum of the tile's corners.
    std::optional<TilePos> World::cuttingPoint(TilePos tree, AreaId area) const noexcept {
        constexpr std::array<TilePos, 4> kSides{{{-1, -1}, {0, -1}, {-1, 0}, {0, 0}}};
        const std::int32_t vertex = 4 * std::int32_t{m_terrain.heightAt(tree.x, tree.y)};
        std::optional<TilePos> best;
        std::int32_t bestValue = 0;
        for (const TilePos side : kSides) {
            const TilePos tile{.x = tree.x + side.x, .y = tree.y + side.y};
            if (!m_terrain.containsTile(tile.x, tile.y) ||
                !m_passability.passable(tile.x, tile.y, Passability::Walk) ||
                m_passability.walkConnectAt(tile.x, tile.y, Passability::Walk) != area) {
                continue;
            }
            const std::int32_t slope =
                m_terrain.heightAt(tile.x, tile.y) + m_terrain.heightAt(tile.x + 1, tile.y) +
                m_terrain.heightAt(tile.x, tile.y + 1) + m_terrain.heightAt(tile.x + 1, tile.y + 1) - vertex;
            const std::int32_t value =
                std::abs(slope) + (side.y == 0 && slope < 0 ? 4 * (Terrain::kMaxHeight + 1) : 0);
            if (!best || value < bestValue) {
                best = tile;
                bestValue = value;
            }
        }
        return best;
    }

    // T1-T3 over the tiles in range in row-scan order (C7).
    WorkTask World::planFieldWork(EntityId<Unit> id, const House& house,
                                  const data::HouseEconomy& economy) const {
        const TilePos door{.x = house.x + m_houseTypes.types[house.type].entranceOffsetX(), .y = house.y + 1};
        const AreaId area = m_terrain.containsTile(door.x, door.y)
                                ? m_passability.walkConnectAt(door.x, door.y, Passability::Walk)
                                : kNoArea;
        const auto work = [&](data::FieldWorkKind kind) {
            return std::ranges::find(economy.fieldWork, kind, &data::FieldWork::kind) !=
                   economy.fieldWork.end();
        };
        const bool canChop = work(data::FieldWorkKind::Chop);
        const bool canPlant = work(data::FieldWorkKind::Plant);
        std::vector<FieldSpot> trees;
        std::vector<FieldSpot> stumps;
        std::vector<FieldSpot> empty;
        for (std::int32_t y = door.y - kWoodcutterRange; area != kNoArea && y <= door.y + kWoodcutterRange;
             ++y) {
            for (std::int32_t x = door.x - kWoodcutterRange; x <= door.x + kWoodcutterRange; ++x) {
                const std::int32_t dx = std::abs(x - door.x);
                const std::int32_t dy = std::abs(y - door.y);
                if (100 * std::max(dx, dy) + 41 * std::min(dx, dy) > 100 * kWoodcutterRange ||
                    !m_terrain.containsTile(x, y)) {
                    continue;
                }
                const TilePos tile{.x = x, .y = y};
                const std::uint8_t object = m_terrain.objectAt(x, y);
                const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(x, y));
                const auto tree = std::ranges::lower_bound(m_trees, index, {}, &TreeAge::tile);
                // A falling tree has left m_trees already.
                if (canChop && tree != m_trees.end() && tree->tile == index &&
                    tree->age >= m_treeRules.fullAge() && m_treeRules.felling(object).stump != 255) {
                    if (const std::optional<TilePos> stand = cuttingPoint(tile, area)) {
                        trees.push_back({.target = tile, .stand = *stand});
                    }
                }
                if (canPlant && canPlantAt(tile, area)) {
                    (m_treeRules.isStump(object) ? stumps : empty).push_back({.target = tile, .stand = tile});
                }
            }
        }
        const auto random = [&](WorkSalt salt) {
            return core::RandomStream(core::RngKey{.seed = m_seed,
                                                   .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                                   .salt = static_cast<std::uint16_t>(salt),
                                                   .subject = id.slot,
                                                   .nonce = m_tick});
        };
        // T3: a full trunk output forces planting; felling wins above 8 trees, with no spot, or with
        // probability n / (n + p/15).
        const std::size_t spots = stumps.size() + empty.size();
        const auto trunk =
            std::ranges::find(economy.fieldWork, data::FieldWorkKind::Chop, &data::FieldWork::kind);
        const std::size_t trunkSlot = trunk != economy.fieldWork.end() && trunk->product
                                          ? slotOf(economy.outputs, *trunk->product)
                                          : data::kHouseWareSlots;
        bool plant = trunkSlot != data::kHouseWareSlots && house.wareOut[trunkSlot] >= kMaxWareOut;
        if (!plant && trees.size() <= kChopAlwaysAbove && spots > 0) {
            const auto chopShare = static_cast<std::int32_t>(15 * trees.size());
            plant = random(WorkSalt::ChopOrPlant).below(chopShare + static_cast<std::int32_t>(spots)) >=
                    chopShare;
        }
        const std::vector<FieldSpot>& list = !plant ? trees : (stumps.empty() ? empty : stumps);
        if (list.empty()) {
            return {};
        }
        core::RandomStream targetRandom = random(WorkSalt::PlanTarget);
        const FieldSpot& spot = pickSpot(list, door, targetRandom);
        return {.phase = WorkPhase::Field,
                .field = plant ? FieldAction::Plant : FieldAction::Chop,
                .target = spot.target,
                .stand = spot.stand,
                .sapling = plant ? pickSapling(id, treeTypeAt(spot.target)) : std::uint8_t{0}};
    }

    // After updateGoHome, so the stay after the entry ends in the tick the first ask comes (W7): a task
    // released in a tick is followed by the next one in the same tick (E4 §2).
    void World::updateWork(EntityId<Unit> id, Unit& unit) {
        if (!unit.insideHouse || unit.home.empty()) {
            return;
        }
        if (std::holds_alternative<NoTask>(unit.task)) {
            unit.task = WorkTask{};
        }
        auto* task = std::get_if<WorkTask>(&unit.task);
        // G1-7b runs a Field plan.
        if (task == nullptr || task->phase == WorkPhase::Field ||
            (task->ticksLeft > 0 && --task->ticksLeft > 0)) {
            return;
        }
        House& house = *m_houses.get(unit.home);
        // assignWorker gave the unit this home only for a type with an economy entry.
        const data::HouseEconomy& economy = m_houseEconomy[house.type];
        if (task->phase == WorkPhase::Rest) {
            const std::uint32_t retry =
                static_cast<std::uint32_t>(std::max<std::int32_t>(economy.workerRest, 1)) * 10;
            // C1: a house with field work plans first (T3); the plan's only product gate is T3's.
            if (!economy.fieldWork.empty()) {
                *task = planFieldWork(id, house, economy);
                if (task->phase == WorkPhase::Rest) {
                    task->ticksLeft = retry;
                }
                return;
            }
            if (!canStart(house, economy)) {
                *task = WorkTask{.ticksLeft = retry};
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
