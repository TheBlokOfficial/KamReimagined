#pragma once

#include <kr/data/color.hpp>
#include <kr/game/unit_pick.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/army_panel.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // The bridge between the group page and the world (ADR-0010 points 1, 2 and 8): the page's model from
    // the world's views, and the world's commands from the page's actions. Presentation only.

    // Remake text ids and GUI.rxx sprite numbers that follow the unit's unit.dat record
    // (UnitTypeDefinition::datRecord): the name is text 58 + record, the scroll sprite 521 + record.
    inline constexpr std::uint32_t kUnitNameFirstText = 58;
    inline constexpr std::int32_t kUnitScrollFirstSprite = 521;
    // The TX_UNIT_TASK_* texts of a warrior's activity (docs/research/kam-remake/gui-texts.md).
    inline constexpr std::uint32_t kActivityAttackingHouseText = 191;
    inline constexpr std::uint32_t kActivityFiringText = 192;
    inline constexpr std::uint32_t kActivityFightingText = 193;
    inline constexpr std::uint32_t kActivityStormText = 194;
    inline constexpr std::uint32_t kActivityAttackingText = 195;
    inline constexpr std::uint32_t kActivityMovingText = 196;
    inline constexpr std::uint32_t kActivityIdleText = 197;

    // What one member does, in Remake's order (GetWarriorActivityText, gui-unit-panel.md Q3): a fight (Firing
    // for a ranged member), a storm run, an attack on a house, a walk (Attacking while the group attacks a
    // unit, else Moving), else Idle. Entering or leaving a building has no warrior action here.
    [[nodiscard]] std::uint32_t warriorActivityText(const sim::Unit& member, bool ranged,
                                                    bool groupAttacksUnit);

    // The member the page shows: `selection.member` while it lives and belongs to the group, else the
    // leader.
    [[nodiscard]] sim::EntityId<sim::Unit> shownMember(const sim::World& world,
                                                       const GroupSelection& selection);

    // What the page shows for the selected group, or nothing when the group or its member is gone.
    // `localHand` decides whether the buttons work: the group must be its own and take the player's orders
    // (acceptsGroupOrder); `teamColor` is the owner's flag colour.
    [[nodiscard]] std::optional<ui::GroupPanelModel> groupPanelModel(const sim::World& world,
                                                                     const GroupSelection& selection,
                                                                     std::uint8_t localHand,
                                                                     std::optional<data::Rgb8> teamColor);

    // The command of a button asked for: Stop halts; a rotation turns by armyRotationSteps (left minus,
    // right plus); the row buttons change the units per row by armyMultiplier (MoreRows, Remake's "Add
    // line", plus; FewerRows minus), nothing when the multiplier is 0. The other buttons have no order yet.
    [[nodiscard]] std::optional<sim::Command> armyCommand(sim::EntityId<sim::Group> group,
                                                          const ui::ArmyAction& action);

}
