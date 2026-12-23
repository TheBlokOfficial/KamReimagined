#pragma once

#include <kr/game/unit_pick.hpp>
#include <kr/platform/input.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/entity_id.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // Marching the selected group with the right mouse button, with the choice of the direction it forms up
    // facing (ADR-0010 pkt 10, docs/research/kam-remake/gui-selection-orders.md Q2 and supplement A).
    // Presentation only: the one thing that reaches the world is an OrderGroupWalk command. All thresholds
    // are framebuffer pixels (the UI is 1:1).

    // |d| <= this from the press point: no direction.
    inline constexpr float kMarchNaRadius = 20.0F;
    // The pointer is kept on this circle around the press point...
    inline constexpr float kMarchCircleRadius = 32.0F;
    // ...once it is further than this (the circle plus 2 px for rounding, as in Remake).
    inline constexpr float kMarchCircleLimit = 34.0F;

    // GUI.rxx sprites of the direction image: 511 + Direction for a direction, 519 for none.
    inline constexpr std::int32_t kMarchFirstSprite = 511;
    inline constexpr std::int32_t kMarchNaSprite = 519;
    inline constexpr std::int32_t kMarchSpriteCount = kMarchNaSprite - kMarchFirstSprite + 1;

    // The direction of the vector (dx, dy) in pixels, y down: one of 8 sectors of 45 degrees centred on the
    // compass points (the angle plus 22.5 degrees, N up, clockwise); none inside and on the radius 20.
    [[nodiscard]] std::optional<sim::Direction> marchDirection(float dx, float dy) noexcept;

    // Where to put the pointer back to: the point on the circle of radius 32 around `origin` on the line to
    // `pointer`, when `pointer` is further than the limit of 34 px; nothing otherwise.
    [[nodiscard]] std::optional<platform::PointerPosition>
    marchClampedPointer(platform::PointerPosition origin, platform::PointerPosition pointer) noexcept;

    // The GUI.rxx sprite of the direction image.
    [[nodiscard]] constexpr std::int32_t marchSprite(std::optional<sim::Direction> direction) noexcept {
        return direction ? kMarchFirstSprite + static_cast<std::int32_t>(*direction) : kMarchNaSprite;
    }

    // The tile a march goes to: the tile picked under the pointer, else (a point past the drawn terrain) the
    // tile nearest to `point` on the map (Remake's cursor cell never leaves the map).
    [[nodiscard]] sim::TilePos marchTargetTile(const std::optional<render::TerrainPick>& pick,
                                               render::PickPoint point, std::int32_t mapWidth,
                                               std::int32_t mapHeight) noexcept;

    // What a right-button press in the map hands to the march.
    struct MarchPress {
        sim::TilePos target;
        std::optional<render::TerrainPick> pick; // highlighted until the choice ends
        sim::EntityId<sim::Unit> unit;           // under the pointer, empty for none
    };

    // The direction image to draw: GUI.rxx `sprite`, at `at` plus the sprite's pivot.
    struct MarchImage {
        std::int32_t sprite = kMarchNaSprite;
        platform::PointerPosition at;
    };

    // Choosing a facing with the right button held: the image at the press point, the pointer kept near it
    // and hidden. Presentation only.
    class DirectionChoice {
    public:
        enum class State : std::uint8_t { Idle, Choosing, Chosen, Cancelled };

        // Starts choosing from a right-button press at `origin`, with no direction.
        void start(platform::PointerPosition origin) noexcept;
        // Once a frame. Chosen: the button came up, direction() is the choice. Cancelled: a left or middle
        // press or a lost focus. Both are returned once and end the choice; Idle while there is none.
        [[nodiscard]] State update(const platform::Input& input);
        // Of the last frame of the choice; none near the press point.
        [[nodiscard]] std::optional<sim::Direction> direction() const noexcept { return m_direction; }
        // Ends a choice in progress; nothing without one.
        void cancel() noexcept {
            if (m_active) {
                release();
            }
        }
        [[nodiscard]] bool active() const noexcept { return m_active; }
        [[nodiscard]] std::optional<MarchImage> image() const noexcept;
        // Hides or shows the system cursor and warps it as the choice asks. Call once a frame, also after
        // the choice ended. `hideCursor` is false when there is no UI to draw the image.
        void syncCursor(platform::Window& window, bool hideCursor);

    private:
        // The one way out: the pointer goes back to the press point, the image is hidden.
        void release() noexcept;

        bool m_active = false;
        bool m_cursorHidden = false;
        std::optional<sim::Direction> m_direction;
        platform::PointerPosition m_origin;
        std::optional<platform::PointerPosition> m_warp;
    };

    // The march's direction choice: starts on a right-button press that may order the selected group, ends
    // on the release of the button (with an order) or when it is cancelled (without one).
    class GroupMarch {
    public:
        // Once per frame. `press` is set when the right button went down inside the map and the UI did not
        // take it. Returns the order of a finished choice; the caller enqueues it.
        [[nodiscard]] std::optional<sim::OrderGroupWalk>
        update(const platform::Input& input, const sim::World& world, std::uint8_t hand,
               const std::optional<GroupSelection>& selection, const std::optional<MarchPress>& press);

        // The walk order a right press on `target` gives the selected group when no direction is chosen (the
        // minimap's), or nothing when the press may not order it: the checks a march starts with.
        [[nodiscard]] static std::optional<sim::OrderGroupWalk>
        walkOrder(const sim::World& world, std::uint8_t hand, const std::optional<GroupSelection>& selection,
                  sim::TilePos target);

        // Whether a right press in the map is a walk the selected own group may not take, which Remake
        // answers with the reject sound and no direction choice: a tile `hand` has not explored, whatever
        // stands there, or one without a house (any owner, as the hand knows the ground) or another hand's
        // unit that canOrderWalk refuses. False without a selected living group of `hand`.
        [[nodiscard]] static bool refusesWalk(const sim::World& world, std::uint8_t hand,
                                              const std::optional<GroupSelection>& selection,
                                              const MarchPress& press);

        // As DirectionChoice::syncCursor().
        void syncCursor(platform::Window& window, bool hideCursor) {
            m_choice.syncCursor(window, hideCursor);
        }

        // Ends a choice in progress without an order (the pause does; Remake cancels it too).
        void cancel() noexcept {
            m_choice.cancel();
            m_pick.reset();
        }

        [[nodiscard]] bool active() const noexcept { return m_choice.active(); }
        [[nodiscard]] std::optional<MarchImage> image() const noexcept { return m_choice.image(); }
        // The tile highlighted while choosing: the one of the press.
        [[nodiscard]] const std::optional<render::TerrainPick>& pick() const noexcept { return m_pick; }

    private:
        void start(platform::PointerPosition origin, const sim::World& world, std::uint8_t hand,
                   const std::optional<GroupSelection>& selection, const MarchPress& press);
        DirectionChoice m_choice;
        sim::EntityId<sim::Group> m_group;
        sim::TilePos m_target;
        std::optional<render::TerrainPick> m_pick;
    };

}
