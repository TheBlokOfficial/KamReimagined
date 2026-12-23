#include <kr/game/group_march.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace kr::game {

    namespace {

        constexpr std::int32_t kSectorCount = sim::kDirectionCount;
        constexpr double kSectorDegrees = 360.0 / kSectorCount;

        // Rounds towards minus infinity, so a point left of or above the map falls in the tile before 0.
        std::int64_t floorDiv(std::int64_t value, std::int64_t divisor) noexcept {
            const std::int64_t quotient = value / divisor;
            return (value % divisor != 0 && (value < 0)) ? quotient - 1 : quotient;
        }

        // Whether a house's plan covers `target` as the hand knows the ground (ADR-0029 player view): a
        // site's Fenced or Digged lock as well as a house's, so a press on an enemy site attacks it as on a
        // finished house. A target off the map has no lock; canOrderWalk rejects it.
        bool onHouse(const sim::World& world, std::uint8_t hand, sim::TilePos target) noexcept {
            if (!world.terrain().containsTile(target.x, target.y)) {
                return false;
            }
            const sim::TileLock lock = world.playerTile(hand, target).lock;
            return lock == sim::TileLock::House || lock == sim::TileLock::Fenced ||
                   lock == sim::TileLock::Digged;
        }

    }

    std::optional<sim::Direction> marchDirection(float dx, float dy) noexcept {
        const double x = dx;
        const double y = dy;
        if (x * x + y * y <= static_cast<double>(kMarchNaRadius) * kMarchNaRadius) {
            return std::nullopt;
        }
        // Degrees clockwise from north: screen y grows downwards.
        double degrees = std::atan2(x, -y) * 180.0 / std::numbers::pi;
        if (degrees < 0.0) {
            degrees += 360.0;
        }
        const auto sector =
            static_cast<std::int32_t>(std::floor((degrees + kSectorDegrees / 2) / kSectorDegrees));
        return static_cast<sim::Direction>(sector % kSectorCount);
    }

    std::optional<platform::PointerPosition> marchClampedPointer(platform::PointerPosition origin,
                                                                 platform::PointerPosition pointer) noexcept {
        const double dx = static_cast<double>(pointer.x) - origin.x;
        const double dy = static_cast<double>(pointer.y) - origin.y;
        const double squared = dx * dx + dy * dy;
        if (squared <= static_cast<double>(kMarchCircleLimit) * kMarchCircleLimit) {
            return std::nullopt;
        }
        const double scale = kMarchCircleRadius / std::sqrt(squared);
        return platform::PointerPosition{static_cast<float>(origin.x + dx * scale),
                                         static_cast<float>(origin.y + dy * scale)};
    }

    sim::TilePos marchTargetTile(const std::optional<render::TerrainPick>& pick, render::PickPoint point,
                                 std::int32_t mapWidth, std::int32_t mapHeight) noexcept {
        if (pick) {
            return {pick->tileX, pick->tileY};
        }
        const auto tile = [](std::int64_t units, std::int32_t size) {
            return static_cast<std::int32_t>(
                std::clamp<std::int64_t>(floorDiv(units, render::kPickUnitsPerTile), 0, size - 1));
        };
        return {tile(point.x, mapWidth), tile(point.y, mapHeight)};
    }

    std::optional<sim::OrderGroupWalk> GroupMarch::update(const platform::Input& input,
                                                          const sim::World& world, std::uint8_t hand,
                                                          const std::optional<GroupSelection>& selection,
                                                          const std::optional<MarchPress>& press) {
        if (!active() && press && input.wasPressed(platform::MouseButton::Right)) {
            start(input.pointer(), world, hand, selection, *press);
        }
        if (!active()) {
            return std::nullopt;
        }
        if (!(selection && selection->group == m_group && selectionHolds(world, *selection))) {
            cancel();
            return std::nullopt;
        }
        const DirectionChoice::State state = m_choice.update(input);
        if (state == DirectionChoice::State::Choosing) {
            return std::nullopt;
        }
        m_pick.reset();
        if (state == DirectionChoice::State::Chosen && world.canOrderWalk(m_group, m_target)) {
            return sim::OrderGroupWalk{m_group, m_target, m_choice.direction()};
        }
        return std::nullopt;
    }
    std::optional<sim::OrderGroupWalk> GroupMarch::walkOrder(const sim::World& world, std::uint8_t hand,
                                                             const std::optional<GroupSelection>& selection,
                                                             sim::TilePos target) {
        if (!selection || !selectionHolds(world, *selection)) {
            return std::nullopt;
        }
        if (world.groups().get(selection->group)->owner != hand) {
            return std::nullopt;
        }
        if (onHouse(world, hand, target) || !world.canOrderWalk(selection->group, target)) {
            return std::nullopt;
        }
        return sim::OrderGroupWalk{selection->group, target, std::nullopt};
    }

    bool GroupMarch::refusesWalk(const sim::World& world, std::uint8_t hand,
                                 const std::optional<GroupSelection>& selection, const MarchPress& press) {
        if (!selection || !selectionHolds(world, *selection) ||
            world.groups().get(selection->group)->owner != hand) {
            return false;
        }
        // Never-explored ground is refused whatever stands on it, so the press tells nothing of it.
        if (!world.fog().isExplored(hand, press.target)) {
            return true;
        }
        // A house or an enemy takes the press for the attack on release, as in Remake.
        if (onHouse(world, hand, press.target) ||
            (isPickableUnit(world, press.unit) && world.units().get(press.unit)->owner != hand)) {
            return false;
        }
        return !world.canOrderWalk(selection->group, press.target);
    }

    // The sim rejects what the hand may not order (acceptsGroupOrder), as Remake does; the UI only keeps the
    // choice from starting where it cannot lead to a walk.
    void GroupMarch::start(platform::PointerPosition origin, const sim::World& world, std::uint8_t hand,
                           const std::optional<GroupSelection>& selection, const MarchPress& press) {
        if (!walkOrder(world, hand, selection, press.target)) {
            return;
        }
        if (isPickableUnit(world, press.unit) && world.units().get(press.unit)->owner != hand) {
            return; // an enemy: the attack of the combat ADR
        }
        m_choice.start(origin);
        m_group = selection->group;
        m_target = press.target;
        m_pick = press.pick;
    }

    void DirectionChoice::start(platform::PointerPosition origin) noexcept {
        m_active = true;
        m_direction.reset();
        m_origin = origin;
        m_warp.reset();
    }

    DirectionChoice::State DirectionChoice::update(const platform::Input& input) {
        if (!m_active) {
            return State::Idle;
        }
        if (input.focusLost() || input.wasPressed(platform::MouseButton::Left) ||
            input.wasPressed(platform::MouseButton::Middle)) {
            release();
            return State::Cancelled;
        }
        const platform::PointerPosition pointer = input.pointer();
        m_direction = marchDirection(pointer.x - m_origin.x, pointer.y - m_origin.y);
        if (input.wasReleased(platform::MouseButton::Right) || !input.isDown(platform::MouseButton::Right)) {
            release();
            return State::Chosen;
        }
        m_warp = marchClampedPointer(m_origin, pointer);
        return State::Choosing;
    }

    void DirectionChoice::release() noexcept {
        m_active = false;
        m_warp = m_origin;
    }

    void DirectionChoice::syncCursor(platform::Window& window, bool hideCursor) {
        if (m_warp) {
            window.setCursorPosition(*m_warp);
            m_warp.reset();
        }
        const bool hidden = m_active && hideCursor;
        if (hidden != m_cursorHidden) {
            window.setCursorVisible(!hidden);
            m_cursorHidden = hidden;
        }
    }

    std::optional<MarchImage> DirectionChoice::image() const noexcept {
        if (!m_active) {
            return std::nullopt;
        }
        return MarchImage{marchSprite(m_direction), m_origin};
    }
}
