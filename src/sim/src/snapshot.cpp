#include <kr/core/fixed.hpp>
#include <kr/sim/snapshot.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <variant>

namespace kr::sim {

    namespace {

        std::int32_t positionOnAxis(std::int32_t from, std::int32_t to, const Unit& unit) noexcept {
            const core::Fixed start = core::Fixed::fromInt(from);
            if (unit.stepTotal == 0) {
                return start.raw();
            }
            return (start + core::Fixed::fromRatio((to - from) * std::int32_t{unit.step}, unit.stepTotal))
                .raw();
        }

    }

    std::int32_t unitPositionX(const Unit& unit) noexcept {
        return positionOnAxis(unit.tile.x, unit.next.x, unit);
    }

    std::int32_t unitPositionY(const Unit& unit) noexcept {
        return positionOnAxis(unit.tile.y, unit.next.y, unit);
    }

    std::optional<data::UnitAction> handLayerOf(const Unit& unit, const data::UnitTypeDefinition& type,
                                                const data::FieldWork* fieldWork) noexcept {
        using enum data::UnitAction;
        if (type.kind != data::UnitKind::Citizen || animationOf(unit.action) != Walk) {
            return std::nullopt;
        }
        const std::optional<data::UnitAction> emptyHand =
            type.walkArm ? std::optional<data::UnitAction>{WalkArm} : std::nullopt;
        const auto* work = std::get_if<WorkTask>(&unit.task);
        if (work == nullptr || work->phase != WorkPhase::Field || fieldWork == nullptr) {
            return emptyHand;
        }
        // KaM Remake's field plans (WP:266-271): e.g. chop goes out with the axe and comes back with the
        // trunk (the axe again after a lost cycle), plant goes out with the sapling and comes back
        // empty-handed.
        const FieldStep step = work->fieldStep();
        if (step >= FieldStep::GoOut && step <= FieldStep::Pause) {
            return fieldWork->walkOut;
        }
        if (step >= FieldStep::Return && work->retarget) {
            return fieldWork->walkBackRetarget;
        }
        if (step >= FieldStep::Return) {
            return work->carryingProduct() ? fieldWork->walkBack : fieldWork->walkBackEmpty;
        }
        // Only a fisherman with its catch stands in the walk after the effect (economy-fisher-trip.md Q3).
        if (step == FieldStep::AfterEffect && !work->lostCycle) {
            return fieldWork->walkBack;
        }
        return emptyHand;
    }

    std::optional<std::uint8_t> carriedWareOf(const Unit& unit, const Pool<Delivery>& deliveries) noexcept {
        const auto* task = std::get_if<DeliverTask>(&unit.task);
        const Delivery* delivery = task == nullptr ? nullptr : deliveries.get(task->delivery);
        if (delivery == nullptr || !delivery->pickedUp) {
            return std::nullopt;
        }
        return delivery->ware;
    }

    void UnitSnapshot::resize(std::size_t slots) {
        generation.resize(slots, 0);
        posX.resize(slots, 0);
        posY.resize(slots, 0);
        direction.resize(slots, Direction::N);
        animId.resize(slots, data::UnitAction::Walk);
        animStep.resize(slots, 0);
        hand.resize(slots, std::nullopt);
        carry.resize(slots, std::nullopt);
        owner.resize(slots, 0);
        flags.resize(slots, kNoInterpolate);
    }

    void UnitSnapshot::write(EntityId<Unit> id, const Unit& unit, const data::UnitTypeTable& types,
                             const Pool<Delivery>& deliveries, const Pool<House>& houses,
                             std::span<const data::HouseEconomy> economy, std::uint8_t entryFlags) {
        if (id.slot >= size()) {
            resize(std::size_t{id.slot} + 1);
        }
        const auto type = static_cast<std::size_t>(unit.type);
        generation[id.slot] = id.generation;
        posX[id.slot] = unitPositionX(unit);
        posY[id.slot] = unitPositionY(unit);
        direction[id.slot] = unit.direction;
        animId[id.slot] = animationOf(unit.action);
        animStep[id.slot] = unit.animStep;
        const data::FieldWork* fieldWork = nullptr;
        const auto* work = std::get_if<WorkTask>(&unit.task);
        if (const House* home = houses.get(unit.home);
            work != nullptr && home != nullptr && home->type < economy.size()) {
            fieldWork = fieldWorkOf(economy[home->type], work->handField());
        }
        hand[id.slot] =
            type < types.types.size() ? handLayerOf(unit, types.types[type], fieldWork) : std::nullopt;
        carry[id.slot] = carriedWareOf(unit, deliveries);
        owner[id.slot] = unit.owner;
        flags[id.slot] = static_cast<std::uint8_t>(entryFlags | (unit.exchanging ? kExchanging : 0U));
    }

    void UnitSnapshot::capture(const Pool<Unit>& units, const data::UnitTypeTable& types,
                               const Pool<Delivery>& deliveries, const Pool<House>& houses,
                               std::span<const data::HouseEconomy> economy, std::uint8_t entryFlags) {
        resize(units.slotCount());
        // Freed slots must not keep the generation of their last unit.
        std::fill(generation.begin(), generation.end(), 0U);
        units.forEach([&](EntityId<Unit> id, const Unit& unit) {
            write(id, unit, types, deliveries, houses, economy, entryFlags);
        });
    }

    void ProjectileSnapshot::capture(const Pool<Projectile>& projectiles, std::uint32_t tick) {
        const std::size_t slots = projectiles.slotCount();
        generation.assign(slots, 0);
        type.resize(slots, data::ProjectileKind::Arrow);
        for (auto* values : {&startX, &startY, &endX, &endY, &arc, &progress, &fromX, &fromY, &targetX,
                             &targetY, &travelled}) {
            values->resize(slots, 0);
        }
        projectiles.forEach([&](EntityId<Projectile> id, const Projectile& projectile) {
            const std::size_t slot = id.slot;
            generation[slot] = id.generation;
            type[slot] = projectile.type;
            startX[slot] = projectile.screenStart.x.raw();
            startY[slot] = projectile.screenStart.y.raw();
            endX[slot] = projectile.screenEnd.x.raw();
            endY[slot] = projectile.screenEnd.y.raw();
            arc[slot] = projectile.arc.raw();
            // int64: elapsed * speed overflows Fixed on a long flight. A flight without a length is done.
            // The shot takes its first step in the tick it is fired (phase 7, after the units), so after
            // tick fireTick it has flown one step, as in KaM Remake.
            const std::int64_t elapsed = tick - std::min(tick, projectile.fireTick) + 1;
            const std::int64_t length = projectile.length.raw();
            progress[slot] = length <= 0
                                 ? core::Fixed::kOneRaw
                                 : static_cast<std::int32_t>(std::min<std::int64_t>(
                                       elapsed * projectile.speed.raw() * core::Fixed::kOneRaw / length,
                                       core::Fixed::kOneRaw));
            fromX[slot] = projectile.from.x.raw();
            fromY[slot] = projectile.from.y.raw();
            targetX[slot] = projectile.target.x.raw();
            targetY[slot] = projectile.target.y.raw();
            travelled[slot] = static_cast<std::int32_t>(std::clamp<std::int64_t>(
                elapsed * projectile.speed.raw(), 0, std::max(length, std::int64_t{0})));
        });
    }

}
