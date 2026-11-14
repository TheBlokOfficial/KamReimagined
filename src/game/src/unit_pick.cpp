#include <kr/game/unit_pick.hpp>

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
        return unit != nullptr && world.units().isAlive(id) && unit->owner != sim::kNatureOwner &&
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

    bool isSelectableCitizen(const sim::World& world, std::uint8_t hand, sim::EntityId<sim::Unit> unit) {
        if (!isOwnUnit(world, hand, unit)) {
            return false;
        }
        const auto& types = world.unitDefinitions().types.types;
        const auto type = static_cast<std::size_t>(world.units().get(unit)->type);
        return type < types.size() && types[type].kind == data::UnitKind::Citizen;
    }

    bool selectionHolds(const sim::World& world, const GroupSelection& selection) {
        const sim::Group* group = world.groups().get(selection.group);
        return group != nullptr && world.groups().isAlive(selection.group) && !group->members.empty();
    }

    bool isOwnUnit(const sim::World& world, std::uint8_t hand, sim::EntityId<sim::Unit> unit) {
        return isPickableUnit(world, unit) && world.units().get(unit)->owner == hand;
    }

}
