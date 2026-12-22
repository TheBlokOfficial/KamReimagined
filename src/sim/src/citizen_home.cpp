#include "door_walk.hpp"
#include "unit_idle.hpp"

#include <kr/sim/house_animation.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>

// A citizen takes a home (economy-g1-production.md W1-W8, economy-citizen-home.md E5 §1, §3).

namespace kr::sim {

    namespace {

        // KaM Remake's fixed waits (E5 §1.7, §1.11, §1.10): a homeless citizen's stay between searches, a
        // citizen's stay without a route home, and its stay inside after going in.
        constexpr std::uint16_t kSeekEvery = 20;
        constexpr std::uint16_t kNoRouteWait = 60;
        constexpr std::uint16_t kRestAfterEntry = 5;
        // economy-g4-people.md B2: a barracks' squared distance counts this many times in the search.
        constexpr std::int64_t kBarracksDistanceFactor = 1000;
        // Remake TKMHouseSwineStable.MakeSound: a beast is heard every 100 ticks, slot I when
        // (FlagAnimStep + 20 * I) mod 100 = 0.
        constexpr std::uint32_t kBeastNoisePeriod = 100;
        constexpr std::uint32_t kBeastNoiseSlotOffset = 20;

        // ADR-0028, Remake TKMHouse.MakeSound: it reads WorkAnimStep before the tick's increment, while a
        // worked house's HouseAnimation::step is already 1 on the tick its step starts, so it looks one back.
        // A school's step counts from 0 at its phase start and is used as is (its phase alignment against
        // Remake's is not verified).
        std::optional<HouseWorkSound> houseWorkSound(const World& world, EntityId<House> id,
                                                     const House& house) {
            const data::HouseEconomy& economy = world.houseEconomy()[house.type];
            if (economy.soundSteps.empty()) {
                return std::nullopt;
            }
            const HouseAnimation animation = houseAnimation(world, house);
            if (animation.state != HouseWorkState::Work || !animation.work.has_value()) {
                return std::nullopt;
            }
            const bool training = trainingPhase(world, house).has_value();
            if (!training && animation.step == 0) {
                return std::nullopt;
            }
            const std::uint8_t frames = economy.workFrames[static_cast<std::size_t>(*animation.work)];
            if (frames == 0) {
                return std::nullopt;
            }
            const auto step =
                static_cast<std::uint8_t>((training ? animation.step : animation.step - 1) % frames);
            const bool sounds = std::ranges::any_of(economy.soundSteps, [&](const data::HouseSoundStep& at) {
                return at.work == *animation.work && at.step == step;
            });
            if (!sounds) {
                return std::nullopt;
            }
            return HouseWorkSound{.house = id,
                                  .tile = TilePos{.x = house.x, .y = house.y},
                                  .type = house.type,
                                  .work = *animation.work,
                                  .step = step};
        }

    }

    // After the action, so a walk given in tick T starts in T+1 (KaM Remake).
    void World::updateGoHome(EntityId<Unit> id, Unit& unit) {
        if (isAnimal(unit) || !unit.group.empty() || isDeadOrDying(unit) ||
            std::ranges::none_of(m_houseEconomy, [&unit](const data::HouseEconomy& economy) {
                return economy.worker == static_cast<std::uint8_t>(unit.type) ||
                       economy.resident == static_cast<std::uint8_t>(unit.type);
            })) {
            return;
        }
        auto* task = std::get_if<GoHomeTask>(&unit.task);
        if (task == nullptr) {
            // Inside and idle: asking for work is the work task's (W7).
            if (!std::holds_alternative<NoTask>(unit.task) || unit.insideHouse) {
                return;
            }
            // D10: a worker back from the inn to a closed house seeks at once, with no walk toward it.
            leaveClosedHome(id, unit);
            unit.task = GoHomeTask{.phase = unit.home.empty() ? HomePhase::Seek : HomePhase::Walk};
            task = &std::get<GoHomeTask>(unit.task);
        }
        if (task->ticksLeft > 0) {
            --task->ticksLeft;
        }
        // The home destroyed (E5 §3.8, P1): the walk stops and the search starts over. A unit inside is
        // put out by destroyHouse (P2).
        if (task->phase != HomePhase::Seek && unit.home.empty()) {
            if (!std::holds_alternative<WalkAction>(unit.action) || abandonWalk(id)) {
                *task = GoHomeTask{};
            }
            unit.thought = UnitThought::None;
            return;
        }
        // D7, KM_Units.pas:542-598: a recruit outside on its way to a barracks that now turns recruits away
        // gives up the walk and seeks again; one inside stays. Closed mode turns no one back.
        if (task->phase == HomePhase::Walk && !unit.insideHouse &&
            m_houses.get(unit.home)->notAcceptRecruit) {
            if (!std::holds_alternative<WalkAction>(unit.action) || abandonWalk(id)) {
                unit.home = {};
                *task = GoHomeTask{};
            }
            unit.thought = UnitThought::None;
            return;
        }
        if (task->ticksLeft > 0) {
            return;
        }
        switch (task->phase) {
        case HomePhase::Seek:
            if (isIdle(unit)) {
                seekHome(id, unit, *task);
            }
            break;
        case HomePhase::Walk:
            if (isIdle(unit)) {
                walkHome(id, unit, *task);
            }
            break;
        case HomePhase::Enter:
            // Once the step in has ended: the thought goes and the house turns idle (W7); a recruit only
            // rests in its barracks (B2).
            if (!unit.insideHouse) {
                break;
            }
            unit.thought = UnitThought::None;
            if (House& home = *m_houses.get(unit.home); home.worker == id) {
                home.workState = HouseWorkState::Idle;
            }
            *task = GoHomeTask{.phase = HomePhase::Rest, .ticksLeft = kRestAfterEntry};
            break;
        case HomePhase::Rest:
            unit.task = NoTask{};
            break;
        }
    }

    // E5 §2.2: after the units, so a home taken in this tick (W3) counts as staffed.
    void World::updateHouses() {
        m_houses.forEachAlive([this](EntityId<House> id, House& house) {
            // Before the staffing check: a store or market has no worker but flips too (D3).
            updateDeliveryMode(house);
            // A construction site has no workplace yet, so it cannot be unstaffed.
            if (house.buildState != BuildState::Done || house.type >= m_houseEconomy.size()) {
                return;
            }
            // Before the worker-post check, so a school, which has none, sounds too.
            if (const std::optional<HouseWorkSound> sound = houseWorkSound(*this, id, house)) {
                m_events.emplace_back(*sound);
            }
            // Remake's FlagAnimStep counts from the house's completion; the tick count keeps the rate and
            // slot spacing without a per-house counter, in phase with the renderer's beast animation.
            if (m_houseEconomy[house.type].beasts) {
                for (std::uint8_t slot = 0; slot < house.beastAge.size(); ++slot) {
                    if (house.beastAge[slot] > 0 &&
                        (m_tick + kBeastNoiseSlotOffset * slot) % kBeastNoisePeriod == 0) {
                        m_events.emplace_back(BeastNoise{.house = id,
                                                         .tile = TilePos{.x = house.x, .y = house.y},
                                                         .type = house.type,
                                                         .slot = slot});
                    }
                }
            }
            if (!m_houseEconomy[house.type].worker.has_value()) {
                return;
            }
            if (!house.worker.empty()) {
                house.unstaffedTicks = kHouseUnstaffedTicks;
            } else if (house.unstaffedTicks > 1) {
                --house.unstaffedTicks;
            } else {
                // D11: a house closed for worker is left empty on purpose, so it reports nothing.
                if (!house.closedForWorker) {
                    m_events.emplace_back(
                        HouseUnstaffed{.house = id, .type = house.type, .owner = house.owner});
                }
                house.unstaffedTicks = kHouseUnstaffedTicks;
            }
        });
    }

    // D10, D12: a cut work step keeps what it consumed and makes nothing (the inputs, a felled trunk, a
    // caught fish are lost). A worker inside, now homeless with no task, steps out in the same update.
    void World::leaveClosedHome(EntityId<Unit> id, Unit& unit) {
        if (isAnimal(unit) || !unit.group.empty() || isDeadOrDying(unit) || unit.home.empty() ||
            std::holds_alternative<EatTask>(unit.task)) {
            return;
        }
        House* home = m_houses.get(unit.home);
        if (home == nullptr || !home->closedForWorker || home->worker != id) {
            return;
        }
        if (std::holds_alternative<WalkAction>(unit.action) && !abandonWalk(id)) {
            return;
        }
        home->workState = HouseWorkState::Empty;
        releaseWorker(id);
        unit.task = NoTask{};
        unit.thought = UnitThought::None;
        // A work stay may hold a locked pose or a count; the unit is idle from now on.
        if (std::holds_alternative<StayAction>(unit.action) && !unit.isStepping()) {
            unit.action = StayAction{};
            stand(unit);
        }
    }

    // W1, W2, W5: a full scan of the houses by slot, so a tie goes to the lower slot.
    void World::seekHome(EntityId<Unit> id, Unit& unit, GoHomeTask& task) {
        const Passability passability = passabilityOf(unit.type);
        const AreaId area = m_terrainState.passability().walkConnectAt(unit.tile.x, unit.tile.y, passability);
        EntityId<House> best;
        bool bestBarracks = false;
        std::int64_t bestDistance = std::numeric_limits<std::int64_t>::max();
        m_houses.forEachAlive([&](EntityId<House> houseId, const House& house) {
            // A site would be picked, refused by assignWorker and sought again every time.
            if (house.owner != unit.owner || house.buildState != BuildState::Done ||
                house.type >= m_houseEconomy.size()) {
                return;
            }
            // B2: a barracks takes any number of recruits, so it has no free post to check.
            const bool barracks = hostsRecruit(house, unit.type);
            // D9: a house closed for its worker gets none until it is reopened.
            if (!barracks && (!house.worker.empty() || house.closedForWorker ||
                              m_houseEconomy[house.type].worker != static_cast<std::uint8_t>(unit.type))) {
                return;
            }
            // D7: a school or barracks not in Delivery is skipped, so is a barracks turning recruits away.
            if (((barracks || !m_houseTypes.types[house.type].trains.empty()) &&
                 house.deliveryMode != DeliveryMode::Delivery) ||
                (barracks && house.notAcceptRecruit)) {
                return;
            }
            const std::int64_t dx = house.x - unit.tile.x;
            const std::int64_t dy = house.y - unit.tile.y;
            // B2: a free post wins over a barracks, whose distance counts a thousand times.
            const std::int64_t distance = (dx * dx + dy * dy) * (barracks ? kBarracksDistanceFactor : 1);
            const TilePos door = doorOf(*this, house);
            const bool reachable =
                door == unit.tile ||
                (area != kNoArea && terrain().containsTile(door.x, door.y) &&
                 m_terrainState.passability().walkConnectAt(door.x, door.y, passability) == area);
            if (distance < bestDistance && reachable) {
                best = houseId;
                bestBarracks = barracks;
                bestDistance = distance;
            }
        });
        // W3: the house is taken in this tick, so the next citizen's search skips it. A recruit joins the
        // barracks' list only once inside (finishEntry).
        if (bestBarracks) {
            unit.home = best;
        } else if (best.empty() || !assignWorker(id, best)) {
            // KaM Remake shows the question mark only to a unit that is not hungry; a hungry one keeps the
            // thought it had, which shows hunger unless it is a task's thought.
            if (unit.condition >= m_unitDefinitions.types.rules.hungryBelow) {
                unit.thought = UnitThought::Quest;
            }
            task.ticksLeft = kSeekEvery;
            return;
        }
        task.phase = HomePhase::Walk;
        walkHome(id, unit, task);
    }

    void World::walkHome(EntityId<Unit> id, Unit& unit, GoHomeTask& task) {
        const TilePos door = doorOf(*this, *m_houses.get(unit.home));
        // W6: the entry is a straight step, retried each tick while the entrance tile is held.
        if (unit.tile == door) {
            if (enterHouse(id, unit.home)) {
                task = GoHomeTask{.phase = HomePhase::Enter};
            }
            return;
        }
        // Logistics R1, R3, R4: by road, on foot to the road or for a door off any road.
        const Passability passability = passabilityOf(unit.type);
        const AreaId area = m_terrainState.passability().walkConnectAt(unit.tile.x, unit.tile.y, passability);
        if (area != kNoArea && terrain().containsTile(door.x, door.y) &&
            m_terrainState.passability().walkConnectAt(door.x, door.y, passability) == area &&
            walkUnitTo(id, RouteGoal{.target = door}, RouteMode::RoadLeadIn)) {
            unit.thought = UnitThought::Home;
            return;
        }
        unit.thought = UnitThought::None;
        task.ticksLeft = kNoRouteWait;
    }

}
