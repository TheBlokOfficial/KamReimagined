#include "door_walk.hpp"
#include "unit_idle.hpp"
#include "ware_slot.hpp"

#include <kr/core/isqrt.hpp>
#include <kr/core/random.hpp>
#include <kr/sim/house_animation.hpp>
#include <kr/sim/ore_dig.hpp>
#include <kr/sim/pathfinder.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/stone_dig.hpp>
#include <kr/sim/walk_area.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <optional>
#include <span>
#include <variant>
#include <vector>

// A worker's indoor production cycle (economy-g1-production.md C1, C2, C6; economy-work-task.md E4 §1-2)
// and a woodcutter's field-work plan (T1-T4; economy-trees.md §1), and the work animation they show
// (house-render.md §3.2).

namespace kr::sim {

    namespace {

        // C1: a product whose output slot holds this many blocks the start.
        constexpr std::uint16_t kMaxWareOut = 5;
        // T3: felling wins outright above this many trees.
        constexpr std::size_t kChopAlwaysAbove = 8;
        // The Work frame a chop holds before and after the fall; a plant holds frame 0 (KaM Remake TM:301,
        // 303, 329; economy-woodcutter-render.md Q1).
        constexpr std::uint32_t kChopStillFrame = 5;
        // B2: a beast older than this is released.
        constexpr std::uint8_t kBeastReleaseAge = 3;

        // B2: one drawn slot ages by 1, then the highest slot past kBeastReleaseAge is released and starts
        // over at 0. Whether a beast was released.
        [[nodiscard]] bool ageBeasts(std::array<std::uint8_t, 5>& ages, core::RandomStream& random) {
            ++ages[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(ages.size())))];
            for (std::size_t slot = ages.size(); slot-- > 0;) {
                if (ages[slot] > kBeastReleaseAge) {
                    ages[slot] = 0;
                    return true;
                }
            }
            return false;
        }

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

        // C1, C6: `consumes` are in the house and each of `produces` has its output below kMaxWareOut.
        [[nodiscard]] bool canMake(const House& house, const data::HouseEconomy& economy,
                                   std::span<const data::WareAmount> consumes,
                                   std::span<const std::uint8_t> produces) noexcept {
            for (const data::WareAmount& input : consumes) {
                const std::size_t slot = slotOf(economy.inputs, input.ware);
                if (slot == data::kHouseWareSlots || house.wareIn[slot] < input.count) {
                    return false;
                }
            }
            return std::ranges::all_of(produces, [&](std::uint8_t ware) {
                const std::size_t slot = slotOf(economy.outputs, ware);
                return slot != data::kHouseWareSlots && house.wareOut[slot] < kMaxWareOut;
            });
        }

        // C1: an indoor plan with fixed wares that can make them now.
        [[nodiscard]] bool canStart(const House& house, const data::HouseEconomy& economy) noexcept {
            return !economy.houseSteps.empty() && canMake(house, economy, economy.consumes, economy.produces);
        }

        // O3: from the slot after the last pick, wrapping, the first ordered slot whose recipe can be made
        // now; a slot that cannot is skipped, so one missing input never blocks another ware.
        [[nodiscard]] std::optional<std::size_t> pickOrder(const House& house,
                                                           const data::HouseEconomy& economy) noexcept {
            if (economy.houseSteps.empty()) {
                return std::nullopt;
            }
            for (std::size_t k = 0; k < data::kHouseWareSlots; ++k) {
                // The loader gives an order house one recipe per output slot.
                const std::size_t slot = (house.lastOrderProduced + k) % data::kHouseWareSlots;
                if (slot < economy.recipes.size() && house.order[slot] > 0 &&
                    canMake(house, economy, economy.recipes[slot], std::span(&economy.outputs[slot], 1))) {
                    return slot;
                }
            }
            return std::nullopt;
        }

        // C2: Tk = frames * repeat rounded half to even, as KaM Remake's Round does, in integers.
        [[nodiscard]] std::uint32_t stepTicks(const data::HouseEconomy& economy, std::size_t step) noexcept {
            const data::WorkHouseStep& houseStep = economy.houseSteps[step];
            const std::uint64_t scaled =
                std::uint64_t{economy.workFrames[static_cast<std::size_t>(houseStep.action)]} *
                houseStep.repeat.numerator;
            const std::uint64_t denominator = houseStep.repeat.denominator;
            const std::uint64_t whole = scaled / denominator;
            const std::uint64_t twiceRest = 2 * (scaled % denominator);
            const bool up = twiceRest > denominator || (twiceRest == denominator && whole % 2 == 1);
            return static_cast<std::uint32_t>(whole + (up ? 1 : 0));
        }

        // C2: the wait before step k starts its successor, at least 1: T0-1 for the first; Tk-1 for k <= N-10
        // and Tk-2 after (KaM Remake's task phase 9+k against the action count N), so only plans of more
        // than 10 steps have any Tk-1 after the first.
        [[nodiscard]] std::uint32_t stepWait(const data::HouseEconomy& economy, std::size_t step) noexcept {
            const std::uint32_t ticks = stepTicks(economy, step);
            const std::uint32_t cut = step == 0 || step + 10 <= economy.houseSteps.size() ? 1 : 2;
            return ticks > cut ? ticks - cut : 1;
        }

        // The frames of a field kind's work animation (Work, Work1 or Work2) facing `direction`.
        [[nodiscard]] std::uint32_t workFrames(const data::UnitCombatTraits& traits,
                                               data::UnitAction animation, Direction direction) noexcept {
            return traits.frames(animation, static_cast<data::UnitDirection>(direction));
        }

        [[nodiscard]] const data::UnitCombatTraits*
        traitsOf(const std::vector<data::UnitCombatTraits>& traits, const Unit& unit) noexcept {
            const auto type = static_cast<std::size_t>(unit.type);
            return type < traits.size() ? &traits[type] : nullptr;
        }

        // A work phase's ticks facing `direction`: fixed, or its cycles of the animation's frames (at least
        // 1).
        [[nodiscard]] std::uint32_t phaseTicks(const data::FieldWorkPhase& phase,
                                               const data::UnitCombatTraits* traits,
                                               Direction direction) noexcept {
            if (phase.ticks != 0) {
                return phase.ticks;
            }
            const std::uint32_t frames =
                traits != nullptr ? workFrames(*traits, phase.animation, direction) : 0U;
            return std::uint32_t{phase.cycles} * std::max(frames, 1U);
        }

        // The ticks of all of a field kind's work phases, at least 1.
        [[nodiscard]] std::uint32_t workTicks(const data::FieldWork& work,
                                              const data::UnitCombatTraits* traits,
                                              Direction direction) noexcept {
            std::uint32_t total = 0;
            for (const data::FieldWorkPhase& phase : work.phases) {
                total += phaseTicks(phase, traits, direction);
            }
            return std::max(total, 1U);
        }

        void playWorkPhase(Unit& unit, const data::FieldWorkPhase& phase) noexcept {
            unit.action =
                StayAction{.ticksLeft = 0, .locked = true, .anim = phase.animation, .animate = true};
            unit.animStep = 0;
        }

        // With `left` ticks of the Work step to go, starts the later phase that begins there, from its first
        // frame; the first phase starts with the step.
        void startWorkPhase(Unit& unit, const data::FieldWork& work, const data::UnitCombatTraits* traits,
                            std::uint32_t left) noexcept {
            std::uint32_t rest = 0;
            for (std::size_t phase = work.phases.size(); phase-- > 1;) {
                rest += phaseTicks(work.phases[phase], traits, unit.direction);
                if (rest >= left) {
                    if (rest == left) {
                        playWorkPhase(unit, work.phases[phase]);
                    }
                    return;
                }
            }
        }

        // C3: the woodcutter faces the tree's vertex from its cutting point; C4: a planter faces N; W4: a
        // stonemason faces the stone, N, and a farmer keeps the direction it walked in, or takes the first
        // from N whose work animation (`traits`' `animation`) has more than one frame when that one has none.
        [[nodiscard]] Direction workFacing(const WorkTask& task, Direction current,
                                           const data::UnitCombatTraits* traits,
                                           data::UnitAction animation) noexcept {
            switch (task.field) {
            case FieldAction::Plant:
            case FieldAction::Stone:
            case FieldAction::Wine:
                return Direction::N;
            case FieldAction::CornCut:
            case FieldAction::CornSow:
                for (std::uint8_t d = 0;
                     traits != nullptr && workFrames(*traits, animation, current) <= 1 && d < 8; ++d) {
                    if (workFrames(*traits, animation, static_cast<Direction>(d)) > 1) {
                        return static_cast<Direction>(d);
                    }
                }
                return current;
            case FieldAction::Fish:
                // W4: towards the catch tile, one step from the stand.
                for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                    if (neighbour(task.stand, static_cast<Direction>(d)) == task.target) {
                        return static_cast<Direction>(d);
                    }
                }
                return current;
            case FieldAction::None:
            case FieldAction::Chop:
                break;
            }
            if (task.stand.y < task.target.y) {
                return task.stand.x < task.target.x ? Direction::SE : Direction::SW;
            }
            return task.stand.x < task.target.x ? Direction::NE : Direction::NW;
        }

        // The Work frame held from the end of the swing until the stand after the effect ends.
        [[nodiscard]] std::uint32_t workStillFrame(FieldAction field) noexcept {
            return field == FieldAction::Chop ? kChopStillFrame : 0;
        }

        // KaM Remake TileIsLocked: a person in a locked action (a woodcutter at work, a fighter) holds
        // `tile`; an animal never does (economy-trees §1.2).
        [[nodiscard]] bool lockedAt(const World& world, TilePos tile) noexcept {
            const Unit* unit = world.units().get(world.unitAt(tile));
            return unit != nullptr && !isAnimal(*unit) && unit->isBusy();
        }

        // W2: `tile` holds a stone stage left to dig.
        [[nodiscard]] bool holdsStone(const Terrain& terrain, TilePos tile) noexcept {
            const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(tile.x, tile.y));
            return deposit && deposit->resource == data::DepositResource::Stone && !deposit->exhausted;
        }

        // E2: KaM Remake CanFindFishingWater, a water tile within diagonal distance `range` of `centre`
        // over the tiles, whatever the walk area.
        [[nodiscard]] bool waterWithin(const Terrain& terrain, const PassabilityCache& passability,
                                       TilePos centre, std::int32_t range) noexcept {
            for (std::int32_t y = centre.y - range; y <= centre.y + range; ++y) {
                for (std::int32_t x = centre.x - range; x <= centre.x + range; ++x) {
                    if (terrain.containsTile(x, y) &&
                        diagLength100(centre, {.x = x, .y = y}) <= 100 * range &&
                        passability.passable(x, y, Passability::Fish)) {
                        return true;
                    }
                }
            }
            return false;
        }

        // E2: a mine's reason, from its ore.
        [[nodiscard]] HouseExhaustion oreExhaustion(data::DepositResource ore) noexcept {
            switch (ore) {
            case data::DepositResource::Iron:
                return HouseExhaustion::Iron;
            case data::DepositResource::Gold:
                return HouseExhaustion::Gold;
            case data::DepositResource::Stone:
            case data::DepositResource::Coal:
                break;
            }
            return HouseExhaustion::Coal;
        }

        // F1: a ripe field's age.
        constexpr std::uint8_t kRipeAge = 255;

        // W2: the age of the `kind` field on `tile` with no overlay on its ground; none for another tile.
        [[nodiscard]] std::optional<std::uint8_t> fieldAge(const World& world, TilePos tile,
                                                           FieldKind kind) noexcept {
            const std::optional<FieldEntry> field = world.fieldAt(tile);
            if (!field || field->kind != kind ||
                world.terrain().overlayAt(tile.x, tile.y) != TileOverlay::None) {
                return std::nullopt;
            }
            return field->age;
        }

        // G5 W1, W2: the results' "weapons produced" counts every arms ware made, horses included; the
        // set is the wares.json `arms` group, what a barracks takes. Every ware also counts for the charts.
        void countProduced(HandStats& stats, const data::WareTable& wares, std::uint8_t ware,
                           std::int8_t count) noexcept {
            if (count <= 0 || ware >= kWareCount) {
                return;
            }
            stats.waresProduced[ware] += static_cast<std::uint32_t>(count);
            if (isArmsWare(wares, ware)) {
                stats.warfareProduced += static_cast<std::uint32_t>(count);
            }
        }

    }

    // KaM Remake ChooseCuttingDirection: of the four tiles around the tree's vertex, in the order up-left,
    // up, left, the tree's own, the reachable one whose centre is nearest the vertex's height; one in the
    // vertex's row lower than the vertex loses to any other ("the axe would hit the ground"). Heights are
    // compared as four times the centre, the sum of the tile's corners. KaM Remake TileIsGoodToCutTree: none
    // while a reachable one of them is locked.
    std::optional<TilePos> World::cuttingPoint(TilePos tree, AreaId area) const noexcept {
        constexpr std::array<TilePos, 4> kSides{{{-1, -1}, {0, -1}, {-1, 0}, {0, 0}}};
        const std::int32_t vertex = 4 * std::int32_t{terrain().heightAt(tree.x, tree.y)};
        std::optional<TilePos> best;
        std::int32_t bestValue = 0;
        for (const TilePos side : kSides) {
            const TilePos tile{.x = tree.x + side.x, .y = tree.y + side.y};
            if (!terrain().containsTile(tile.x, tile.y) ||
                !m_terrainState.passability().passable(tile.x, tile.y, Passability::Walk) ||
                m_terrainState.passability().walkConnectAt(tile.x, tile.y, Passability::Walk) != area) {
                continue;
            }
            if (lockedAt(*this, tile)) {
                return std::nullopt;
            }
            const std::int32_t slope =
                terrain().heightAt(tile.x, tile.y) + terrain().heightAt(tile.x + 1, tile.y) +
                terrain().heightAt(tile.x, tile.y + 1) + terrain().heightAt(tile.x + 1, tile.y + 1) - vertex;
            const std::int32_t value =
                std::abs(slope) + (side.y == 0 && slope < 0 ? 4 * (Terrain::kMaxHeight + 1) : 0);
            if (!best || value < bestValue) {
                best = tile;
                bestValue = value;
            }
        }
        return best;
    }

    std::optional<TilePos> World::fellingStand(TilePos tree, AreaId area) const noexcept {
        const auto index = static_cast<std::uint32_t>(terrain().tileIndex(tree.x, tree.y));
        const auto found = std::ranges::lower_bound(m_trees, index, {}, &TreeAge::tile);
        // A falling tree has left m_trees already.
        if (found == m_trees.end() || found->tile != index || found->age < m_treeRules.fullAge() ||
            m_treeRules.felling(terrain().objectAt(tree.x, tree.y)).stump == 255) {
            return std::nullopt;
        }
        return cuttingPoint(tree, area);
    }

    bool World::canWorkAt(const WorkTask& task, AreaId area) const noexcept {
        switch (task.field) {
        case FieldAction::Chop:
            return fellingStand(task.target, area).has_value();
        case FieldAction::Plant:
            return canPlantAt(task.target, area) && !lockedAt(*this, task.target);
        case FieldAction::Stone:
            // W5: the stone is left and its stand reachable and free.
            return holdsStone(terrain(), task.target) &&
                   m_terrainState.passability().passable(task.stand.x, task.stand.y, Passability::Walk) &&
                   m_terrainState.passability().walkConnectAt(task.stand.x, task.stand.y,
                                                              Passability::Walk) == area &&
                   !lockedAt(*this, task.stand);
        case FieldAction::CornCut:
        case FieldAction::CornSow: {
            // W5: a cut also holds on a field cut meanwhile, which it sows on arrival.
            const std::optional<std::uint8_t> age = fieldAge(*this, task.target, FieldKind::Corn);
            return age && (*age == 0 || (*age == kRipeAge && task.field == FieldAction::CornCut)) &&
                   !lockedAt(*this, task.target);
        }
        case FieldAction::Wine:
            return fieldAge(*this, task.target, FieldKind::Wine) == kRipeAge && !lockedAt(*this, task.target);
        case FieldAction::Fish:
            // W5: a shoal with fish is left in the catch tile's water and the stand is reachable and free.
            return !fishShoal(task.target).empty() &&
                   m_terrainState.passability().passable(task.stand.x, task.stand.y, Passability::Walk) &&
                   m_terrainState.passability().walkConnectAt(task.stand.x, task.stand.y,
                                                              Passability::Walk) == area &&
                   !lockedAt(*this, task.stand);
        case FieldAction::None:
            break;
        }
        return false;
    }

    void World::setExhaustion(EntityId<House> home, House& house, HouseExhaustion reason) {
        if (reason == HouseExhaustion::None) {
            house.exhausted = reason;
        } else if (house.exhausted == HouseExhaustion::None) {
            house.exhausted = reason;
            m_events.emplace_back(
                HouseExhausted{.house = home, .type = house.type, .owner = house.owner, .reason = reason});
        }
    }

    // The planner of the house's field kinds (a lost plan's kind for C5); a kind without one plans nothing.
    WorkTask World::planFieldWork(EntityId<Unit> id, House& house, const data::HouseEconomy& economy,
                                  const WorkTask* lost) {
        const data::FieldWorkKind kind =
            lost != nullptr ? fieldWorkKind(lost->field) : economy.fieldWork.front().kind;
        switch (kind) {
        case data::FieldWorkKind::Chop:
        case data::FieldWorkKind::Plant:
            return planWoodcutterWork(id, house, economy, lost);
        case data::FieldWorkKind::Stone:
            return planStoneWork(id, house, economy, lost);
        case data::FieldWorkKind::CornCut:
        case data::FieldWorkKind::CornSow:
            return planFarmWork(id, house, economy, lost);
        case data::FieldWorkKind::Wine:
            return planWineWork(id, house, economy, lost);
        case data::FieldWorkKind::Fish:
            return planFishWork(id, house, economy, lost);
        }
        return {};
    }

    // The effect at the end of the swing. C5: a tree felled by another meanwhile loses the cycle; C4: the
    // sapling only on a spot that still suits; W6, D3: a stone dug out by another loses it.
    void World::fieldEffect(WorkTask& task, AreaId area) {
        switch (task.field) {
        case FieldAction::Chop:
            task.lostCycle = !fellTree(task.target);
            return;
        case FieldAction::Stone:
            task.lostCycle = !digStone(m_terrainState.legacyTerrain(), passabilityRules(), task.target,
                                       m_terrainState.legacyPending());
            return;
        case FieldAction::Plant:
            if (canPlantAt(task.target, area)) {
                static_cast<void>(plantTree(task.target, task.sapling));
            }
            return;
        case FieldAction::CornCut:
            // F4: only a ripe field gives corn, leaving stubble without a crop object.
            task.lostCycle = fieldAge(*this, task.target, FieldKind::Corn) != kRipeAge ||
                             !placeField(task.target, FieldKind::Corn, 0, true);
            return;
        case FieldAction::CornSow:
            // F4: a field still cut is sown and grows again; otherwise the cycle is lost, which a sow
            // never shows.
            if (fieldAge(*this, task.target, FieldKind::Corn) == 0) {
                static_cast<void>(placeField(task.target, FieldKind::Corn, 1, false));
            }
            return;
        case FieldAction::Wine:
            // W6: only a ripe vine gives grapes and grows again from its first stage.
            task.lostCycle = fieldAge(*this, task.target, FieldKind::Wine) != kRipeAge ||
                             !placeField(task.target, FieldKind::Wine, 1, false);
            return;
        case FieldAction::Fish:
            // S2: the catch takes one fish from the body's fullest shoal, which leaves once empty; W6: none
            // left loses the cycle.
            if (const EntityId<Unit> shoal = fishShoal(task.target); !shoal.empty()) {
                if (--m_units.get(shoal)->fishCount == 0) {
                    kill(shoal, kNoHand);
                }
                task.lostCycle = false;
            } else {
                task.lostCycle = true;
            }
            return;
        case FieldAction::None:
            return;
        }
    }

    EntityId<Unit> World::fishShoal(TilePos tile) const noexcept {
        const AreaId body =
            terrain().containsTile(tile.x, tile.y)
                ? m_terrainState.passability().walkConnectAt(tile.x, tile.y, Passability::Fish)
                : kNoArea;
        EntityId<Unit> best;
        if (body == kNoArea) {
            return best;
        }
        // S2: the highest count, the lower slot on a tie (slot order). A shoal already vanishing (emptied or
        // stuck) waits for its removal in its own update, so it holds no fish meanwhile.
        std::uint8_t most = 0;
        m_units.forEachAlive([&](EntityId<Unit> id, const Unit& unit) {
            if (unit.fishCount > most && !isDeadOrDying(unit) &&
                m_terrainState.passability().walkConnectAt(unit.tile.x, unit.tile.y, Passability::Fish) ==
                    body) {
                best = id;
                most = unit.fishCount;
            }
        });
        return best;
    }

    // W1-W3, W7 over the walk area in its row-major order (tile-index order).
    std::optional<TilePos> World::drawField(EntityId<Unit> id, const House& house,
                                            const data::HouseEconomy& economy, const WorkTask* lost,
                                            FieldKind kind, bool cut, bool ripe) {
        const TilePos door = doorOf(*this, house);
        std::vector<TilePos> near;
        std::vector<TilePos> far;
        for (const TilePos tile : walkAreaWithin(m_terrainState.passability(), door,
                                                 std::uint32_t{economy.fieldRange} * kWalkAreaStraightCost)) {
            const std::optional<std::uint8_t> age = fieldAge(*this, tile, kind);
            if (!age || !((*age == 0 && cut) || (*age == kRipeAge && ripe)) || lockedAt(*this, tile) ||
                (lost != nullptr && tile == lost->target)) {
                continue;
            }
            const std::int32_t dx = tile.x - door.x;
            const std::int32_t dy = tile.y - door.y;
            (dx * dx + dy * dy <= 25 ? near : far).push_back(tile);
        }
        // W3: the near fields first, the far ones only without any.
        const std::vector<TilePos>& list = near.empty() ? far : near;
        if (list.empty()) {
            return {};
        }
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::PlanTarget),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        return list[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(list.size())))];
    }

    WorkTask World::planFarmWork(EntityId<Unit> id, const House& house, const data::HouseEconomy& economy,
                                 const WorkTask* lost) {
        // W2: a full corn output leaves only fields to sow.
        const data::FieldWork* cut = fieldWorkOf(economy, FieldAction::CornCut);
        const std::size_t slot =
            cut != nullptr && cut->product ? slotOf(economy.outputs, *cut->product) : data::kHouseWareSlots;
        const bool canCut = slot != data::kHouseWareSlots && house.wareOut[slot] < kMaxWareOut;
        const std::optional<TilePos> tile =
            drawField(id, house, economy, lost, FieldKind::Corn, true, canCut);
        if (!tile) {
            return {};
        }
        // W2: the field's age decides the kind; W4: the farmer stands on it.
        return {.phase = WorkPhase::Field,
                .field = fieldAt(*tile)->age == 0 ? FieldAction::CornSow : FieldAction::CornCut,
                .target = *tile,
                .stand = *tile};
    }

    WorkTask World::planWineWork(EntityId<Unit> id, const House& house, const data::HouseEconomy& economy,
                                 const WorkTask* lost) {
        // W8: a fresh search waits while the wine output is full.
        if (lost == nullptr && !canMake(house, economy, {}, economy.produces)) {
            return {};
        }
        const std::optional<TilePos> tile = drawField(id, house, economy, lost, FieldKind::Wine, false, true);
        if (!tile) {
            return {};
        }
        // W4: the vintner stands on the ripe vine.
        return {.phase = WorkPhase::Field, .field = FieldAction::Wine, .target = *tile, .stand = *tile};
    }

    // W1-W3 over the walk area in its row-major order.
    WorkTask World::planStoneWork(EntityId<Unit> id, House& house, const data::HouseEconomy& economy,
                                  const WorkTask* lost) {
        // W8: a fresh search waits while the stone output is full.
        if (lost == nullptr && !canMake(house, economy, {}, economy.produces)) {
            return {};
        }
        const TilePos door = doorOf(*this, house);
        std::vector<TilePos> stands;
        // E2: the search that ignores busy stands, done in the same pass; it only decides the reason.
        bool anyBusy = false;
        for (const TilePos stand :
             walkAreaWithin(m_terrainState.passability(), door,
                            std::uint32_t{economy.fieldRange} * kWalkAreaStraightCost)) {
            if (stand.y >= 1 && holdsStone(terrain(), {.x = stand.x, .y = stand.y - 1}) &&
                (lost == nullptr || stand != lost->stand)) {
                if (lockedAt(*this, stand)) {
                    anyBusy = true;
                } else {
                    stands.push_back(stand);
                }
            }
        }
        if (lost == nullptr) {
            setExhaustion(m_units.get(id)->home, house,
                          stands.empty() && !anyBusy ? HouseExhaustion::Stone : HouseExhaustion::None);
        }
        if (stands.empty()) {
            return {};
        }
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::PlanTarget),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        const TilePos stand =
            stands[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(stands.size())))];
        return {.phase = WorkPhase::Field,
                .field = FieldAction::Stone,
                .target = {.x = stand.x, .y = stand.y - 1},
                .stand = stand};
    }

    // W1-W4 over the walk area in its row-major order, each stand's directions in Direction order.
    WorkTask World::planFishWork(EntityId<Unit> id, House& house, const data::HouseEconomy& economy,
                                 const WorkTask* lost) {
        // W8: a fresh search waits while the fish output is full.
        if (lost == nullptr && !canMake(house, economy, {}, economy.produces)) {
            return {};
        }
        const TilePos door = doorOf(*this, house);
        // E2: with neither a free nor a busy spot, "too far" without water in range, else "cannot catch".
        const auto report = [&](bool found) {
            if (lost == nullptr) {
                setExhaustion(m_units.get(id)->home, house,
                              found ? HouseExhaustion::None
                              : waterWithin(terrain(), m_terrainState.passability(), door, economy.fieldRange)
                                  ? HouseExhaustion::CannotCatch
                                  : HouseExhaustion::FishTooFar);
            }
        };
        // S1: the water bodies that hold a shoal with fish.
        std::vector<AreaId> bodies;
        m_units.forEachAlive([&](EntityId<Unit> /*shoal*/, const Unit& unit) {
            if (unit.fishCount > 0 && !isDeadOrDying(unit)) {
                bodies.push_back(
                    m_terrainState.passability().walkConnectAt(unit.tile.x, unit.tile.y, Passability::Fish));
            }
        });
        if (bodies.empty()) {
            report(false);
            return {};
        }
        std::ranges::sort(bodies);
        // W2: one candidate per stand and direction towards fish water, so a stand weighs its directions.
        std::vector<WorkTask> spots;
        // E2: the search that ignores busy stands, done in the same pass; it only decides the reason.
        bool anyBusy = false;
        for (const TilePos stand :
             walkAreaWithin(m_terrainState.passability(), door,
                            std::uint32_t{economy.fieldRange} * kWalkAreaStraightCost)) {
            const bool busy = lockedAt(*this, stand);
            for (std::uint8_t d = 0; d < kDirectionCount; ++d) {
                const TilePos target = neighbour(stand, static_cast<Direction>(d));
                if (!terrain().containsTile(target.x, target.y) ||
                    (lost != nullptr && stand == lost->stand && target == lost->target)) {
                    continue;
                }
                const AreaId body =
                    m_terrainState.passability().walkConnectAt(target.x, target.y, Passability::Fish);
                if (body == kNoArea || !std::ranges::binary_search(bodies, body)) {
                    continue;
                }
                if (busy) {
                    anyBusy = true;
                } else {
                    spots.push_back({.phase = WorkPhase::Field,
                                     .field = FieldAction::Fish,
                                     .target = target,
                                     .stand = stand});
                }
            }
        }
        report(!spots.empty() || anyBusy);
        if (spots.empty()) {
            return {};
        }
        core::RandomStream random(core::RngKey{.seed = m_seed,
                                               .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                               .salt = static_cast<std::uint16_t>(WorkSalt::PlanTarget),
                                               .subject = id.slot,
                                               .nonce = m_tick});
        return spots[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(spots.size())))];
    }

    // T1-T3 over the tiles in range in row-scan order (C7).
    WorkTask World::planWoodcutterWork(EntityId<Unit> id, House& house, const data::HouseEconomy& economy,
                                       const WorkTask* lost) {
        const TilePos door = doorOf(*this, house);
        const AreaId area =
            terrain().containsTile(door.x, door.y)
                ? m_terrainState.passability().walkConnectAt(door.x, door.y, Passability::Walk)
                : kNoArea;
        const auto work = [&](data::FieldWorkKind kind) {
            return std::ranges::find(economy.fieldWork, kind, &data::FieldWork::kind) !=
                   economy.fieldWork.end();
        };
        // C5: a new target keeps the lost plan's action; otherwise the mode (P10) limits it.
        const bool canChop = lost != nullptr ? lost->field == FieldAction::Chop
                                             : work(data::FieldWorkKind::Chop) &&
                                                   house.woodcutterMode != WoodcutterMode::PlantOnly;
        const bool canPlant = lost != nullptr ? lost->field == FieldAction::Plant
                                              : work(data::FieldWorkKind::Plant) &&
                                                    house.woodcutterMode != WoodcutterMode::FellOnly;
        bool anyTree = false;
        std::vector<FieldSpot> trees;
        std::vector<FieldSpot> stumps;
        std::vector<FieldSpot> empty;
        // T1: KaM Remake's MiningRange, in tiles from the house entrance.
        const std::int32_t range = economy.fieldRange;
        for (std::int32_t y = door.y - range; area != kNoArea && y <= door.y + range; ++y) {
            for (std::int32_t x = door.x - range; x <= door.x + range; ++x) {
                const std::int32_t dx = std::abs(x - door.x);
                const std::int32_t dy = std::abs(y - door.y);
                if (100 * std::max(dx, dy) + 41 * std::min(dx, dy) > 100 * range ||
                    !terrain().containsTile(x, y)) {
                    continue;
                }
                const TilePos tile{.x = x, .y = y};
                if (lost != nullptr && tile == lost->target) {
                    continue;
                }
                const auto index = static_cast<std::uint32_t>(terrain().tileIndex(x, y));
                // H6: a tree of any age counts against "no trees".
                anyTree = anyTree || std::ranges::binary_search(m_trees, index, {}, &TreeAge::tile);
                if (canChop) {
                    if (const std::optional<TilePos> stand = fellingStand(tile, area)) {
                        trees.push_back({.target = tile, .stand = *stand});
                    }
                }
                if (canPlant && canPlantAt(tile, area) && !lockedAt(*this, tile)) {
                    (m_treeRules.isStump(terrain().objectAt(x, y)) ? stumps : empty)
                        .push_back({.target = tile, .stand = tile});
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
        // probability n / (n + p/15). P10: FellOnly never plants and PlantOnly always does, with no draw.
        const std::size_t spots = stumps.size() + empty.size();
        const auto trunk =
            std::ranges::find(economy.fieldWork, data::FieldWorkKind::Chop, &data::FieldWork::kind);
        const std::size_t trunkSlot = trunk != economy.fieldWork.end() && trunk->product
                                          ? slotOf(economy.outputs, *trunk->product)
                                          : data::kHouseWareSlots;
        const bool trunksFull = trunkSlot != data::kHouseWareSlots && house.wareOut[trunkSlot] >= kMaxWareOut;
        bool plant =
            lost != nullptr ? lost->field == FieldAction::Plant : canPlant && (!canChop || trunksFull);
        if (lost == nullptr && !plant && trees.size() <= kChopAlwaysAbove && spots > 0) {
            const auto chopShare = static_cast<std::int32_t>(15 * trees.size());
            plant = random(WorkSalt::ChopOrPlant).below(chopShare + static_cast<std::int32_t>(spots)) >=
                    chopShare;
        }
        // The plan is the worker's at its home.
        const EntityId<House> home = m_units.get(id)->home;
        if (lost == nullptr && !canChop) {
            // P10: PlantOnly reports no spot to plant as exhaustion (Remake KM_UnitWorkPlan.pas:280-281) and
            // clears it on finding one.
            setExhaustion(home, house, spots > 0 ? HouseExhaustion::None : HouseExhaustion::NoTrees);
        } else if (lost == nullptr && anyTree) {
            // H6: reported once when setting out to fell, cleared by any tree; no spot to plant is no
            // exhaustion.
            house.exhausted = HouseExhaustion::None;
        } else if (lost == nullptr && canChop && !plant) {
            setExhaustion(home, house, HouseExhaustion::NoTrees);
        }
        // FellOnly with a full trunk output waits, as no plan may overfill it (C1).
        const std::vector<FieldSpot>& list = !plant ? trees : (stumps.empty() ? empty : stumps);
        if (list.empty() || (lost == nullptr && !plant && trunksFull)) {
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
        if (auto* field = std::get_if<WorkTask>(&unit.task);
            field != nullptr && field->phase == WorkPhase::Field) {
            updateFieldWork(id, unit, *field);
            return;
        }
        // A recruit only rests in its barracks (B2): it has no work cycle.
        if (!unit.insideHouse || unit.home.empty() || m_houses.get(unit.home)->worker != id) {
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
            // I2: between two cycles a hungry worker goes to an inn first; with none in reach it walks out
            // and back (I8).
            if (startEat(id, unit) || startHungryWalk(unit)) {
                return;
            }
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
            // C7: a workshop does not look for work while its outputs hold kMaxWareOut wares together.
            if (m_houseTypes.types[house.type].outputSumLimit &&
                std::accumulate(house.wareOut.begin(), house.wareOut.end(), std::uint32_t{0}) >=
                    kMaxWareOut) {
                *task = WorkTask{.ticksLeft = retry};
                return;
            }
            std::span<const data::WareAmount> inputs = economy.consumes;
            if (!economy.recipes.empty()) {
                const std::optional<std::size_t> slot = pickOrder(house, economy);
                if (!slot) {
                    *task = WorkTask{.ticksLeft = retry};
                    return;
                }
                // O4: the order is spent when the cycle starts, even if it never ends.
                inputs = economy.recipes[*slot];
                --house.order[*slot];
                house.lastOrderProduced = static_cast<std::uint8_t>(*slot + 1);
                // O6: once after the last ordered piece is picked, until SetWareOrder clears the flag.
                if (!house.orderCompletedShown &&
                    std::ranges::all_of(house.order, [](std::uint16_t count) { return count == 0; })) {
                    house.orderCompletedShown = true;
                    m_events.emplace_back(
                        WareOrderCompleted{.house = unit.home, .type = house.type, .owner = house.owner});
                }
            } else if (!canStart(house, economy)) {
                *task = WorkTask{.ticksLeft = retry};
                return;
            }
            // D2: a mine starts only with an ore tile picked, kept in the task until the dig at the end (D4).
            TilePos ore{};
            if (economy.oreArea) {
                const TilePos door = doorOf(*this, house);
                const std::vector<TilePos> tiles = oreCandidates(terrain(), door, *economy.oreArea);
                // E2, E3: reported once, cleared by the next ore tile found.
                setExhaustion(unit.home, house,
                              tiles.empty() ? oreExhaustion(economy.oreArea->ore) : HouseExhaustion::None);
                if (tiles.empty()) {
                    *task = WorkTask{.ticksLeft = retry};
                    return;
                }
                core::RandomStream random(
                    core::RngKey{.seed = m_seed,
                                 .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                 .salt = static_cast<std::uint16_t>(WorkSalt::PlanTarget),
                                 .subject = id.slot,
                                 .nonce = m_tick});
                ore = tiles[static_cast<std::size_t>(random.below(static_cast<std::int32_t>(tiles.size())))];
            }
            // C2, C6: the inputs go now and never come back.
            for (const data::WareAmount& input : inputs) {
                house.wareIn[slotOf(economy.inputs, input.ware)] -= input.count;
            }
            updateInputDemand(house);
            house.workState = HouseWorkState::Work;
            // Every house step restarts the work animation, even after a step of the same action, and its
            // repeats do not (KaM Remake SubActionWork, once per step); the house adds this tick's 1 after
            // the worker's zero.
            house.workAnimStart = m_tick - 1;
            *task = WorkTask{
                .phase = WorkPhase::Work, .step = 0, .ticksLeft = stepWait(economy, 0), .target = ore};
            return;
        }
        ++task->step;
        if (task->step < economy.houseSteps.size()) {
            house.workAnimStart = m_tick - 1;
            task->ticksLeft = stepWait(economy, task->step);
            return;
        }
        if (task->step == economy.houseSteps.size()) {
            task->ticksLeft = 1;
            return;
        }
        const auto make = [&](std::size_t slot) {
            std::uint16_t& out = house.wareOut[slot];
            out = static_cast<std::uint16_t>(std::clamp(out + economy.resProduction, 0, 0xFFFF));
            markLogisticsDirty();
            if (slot < economy.outputs.size()) {
                countProduced(m_handStats[house.owner], m_wares, economy.outputs[slot],
                              economy.resProduction);
            }
        };
        // D4: the ore leaves the deposit only now; a tile another miner spent meanwhile gives nothing.
        if (economy.oreArea && !digOre(m_terrainState.legacyTerrain(), task->target, economy.oreArea->ore,
                                       m_terrainState.legacyPending())) {
            // No ware.
        } else if (economy.beasts) {
            core::RandomStream random(core::RngKey{.seed = m_seed,
                                                   .domain = static_cast<std::uint16_t>(RngDomain::Work),
                                                   .salt = static_cast<std::uint16_t>(WorkSalt::Beast),
                                                   .subject = unit.home.slot,
                                                   .nonce = m_tick});
            if (ageBeasts(house.beastAge, random)) {
                for (const std::uint8_t ware : economy.produces) {
                    make(slotOf(economy.outputs, ware));
                }
            }
        } else if (economy.recipes.empty()) {
            // canStart found every product's slot.
            for (const std::uint8_t ware : economy.produces) {
                make(slotOf(economy.outputs, ware));
            }
        } else if (house.lastOrderProduced > 0) {
            // O4: an order house makes the ware of the slot it picked at the start.
            make(house.lastOrderProduced - 1U);
        }
        house.workState = HouseWorkState::Idle;
        *task = WorkTask{.ticksLeft = static_cast<std::uint32_t>(std::max(economy.workerRest * 10 - 1, 1))};
    }

    // C3, C4 (E4 §1 phases 0-9, 35). The walks go on foot both ways (logistics R2).
    void World::updateFieldWork(EntityId<Unit> id, Unit& unit, WorkTask& task) {
        // P1: the home is gone; updateGoHome seeks a new one once the walk stops.
        if (unit.home.empty()) {
            if (!std::holds_alternative<WalkAction>(unit.action) || abandonWalk(id)) {
                unit.task = NoTask{};
                unit.thought = UnitThought::None;
            }
            return;
        }
        if (task.ticksLeft > 0 && --task.ticksLeft > 0) {
            if (task.fieldStep() == FieldStep::Work) {
                const data::FieldWork* work =
                    fieldWorkOf(m_houseEconomy[m_houses.get(unit.home)->type], task.field);
                if (work != nullptr) {
                    startWorkPhase(unit, *work, traitsOf(m_unitDefinitions.combatTraits, unit),
                                   task.ticksLeft);
                }
            }
            return;
        }
        House& house = *m_houses.get(unit.home);
        const data::HouseEconomy& economy = m_houseEconomy[house.type];
        const data::FieldWork* work = fieldWorkOf(economy, task.field);
        const TilePos door = doorOf(*this, house);
        // Outside only: GoHome takes the worker in, without the ware (C5).
        const auto giveUp = [&unit] {
            unit.task = NoTask{};
            unit.thought = UnitThought::None;
        };
        const AreaId area = m_terrainState.passability().walkConnectAt(door.x, door.y, Passability::Walk);
        // C5: another target of the same action, the lost one skipped, walked to at once; none sends the
        // worker home.
        const auto replan = [&] {
            unit.action = StayAction{};
            WorkTask next = planFieldWork(id, house, economy, &task);
            if (next.phase != WorkPhase::Field ||
                !walkUnitTo(id, RouteGoal{.target = next.stand}, RouteMode::Free)) {
                giveUp();
                return;
            }
            next.step = static_cast<std::uint8_t>(FieldStep::ToSpot);
            task = next;
        };
        if (work == nullptr) {
            if (task.fieldInside()) {
                task = WorkTask{.ticksLeft = 1};
            } else {
                giveUp();
            }
            return;
        }
        switch (task.fieldStep()) {
        case FieldStep::Leave:
            // Waits inside while the tile below the entrance and both its sides are taken.
            if (leaveHouse(id)) {
                task.step = static_cast<std::uint8_t>(FieldStep::GoOut);
            }
            return;
        case FieldStep::GoOut:
            if (unit.isStepping()) {
                return;
            }
            if (!walkUnitTo(id, RouteGoal{.target = task.stand}, RouteMode::Free)) {
                replan();
                return;
            }
            task.step = static_cast<std::uint8_t>(FieldStep::ToSpot);
            return;
        case FieldStep::ToSpot:
            // E4 §3: a target lost on the way ends the walk; the stop below finds another.
            if (!isIdle(unit)) {
                if (std::holds_alternative<WalkAction>(unit.action) && !canWorkAt(task, area)) {
                    static_cast<void>(abandonWalk(id));
                }
                return;
            }
            if (unit.tile != task.stand || !canWorkAt(task, area)) {
                replan();
                return;
            }
            // W5: a field cut meanwhile is sown instead; Pause takes the sow's work.
            if (task.field == FieldAction::CornCut && fieldAge(*this, task.target, FieldKind::Corn) == 0) {
                task.field = FieldAction::CornSow;
                task.retarget = true;
            }
            // Check and Pause stand in the walk's frame 0, the tool in hand (economy-woodcutter-render.md
            // Q1).
            unit.action = StayAction{.ticksLeft = 0, .locked = true};
            unit.animStep = 0;
            // economy-fisher-trip.md Q3: the fisherman throws in the tick after the check, with no pause.
            task.step = static_cast<std::uint8_t>(task.field == FieldAction::Fish ? FieldStep::Pause
                                                                                  : FieldStep::Check);
            task.ticksLeft = 1;
            return;
        case FieldStep::Check:
            task.step = static_cast<std::uint8_t>(FieldStep::Pause);
            task.ticksLeft = 1;
            return;
        case FieldStep::Pause: {
            // E4 §1 phase 4: the kind's work phases in order, cycles counted in the facing's frames.
            const data::UnitCombatTraits* trait = traitsOf(m_unitDefinitions.combatTraits, unit);
            unit.direction = workFacing(task, unit.direction, trait, work->phases.front().animation);
            playWorkPhase(unit, work->phases.front());
            task.step = static_cast<std::uint8_t>(FieldStep::Work);
            task.ticksLeft = workTicks(*work, trait, unit.direction);
            return;
        }
        case FieldStep::Work:
            if (task.field == FieldAction::Fish) {
                // economy-fisher-trip.md Q3, W6: the catch in the tick the pull ends, the fish in hand in the
                // walk's still frame, or without one Work2's, for afterWorkDelay ticks (at least 1).
                fieldEffect(task, area);
                unit.action =
                    StayAction{.ticksLeft = 0,
                               .locked = true,
                               .anim = task.lostCycle ? data::UnitAction::Work2 : data::UnitAction::Walk};
                unit.animStep = 0;
                task.step = static_cast<std::uint8_t>(FieldStep::AfterEffect);
                task.ticksLeft = std::max<std::uint32_t>(work->afterWorkDelay, 1);
                return;
            }
            // Holds one frame of the loop until the stand after the effect ends.
            unit.action = StayAction{.ticksLeft = 0, .locked = true, .anim = work->phases.back().animation};
            unit.animStep = workStillFrame(task.field);
            task.step = static_cast<std::uint8_t>(FieldStep::BeforeEffect);
            task.ticksLeft = std::max<std::uint32_t>(work->beforeEffect, 1);
            return;
        case FieldStep::BeforeEffect:
            fieldEffect(task, area);
            task.step = static_cast<std::uint8_t>(FieldStep::AfterEffect);
            task.ticksLeft = std::max<std::uint32_t>(work->afterWorkDelay, 1);
            return;
        case FieldStep::AfterEffect:
        case FieldStep::Return:
            if (task.fieldStep() == FieldStep::Return && !isIdle(unit)) {
                return;
            }
            if (task.fieldStep() == FieldStep::Return && unit.tile == door) {
                // Retried each tick while the entrance tile is held.
                if (enterHouse(id, unit.home)) {
                    unit.thought = UnitThought::None;
                    task.step = static_cast<std::uint8_t>(FieldStep::Enter);
                }
                return;
            }
            unit.action = StayAction{};
            if (!walkUnitTo(id, RouteGoal{.target = door}, RouteMode::Free)) {
                giveUp();
                return;
            }
            unit.thought = UnitThought::Home;
            task.step = static_cast<std::uint8_t>(FieldStep::Return);
            return;
        case FieldStep::Enter:
            if (!unit.insideHouse) {
                return;
            }
            // E4 §1 phase 9, in the tick the worker hides (finishEntry): the house works. W7: a house with
            // in-house steps starts them now and makes its product at their end, on the Work phase's path; a
            // lost cycle skips them. Otherwise the product goes out in the next tick (phase 35).
            house.workState = HouseWorkState::Work;
            if (task.carryingProduct() && !economy.houseSteps.empty()) {
                house.workAnimStart = m_tick - 1;
                task = WorkTask{.phase = WorkPhase::Work, .step = 0, .ticksLeft = stepWait(economy, 0)};
                return;
            }
            task.step = static_cast<std::uint8_t>(FieldStep::Store);
            task.ticksLeft = 1;
            return;
        case FieldStep::Store:
            if (task.carryingProduct() && work->product) {
                const std::size_t slot = slotOf(economy.outputs, *work->product);
                if (slot != data::kHouseWareSlots) {
                    std::uint16_t& out = house.wareOut[slot];
                    out = static_cast<std::uint16_t>(std::clamp(out + economy.resProduction, 0, 0xFFFF));
                    markLogisticsDirty();
                    countProduced(m_handStats[house.owner], m_wares, *work->product, economy.resProduction);
                }
            }
            house.workState = HouseWorkState::Idle;
            task =
                WorkTask{.ticksLeft = static_cast<std::uint32_t>(std::max(economy.workerRest * 10 - 1, 1))};
            return;
        }
    }

    TrainingPhase trainingPhase(std::span<const std::uint16_t> phases, std::uint32_t elapsed) noexcept {
        TrainingPhase at{.phase = 0, .ticks = elapsed};
        while (at.phase + 1 < phases.size() && at.ticks >= phases[at.phase]) {
            at.ticks -= phases[at.phase];
            ++at.phase;
        }
        return at;
    }

    std::optional<TrainingPhase> trainingPhase(const World& world, const House& house) noexcept {
        const data::HouseTypeDefinition& type = world.houseTypes().types[house.type];
        if (type.trains.empty() || house.schoolQueue[0] == kNoTrainee) {
            return std::nullopt;
        }
        return trainingPhase(type.trainPhases, world.tickCount() - house.trainingStart);
    }

    HouseAnimation houseAnimation(const World& world, const House& house) noexcept {
        if (const std::optional<TrainingPhase> training = trainingPhase(world, house)) {
            // S10: the school has no worker, the phase picks its animation. Each work phase starts its WorkN
            // over, as Remake resets WorkAnimStep; the idle start and end draw Idle.
            const std::size_t phases = world.houseTypes().types[house.type].trainPhases.size();
            if (training->phase == 0 || training->phase + 1 >= phases) {
                return {.state = HouseWorkState::Idle, .work = std::nullopt, .step = training->ticks};
            }
            constexpr auto kWork1 = static_cast<std::size_t>(data::HouseAction::Work1);
            constexpr auto kWork5 = static_cast<std::size_t>(data::HouseAction::Work5);
            const std::size_t work = kWork1 + std::min(training->phase - 1, kWork5 - kWork1);
            return {.state = HouseWorkState::Work,
                    .work = static_cast<data::HouseAction>(work),
                    .step = training->ticks};
        }
        HouseAnimation animation{
            .state = house.workState, .work = std::nullopt, .step = world.tickCount() - house.workAnimStart};
        const Unit* worker = world.units().get(house.worker);
        if (house.workState != HouseWorkState::Work || worker == nullptr) {
            return animation;
        }
        const auto* task = std::get_if<WorkTask>(&worker->task);
        const std::vector<data::WorkHouseStep>& steps = world.houseEconomy()[house.type].houseSteps;
        // KaM Remake keeps the last step's WorkN until the house goes Idle.
        if (task != nullptr && task->phase == WorkPhase::Work && !steps.empty()) {
            animation.work = steps[std::min<std::size_t>(task->step, steps.size() - 1)].action;
        }
        return animation;
    }

}
