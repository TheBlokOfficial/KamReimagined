Pinned to commit 1187ffe. Code map for the join mode UI slice; not updated.

Excerpts are trimmed (elisions marked `...`); line numbers are of the pinned commit.

## 1. UI: army panel

`src/ui/include/kr/ui/army_panel.hpp:35-40, 76-86, 115-116, 140`
```cpp
struct ArmyAction { ArmyButton kind = ArmyButton::Stop; platform::MouseButton button = Left; platform::Modifiers modifiers; };
inline constexpr int kArmyPageWidth = 180;
inline constexpr int kArmyPanelY = 160;
inline constexpr std::array<ArmyButtonSpec, kArmyButtonCount> kArmyButtons{{
    ...
    {ArmyButton::Split, {0, kArmyPanelY + 138, 56, 34}, 31, 624, platform::Key::S, 'S'},
    {ArmyButton::Join, {62, kArmyPanelY + 138, 56, 34}, 30, 623, platform::Key::L, 'L'},
    {ArmyButton::Feed, {124, kArmyPanelY + 138, 56, 34}, 29, 162, platform::Key::F, 'F'},
}};
// Split, join and feed are shown disabled until the simulation has those orders.
[[nodiscard]] bool armyButtonEnabled(ArmyButton button, const GroupPanelModel& model) noexcept;
[[nodiscard]] std::optional<ArmyAction> armyKeyAction(const platform::Input& input, const GroupPanelModel& model);
[[nodiscard]] std::optional<ArmyAction> actionOf(const UiClick& click) const noexcept;   // ArmyPanel member
```
`GroupPanelModel` (army_panel.hpp:43-59): fields teamColor, unitNameText, scrollSprite, activityText, ownerName, condition, memberCount, unitsPerRow, `acceptsOrders`, `acceptsStorm`, `showArmy`.

`src/ui/src/army_panel.cpp:53-81` (enabled rule and key action)
```cpp
case ArmyButton::Split: return model.acceptsOrders && model.memberCount > 1;
case ArmyButton::Join:
case ArmyButton::Count: break;          // -> false
...
std::optional<ArmyAction> armyKeyAction(const platform::Input& input, const GroupPanelModel& model) {
    for (const ArmyButtonSpec& spec : kArmyButtons)
        if (input.wasPressed(spec.key) && armyButtonEnabled(spec.kind, model))
            return ArmyAction{spec.kind, platform::MouseButton::Left, input.modifiersAtPress(spec.key)};
```

`src/ui/src/army_panel.cpp:83-103, 109-111, 133-140, 148-155` (build and apply)
```cpp
ArmyPanel::ArmyPanel(UiTree& tree, const data::LocalizedTexts& texts) {
    m_page = addPage(tree, {0, 0, kArmyPageWidth, kArmyPanelY + 172});
    m_name = tree.addLabel(kNameBox, {}, FontId::Outline, m_page, TextAlign::Center);
    ...
    for (const ArmyButtonSpec& spec : kArmyButtons) {
        const ControlId id = tree.addButton(spec.box, tree.gui(spec.sprite), m_page);
        tree.control(id).hint = hintWithKey(texts.text(spec.hintText), spec.keyName);
        m_buttons[static_cast<std::size_t>(spec.kind)] = id;
    }
void ArmyPanel::apply(UiTree& tree, const data::LocalizedTexts& texts, const GroupPanelModel* model, int flagFrame) const {
    if (!showPage(tree, m_page, model != nullptr)) return;
    ...
    for (const ArmyButtonSpec& spec : kArmyButtons) {
        Control& control = tree.control(button(spec.kind));
        control.enabled = armyButtonEnabled(spec.kind, *model);
        control.visible = model->showArmy;
    }
    tree.control(m_activity).visible = model->showArmy;  // also m_stack, m_count
```
`actionOf` loops kArmyButtons and returns `ArmyAction{spec.kind, click.button, click.modifiers}` when `click.control == button(spec.kind)`.

Page helpers `src/ui/include/kr/ui/panel_kit.hpp:15-31`: `addPage(tree, box)` (hidden panel), `placePage`, `showPage(tree, page, shown)` (sets visible, returns shown).

Sub-page pattern: none to reuse. `house_panel.hpp` has `SitePage`/`SchoolPage`/`BarracksPage` as model structs for one page (`house_panel.hpp:48-128`); there is no hide-other-children-and-show-another-panel precedent. The new join page is a second `addPage` child panel (or a second set of controls under `m_page` with visibility toggled in `apply`), built in the `ArmyPanel` constructor; the join page origin (0,160) equals `kArmyPanelY`, so its children use page-relative y 30 and 95 (Remake: panel at (0,160), label (0,30) 180x65, Cancel (0,95) 180x30).

Panel host `src/game/src/panel_ui.cpp:111-123, 155-207`
```cpp
void PanelUi::showGroup(const std::optional<ui::GroupPanelModel>& model, float seconds) {
    m_group = model; ...
    m_army.apply(m_tree, m_texts, m_group ? &*m_group : nullptr, m_flagFrame);
PanelUpdate PanelUi::update(const platform::Input& input, bool armyKeys) {
    m_tree.setHintsEnabled(armyKeys);
    ...
    if (const auto action = m_army.actionOf(click)) { result.army.push_back(*action); }
    ...
    if (armyKeys && m_group) {
        if (const auto action = ui::armyKeyAction(input, *m_group)) result.army.push_back(*action);
    }
```
`src/game/include/kr/game/panel_ui.hpp:39-52` `PanelUpdate` holds `std::vector<ui::ArmyAction> army;`. `armyKeys` is currently `!m_march.active()` (game_input.cpp:266): the existing switch that blocks army hotkeys during a direction choice; the join mode can reuse it (`!m_march.active() && !m_joining`).

## 2. Game input

`src/game/src/game_input.hpp:79-81, 87-92, 206-209` (comments trimmed)
```cpp
void followSplit(const sim::World& world, const sim::GroupSplit& split);
void select(const GroupSelection& selection) noexcept { m_selection = selection; m_house = {}; m_unit = {}; }
...
bool m_singleSplitPending = false; // the last Split click was a Ctrl one; reset by each Split click
```
Other members: `m_hover` (:207), `m_selection` (:208), `m_overOwnUnit/m_overOwnHouse/m_overEnemy` (:241-243) with public getters `overOwnUnit()/overOwnHouse()/overEnemy()` (:128-133), `GroupMarch m_march` (:247). Selection also dropped by `selectUnit/selectHouse` (:94-107) and by tab clicks (game_input.cpp:278-287, `m_selection.reset()`).

`src/game/src/game_input.cpp:66-90` (`update`): `before = m_selection`; `updateUi`, `updateWorld`; if the selection changed, `showSelection(...)` is called again the same frame.

`src/game/src/game_input.cpp:96-144` (validateSelection, followSplit: the only reader of the flag)
```cpp
void GameInput::validateSelection(const sim::World& world) {
    if (m_selection && !selectionHolds(world, *m_selection)) m_selection.reset();
    ...
void GameInput::followSplit(const sim::World& world, const sim::GroupSplit& split) {
    if (!m_selection || m_selection->group != split.source || split.owner != m_options.localHand) return;
    ...
    if (m_singleSplitPending) {
        m_singleSplitPending = false;
        m_selection = GroupSelection{split.created, created->members.front()};
        return;
    }
    if (shown->group == split.created) { /* nearest member that stayed */ }
```
`src/game/src/game_input.cpp:146-150` `onEvents` calls `followSplit(world, *split)` for each `sim::GroupSplit`; other branches handle HouseDestroyed / UnitDied (:152-185).

`src/game/src/game_input.cpp:496-511` (the army command path; the only place the flag is set)
```cpp
if (m_selection) {
    for (const ui::ArmyAction& action : update.army) {
        if (const auto command = armyCommand(m_selection->group, action)) {
            session.enqueue(m_options.localHand, *command);
            if (const auto* split = std::get_if<sim::OrderGroupSplit>(&*command)) {
                m_singleSplitPending = split->single;
            }
            ...Storm cooldown start...
```
Join returns `std::nullopt` from `armyCommand` today, so the new Join case must be handled before/instead of this `armyCommand` branch (the click only enters the mode).

`src/game/src/game_input.cpp:824-875` (world step: left click selection, hover)
```cpp
m_hover = mouseCaptured ? std::nullopt : pickUnderPointer(input.pointer(), terrain, map);
m_overOwnUnit = false; m_overOwnHouse = false; m_overEnemy = false;
if (m_options.terrainEditor) { ...return; }
validateSelection(session.world());
if (m_buildOpen) updateBuildClick(input, mouseCaptured, session);
else if (!mouseCaptured) updateSelection(input, map, session);
updateMarch(input, map, mouseCaptured, session);          // always, also under capture
...
// updateSelection (:847-875)
const sim::EntityId<sim::Unit> unit = session.unitAt(at);
m_overOwnUnit = isOwnUnit(world, m_options.localHand, unit);
...
m_overEnemy = attackTargetAt(world, m_options.localHand, m_selection, unit, tile).has_value();
if (input.wasReleased(platform::MouseButton::Left)) {
    if (const auto selected = selectionFor(world, m_options.localHand, unit)) select(*selected);
    else if (isSelectableCitizen(...)) selectUnit(unit);
    else if (ownHouse) selectHouse(house);
}
```
Selection triggers on left button release; `session.unitAt(at)` is the pick.

`src/game/src/game_input.cpp:884-926` (`updateMarch`: right button press/release issues orders)
```cpp
if (at && !mouseCaptured && input.wasPressed(platform::MouseButton::Right)) {
    const sim::TilePos tile = marchTargetTile(m_hover, *at, terrain.width, terrain.height);
    if (selectedOwnBarracks(session.world())) { ...SetRallyPoint... }
    else { press = MarchPress{tile, m_hover, session.unitAt(*at)}; m_rightDownInMap = true; }
}
if (const auto order = m_march.update(input, session.world(), m_options.localHand, m_selection, press))
    session.enqueue(m_options.localHand, *order);
...
if (input.wasReleased(platform::MouseButton::Right)) {   // armed -> attackTargetAt -> enqueue attack
```
Join mode must skip `updateMarch` (or at least the press and the attack on release) and turn RMB into a cancel.

Esc: `src/game/src/application.cpp:342-344` quits the game unless the build tab is open: `if (input.wasPressed(platform::Key::Escape) && !m_input.buildOpen()) m_window.requestClose();` The only other Esc user is `game_input.cpp:786` (build tab: `update.backClicked || Escape || Right button` leaves build). The join mode must be added to that application.cpp condition (like `buildOpen()`), via a public `joining()` getter, and handled in GameInput.

Hotkeys: `armyKeyAction` only (panel_ui.cpp:201-205), gated by `armyKeys`; march direction choice blocks it via `!m_march.active()` (game_input.cpp:266).

## 3. group_panel.cpp

`src/game/src/group_panel.cpp:134-165` (`armyCommand`, declared `group_panel.hpp:80-81`)
```cpp
std::optional<sim::Command> armyCommand(sim::EntityId<sim::Group> group, const ui::ArmyAction& action) {
    switch (action.kind) {
    case ArmyButton::Stop:  return sim::OrderGroupHalt{group};
    ...
    case ArmyButton::Feed:  return sim::OrderGroupFeed{group};
    case ArmyButton::Split: return sim::OrderGroupSplit{group, action.modifiers.ctrl};
    case ArmyButton::Join:
    case ArmyButton::Count: break;
    }
    return std::nullopt;
}
```
The model builder (`groupPanelModel`, group_panel.cpp above :125) is where `acceptsOrders`/`acceptsStorm` are filled; Join enabled needs only `acceptsOrders` (link is refused by the sim for other cases).

## 4. Cursors

`src/game/include/kr/game/panel_layout.hpp:62-78`
```cpp
enum class CursorKind : std::uint8_t {
    Default, Scroll0 ... Scroll7, Drag,
    Info,   // over a unit of the local hand
    Attack, // over an enemy the selected group can attack
    Count };
struct CursorSpec { std::int32_t sprite; std::int32_t offsetX; std::int32_t offsetY; };  // :81-85
```
`src/game/src/panel_layout.cpp:6-19` (sprite = GUI.rxx number, hand-measured offset)
```cpp
{451, 0, 0},   // Drag
{452, 0, 9},   // Info
{457, 20, 10}, // Attack
```
JoinYes/JoinNo do not exist in code (grep `Join` in `src/game` finds only group_panel.cpp:160). `game_ui.cpp:135-136, 172-178` loads every `kCursorKindCount` sprite and builds cursors; `GameUi::showCursor(window, kind)` (game_ui.cpp:189) shows one. Adding two enum values before `Count` plus two spec rows is enough.

Per-frame choice, `src/game/src/application.cpp:434-450` (`cursorKind`)
```cpp
if (m_input.camera().dragging) return CursorKind::Drag;
const CursorKind scroll = input.focused() ? edgeScrollCursor(edgeScroll(screen.position, screen.bounds)) : CursorKind::Default;
if (scroll != CursorKind::Default) return scroll;
if (m_input.overEnemy()) return CursorKind::Attack;
return (m_input.overOwnUnit() || m_input.overOwnHouse()) ? CursorKind::Info : CursorKind::Default;
```
Remake ids (research, `docs/research/kam-remake/gui-widgets.md:148-149`): `kmcJoinYes` sprite 460, offset (0,18); `kmcJoinNo` sprite 450, offset (0,20). Cross-check in Remake source: enum order `kmcDefault, kmcInfo, kmcAttack, kmcJoinYes, kmcJoinNo, ...` (`D:\Projekty\kam_remake_ref\src\res\KM_ResTypes.pas:230`); offset tables index 3 and 4: `CURSOR_OFFSET_X = (0,0,20, 0, 0,-8,...)`, `CURSOR_OFFSET_Y = (0,9,10,18,20,44,...)` (`...\src\KM_System.pas:89-90`). The sprite numbers themselves are in the research note, not re-derived here.

Remake choice, `D:\Projekty\kam_remake_ref\src\gui\KM_InterfaceGamePlay.pas:3825-3837`
```pascal
if fGuiGameUnit.JoiningGroups and (gMySpectator.Selected is TKMUnitGroup) then
begin
  group := TKMUnitGroup(gMySpectator.Selected);
  if (entity <> nil) and (entity is TKMUnitWarrior) and (entity.Owner = gMySpectator.HandID)
  and not group.HasMember(TKMUnitWarrior(entity))
  and (UNIT_TO_GROUP_TYPE[TKMUnitWarrior(entity).UnitType] = group.GroupType) then
    gSystem.Cursor := kmcJoinYes
  else
    gSystem.Cursor := kmcJoinNo;
  Exit;
end;
```
This branch sits after the build-mode `Exit` (:3815-3821) and before the Info/Attack choice, so it beats Info/Attack but not edge-scroll/drag (Remake line 3818 scroll check applies only in build mode; in KaM Reimagined keep the existing Drag/scroll precedence).

## 5. Sim

`src/sim/include/kr/sim/command.hpp:249-258`
```cpp
struct OrderGroupSplit { EntityId<Group> group; bool single = false; };
// ui-gaps.md section 1: `group` joins `target` at once, its members at the end of the target's list.
struct OrderGroupLink { EntityId<Group> group; EntityId<Group> target; };
```
`src/sim/src/group_link.cpp:14-47` (checks and effect)
```cpp
if (command.group == command.target || !mayOrderGroup(hand, command.group) || !m_groups.isAlive(command.target)) return;
...
if (target.owner != hand || !groupType || groupTypeOf(target) != groupType ||
    source.members.size() + target.members.size() > Group::kMaxMembers) return;
... moveMemberTo(target, command.target, id) per member ...
m_events.emplace_back(GroupDied{.group = command.group, .owner = source.owner});
static_cast<void>(m_groups.kill(command.group));
orderRepeat(target, false);
```
So after a link the source group is dead (`GroupDied`) and `m_selection` becomes invalid at the next `validateSelection`. There is no `GroupLinked` event; selection must move to the target by the UI (select the target group with the clicked member as shown member) at issue time, or the command path would need an event.

`src/sim/include/kr/sim/world_event.hpp:169-180`
```cpp
struct GroupSplit {
    EntityId<Group> source;
    EntityId<Group> created;
    std::uint8_t owner = 0;
    friend bool operator==(const GroupSplit&, const GroupSplit&) = default;
};
using WorldEvent = std::variant<..., MarketTraded, GroupSplit>;
```
Emitted once at `src/sim/src/group_split.cpp:86`: `m_events.emplace_back(GroupSplit{.source = id, .created = createdId, .owner = old.owner});` inside `World::orderGroupSplit(EntityId<Group> id, bool single)` (:18); `single` is a parameter there, so adding `.single = single` is one line. Applied by `apply(hand, OrderGroupSplit)` at :90-94. Other users of `GroupSplit` found by grep: only `game_input.cpp:108,148` (consumer) and tests; the command codec encodes `OrderGroupSplit`/`OrderGroupLink` (`src/sim/src/command_codec.cpp:160-163`), the scenario table builds `OrderGroupLink` (`src/content/src/scenario_order_table.cpp:504`). Events are not saved (not part of the codec) as far as this map shows; not verified for the replay/event hash.

What the UI can read now (public):
- Group type of a warrior: `world.unitDefinitions().types.types[static_cast<size_t>(unit->type)].groupType` (`std::optional<data::UnitGroupType>`, `src/data/include/kr/data/unit_types.hpp:80`); the sim uses `m_unit_definitions.types.types[...]` the same way (group_link.cpp:21-24). Check the accessor name for the public `World` getter before use (the sim file uses the private member `m_unitDefinitions`); `unit_sprites.cpp:311-312` reads it from `types.types[...].groupType` in game code.
- In a fight: `bool groupInFight(const World&, const Group&) noexcept` (`src/sim/include/kr/sim/group_combat.hpp:14`).
- Group of a unit: `unit->group`; selection helpers `selectionFor(world, hand, unit)` -> `GroupSelection{group, member}` for a living own grouped warrior (`src/game/include/kr/game/unit_pick.hpp:93-103`), `selectionHolds` (:110), `isOwnUnit` (:114).

## 6. Text ids

KaM Reimagined passes the Remake id as a number straight into the spec/constant and resolves it with `texts.text(id)`: Join hint is the literal `623` in `kArmyButtons` (army_panel.hpp:84), `kConditionText = 157; // TX_UNIT_CONDITION` and `kScrollHintText = 1186; // TX_UNIT_SCROLL_HINT` (`src/ui/src/army_panel.cpp:22-23`), resolved at army_panel.cpp:89-90, 97. Remake ids (`D:\Projekty\kam_remake_ref\KM_TextIDs.inc`):
```
:180  TX_ARMY_JOIN_SELECT = 166; //Select|group
:181  TX_ARMY_JOIN_CANCEL = 167; //Cancel
:926  TX_TROOP_LINK_HINT = 623; //Link up troop|Hold Shift to link several groups
```
Remake builds the join page at `D:\Projekty\kam_remake_ref\src\gui\pages_game\KM_GUIGameUnit.pas:175-177` (panel (0,160) TB_WIDTH x182; label (0,30,TB_WIDTH,65) fntOutline taCenter; Cancel (0,95,TB_WIDTH,30) bsGame). The Select text has `|` as a line break (check how `LocalizedTexts` renders `|`; label `wrap`/line breaks are used elsewhere, e.g. `m_activity` has `wrap = true`).

## 7. Existing tests (names only)

`tests/ui/army_panel_test.cpp`, `tests/ui/army_panel_spec_test.cpp`, `tests/game/panel_ui_test.cpp`, `tests/game/game_input_test.cpp`, `tests/game/group_panel_test.cpp`, `tests/game/group_panel_spec_test.cpp`, `tests/game/group_march_test.cpp`, `tests/game/group_march_spec_test.cpp`. Likely to need edits: `army_panel*_test` (Join enabled), `game_input_test` (split follow; `m_singleSplitPending`).

## Design findings

- Mode flag: `bool m_joining` in `GameInput` (next to `m_march`), with a public `joining()` getter for `application.cpp` (Esc, cursor) and for the `PanelUi`/`ArmyPanel` page switch via a flag passed in `showGroup`/`showSelection` (`showSelection` already runs every frame, game_input.cpp:515), e.g. a `joinMode` field in `GroupPanelModel` or a separate bool arg to `ArmyPanel::apply`.
- Page switch: new join controls (label, Cancel) built in the `ArmyPanel` constructor, toggled in `apply`; hide the normal controls while joining. The Cancel click needs a new action: e.g. `ArmyButton::JoinCancel` or a `joinCancelClicked` in `PanelUpdate`. A new `ArmyButton` enum value would be walked by the `kArmyButtons` loops (size `kArmyButtonCount`), so a separate control id plus a `PanelUpdate` flag is the lower-risk option.
- `armyButtonEnabled` Join: `model.acceptsOrders` (sim refuses invalid links itself). `armyCommand` Join stays `nullopt`; GameInput intercepts `ArmyButton::Join` in the update.army loop (game_input.cpp:497) and sets `m_joining` instead of enqueuing. Also the L hotkey reaches the same action through `armyKeyAction`.
- Blocking in mode: pass `armyKeys = !m_march.active() && !m_joining` (game_input.cpp:266) to stop hotkeys (the Join key itself too, which is Remake behaviour); skip `updateMarch` press/attack in the mode (game_input.cpp:842) and make RMB cancel there; left click goes to a new `updateJoinClick` replacing `updateSelection`'s select branch (game_input.cpp:866-873) while still computing `m_overOwnUnit` etc.
- Selection ordering risk: `OrderGroupLink` kills the source group at the next tick, and `validateSelection` (called in `updateWorld`, `showSelection`) resets `m_selection` when the group dies. Calling `select({targetGroup, clickedMember})` right when enqueueing is correct (target survives, clicked member is in it) and is exactly what the spec says; do not select the source afterwards. Shift keeps the mode, so the next click uses the new selection (the target) as `group` and is always another group; if the command is refused (full group, 20-member cap `Group::kMaxMembers`) the selection still moves, which matches Remake (not verified here).
- Command arrives a tick later: a second click in the same frame/tick before the first link ran would enqueue a link from the same (new) target group: fine; but a click on a member that the first link will have moved yields a stale `unit->group` read at click time. Read group from `session.world()` at click time (accepted limitation, harmless: sim re-validates).
- Fight exit: check `groupInFight` of `m_selection->group` each frame in the mode (e.g. in `updateWorld` after `validateSelection`); `groupInFight` is in `kr/sim/group_combat.hpp`. Also exit the mode when the selection is lost (`validateSelection`, tab click, selectUnit/selectHouse), otherwise the page stays shown with no group (`showGroup` with nullopt hides the page anyway, but `m_joining` would stay set and block the march).
- Esc: `application.cpp:342` must not `requestClose` while joining (same pattern as `!m_input.buildOpen()`), and GameInput consumes the Esc to leave the mode.
- Cursor: add `JoinYes {460, 0, 18}` and `JoinNo {450, 0, 20}` to `CursorKind` and `cursorSpec`; `cursorKind()` (application.cpp:434) gets a getter like `joinCursor()` returning optional valid/invalid, checked before Attack/Info. Valid = own warrior (`selectionFor` has value), in another group (`!= m_selection->group`), same `groupType`; compute it in `updateSelection`-equivalent alongside `m_overOwnUnit`. Note `GameUi` creates cursors from all `kCursorKindCount` sprites at load, so the sprites must exist in GUI.rxx (450, 460 are in the research table).
- Drop `m_singleSplitPending`: add `bool single = false;` to `GroupSplit` (world_event.hpp:170), set `.single = single` at group_split.cpp:86, use `split.single` in `followSplit` (game_input.cpp:118), delete the field (game_input.hpp:209) and the assignment (game_input.cpp:500-502). A benefit: the single-split follow no longer depends on the click's state when the event arrives (replay/lag safe). Check tests comparing `GroupSplit` by `operator==` (defaulted, so it includes the new field).
- Unverified: whether `World` has a public accessor for unit definitions used for the group type; whether any save/hash covers events.
