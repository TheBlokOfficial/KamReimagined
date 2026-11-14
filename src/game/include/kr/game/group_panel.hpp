#pragma once

#include <kr/data/color.hpp>
#include <kr/game/unit_pick.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/army_panel.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // The bridge between the group page and the world (ADR-0010 points 1, 2 and 8): the page's model from
    // the world's views, and the world's commands from the page's actions. Presentation only.

    // Remake text ids and GUI.rxx sprite numbers that follow the unit's unit.dat record
    // (UnitTypeDefinition::datRecord): the name is text 58 + record, the scroll sprite 521 + record.
    inline constexpr std::uint32_t kUnitNameFirstText = 58;
    inline constexpr std::int32_t kUnitScrollFirstSprite = 521;
    // The warrior activity texts, TX_UNIT_TASK_* (docs/research/kam-remake/gui-texts.md, "Aktywnosc").
    inline constexpr std::uint32_t kActivityAttackingHouseText = 191;
    inline constexpr std::uint32_t kActivityFiringText = 192;
    inline constexpr std::uint32_t kActivityFightingText = 193;
    inline constexpr std::uint32_t kActivityStormText = 194;
    inline constexpr std::uint32_t kActivityAttackingText = 195;
    inline constexpr std::uint32_t kActivityMovingText = 196;
    inline constexpr std::uint32_t kActivityIdleText = 197;

    // The activity text of one warrior (gui-unit-panel.md Q3, KaM Remake GetWarriorActivityText), checked in
    // this order: a fight is Firing for a ranged type, else Fighting; a storm run; a house attack; a walk is
    // Attacking while its group's order is an attack on a unit, else Moving; otherwise Idle. Entering and
    // leaving a building (Moving in the original) does not exist for a warrior here.
    [[nodiscard]] std::uint32_t warriorActivityText(const sim::World& world, const sim::Unit& member,
                                                    const sim::Group& group);

    // The member the page shows: `selection.member` while it lives and belongs to the group, else the
    // leader.
    [[nodiscard]] sim::EntityId<sim::Unit> shownMember(const sim::World& world,
                                                       const GroupSelection& selection);

    // The most ticks a storm order can keep a soldier of the group running (deviation #27): the last row's
    // start delay plus the longest stamina in tiles at the slowest storm step, all from the rules data.
    [[nodiscard]] std::uint32_t stormRunTicks(const sim::World& world, const sim::Group& group);

    // The groups whose storm button is greyed, each until a sim tick. UI-side state, not saved: after a load
    // every button is enabled. Counted in sim ticks, so a pause holds it.
    class StormCooldowns {
    public:
        // Greys `group` from tick `now` for `runTicks` ticks; forgets the expired and replaced entries.
        void start(sim::EntityId<sim::Group> group, std::uint32_t now, std::uint32_t runTicks);
        [[nodiscard]] bool active(sim::EntityId<sim::Group> group, std::uint32_t now) const;

    private:
        struct Entry {
            sim::EntityId<sim::Group> group;
            std::uint32_t readyTick = 0;
        };
        std::vector<Entry> m_ready;
    };

    // What the page shows for the selected group, or nothing when the group or its member is gone.
    // `localHand` decides whether the buttons work: the group must be its own and take the player's orders
    // (acceptsGroupOrder); `teamColor` is the owner's flag colour. `stormCooling` greys the storm button
    // (StormCooldowns::active).
    [[nodiscard]] std::optional<ui::GroupPanelModel>
    groupPanelModel(const sim::World& world, const GroupSelection& selection, std::uint8_t localHand,
                    std::optional<data::Rgb8> teamColor, bool stormCooling = false);

    // What the page shows for one selected citizen: flag, name, scroll and condition only (showArmy false),
    // or nothing when the unit is gone.
    [[nodiscard]] std::optional<ui::GroupPanelModel> unitPanelModel(const sim::World& world,
                                                                    sim::EntityId<sim::Unit> unit,
                                                                    std::optional<data::Rgb8> teamColor);

    // The command of a button asked for: Stop halts; a rotation turns by armyRotationSteps (left minus,
    // right plus); the row buttons change the units per row by armyMultiplier (MoreRows, Remake's "Add
    // line", plus; FewerRows minus), nothing when the multiplier is 0. The other buttons have no order yet.
    [[nodiscard]] std::optional<sim::Command> armyCommand(sim::EntityId<sim::Group> group,
                                                          const ui::ArmyAction& action);

}
