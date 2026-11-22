#include <kr/game/unit_pick.hpp>
#include <kr/sim/unit_kind.hpp>

#include <algorithm>

namespace kr::game {

    namespace {

        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        // The hit rectangle is as tall as the body, kept between a tile and one and a half (supplement B3).
        constexpr std::int32_t kMinHeight = kTile;
        constexpr std::int32_t kMaxHeight = kTile * 3 / 2;

        std::int32_t floorDiv(std::int64_t num, std::int64_t den) noexcept {
            const std::int64_t quotient = num / den;
            return static_cast<std::int32_t>(quotient * den > num ? quotient - 1 : quotient);
        }

    }

    SpritePoint spritePointOf(render::PickPoint point) noexcept {
        return {floorDiv(point.x, kPickUnitsPerSpritePixel), floorDiv(point.y, kPickUnitsPerSpritePixel)};
    }

    std::optional<UnitHitRect> unitHitRect(const render::SpriteInstance& sprite,
                                           const render::SpriteGeometry& geometry) noexcept {
        if (!geometry.bodyBounds) {
            return std::nullopt;
        }
        const data::SpriteBounds& body = *geometry.bodyBounds;
        // The feet are the sprite's anchor; the column is the tile around them.
        const std::int32_t left = sprite.x - geometry.pivotX - kTile / 2;
        // bodyBounds.bottom is the last pixel row of the body.
        const std::int32_t bodyHeight = body.bottom - body.top + 1;
        const std::int32_t padding = std::max(0, kMinHeight - bodyHeight);
        const std::int32_t bottom = sprite.y + body.bottom + 1 + padding / 2;
        const std::int32_t height = std::clamp(bodyHeight, kMinHeight, kMaxHeight);
        return UnitHitRect{left, bottom - height, left + kTile, bottom};
    }

    bool isPickableUnit(const sim::World& world, sim::EntityId<sim::Unit> id) {
        const sim::Unit* unit = world.units().get(id);
        // A corpse is alive in the pool until it closes, but the original skips dying units when it picks.
        return unit != nullptr && world.units().isAlive(id) && !sim::isAnimal(*unit) &&
               !sim::isDeadOrDying(*unit);
    }

    std::optional<GroupSelection> selectionFor(const sim::World& world, std::uint8_t hand,
                                               sim::EntityId<sim::Unit> unit) {
        if (!isPickableUnit(world, unit)) {
            return std::nullopt;
        }
        const sim::Unit& hit = *world.units().get(unit);
        if (hit.owner != hand || hit.group.empty() || !world.groups().isAlive(hit.group)) {
            return std::nullopt;
        }
        return GroupSelection{hit.group, unit};
    }

    std::optional<GroupSelection> joinTargetFor(const sim::World& world, std::uint8_t hand,
                                                sim::EntityId<sim::Group> group,
                                                sim::EntityId<sim::Unit> unit) {
        const auto target = selectionFor(world, hand, unit);
        const sim::Group* own = world.groups().get(group);
        if (!target || target->group == group || own == nullptr || own->members.empty()) {
            return std::nullopt;
        }
        const auto& types = world.unitDefinitions().types.types;
        const auto groupTypeOf = [&](sim::EntityId<sim::Unit> member) {
            return types[static_cast<std::size_t>(world.units().get(member)->type)].groupType;
        };
        const auto type = groupTypeOf(own->members.front());
        if (!type || groupTypeOf(unit) != type) {
            return std::nullopt;
        }
        return target;
    }

    bool isSelectableCitizen(const sim::World& world, std::uint8_t hand, sim::EntityId<sim::Unit> unit) {
        if (!isOwnUnit(world, hand, unit)) {
            return false;
        }
        return sim::isCitizen(world, *world.units().get(unit));
    }

    bool selectionHolds(const sim::World& world, const GroupSelection& selection) {
        const sim::Group* group = world.groups().get(selection.group);
        return group != nullptr && world.groups().isAlive(selection.group) && !group->members.empty();
    }

    bool isOwnUnit(const sim::World& world, std::uint8_t hand, sim::EntityId<sim::Unit> unit) {
        return isPickableUnit(world, unit) && world.units().get(unit)->owner == hand;
    }

}
