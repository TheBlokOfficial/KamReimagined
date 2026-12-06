# B-039 mapping: hungry-group message (LIBX 180)

Sources: research `docs/research/kam-remake/economy-g4-warrior-food.md` (G4), `docs/research/kam-remake/mission-messages.md`
(MM), Remake ref `D:\Projekty\kam_remake_ref\src` (read only as behaviour reference), our code at HEAD `30d6569`.

## 1. Remake behaviour (r16397)

| Fact | Value | Source |
|---|---|---|
| Trigger | per group, `UpdateState` runs `if fTicker mod 10 = 0 then UpdateHungerMessage`; `fTicker` is the group's own counter (+1 at the start of each state update, so equal to ticks since creation) | KM_UnitGroup.pas:2262-2268 |
| Hungry test | any live (non-null, not dead/dying) member with `Condition < UNIT_MIN_CONDITION` (360) AND `not RequestedFood`; "any member", so one hungry unrequested member is enough; scan breaks at the first | KM_UnitGroup.pas:1982-1991 |
| Timer | ONE per group, `fTimeSinceHungryReminder`, starts 0, saved, copied to the new group on split/merge-like clones | KM_UnitGroup.pas:24,377,461,1700,1821 |
| Hungry: timer | `Dec(timer, 10)`; if `< 1`: script hook, message, `timer := TIME_BETWEEN_MESSAGES` (2400) | KM_UnitGroup.pas:1993-2002 |
| Nobody hungry-unrequested | `timer := 0` (so the next hungry check shows the message at once) | KM_UnitGroup.pas:2003-2005 |
| Dead group | exits before anything | KM_UnitGroup.pas:1980 |
| Who sees it | `ShowMessage(mkGroup, 180, Position, UID, Owner)`: stored in the OWNER hand's MessageLog; dropped when that hand `AI.HasLost`; horn `sfxMessageNotice` gain 2 only if owner is the local spectator hand and it is a normal game (not replay) | KM_Game.pas:1696-1707 |
| Where it lands | the message LOG panel (icon 495 column, rows with icon 588, last 8, left click = select group + centre camera), NOT the script stack (icons 491/492/493, window 409) | MM Q1 lines 29-39, Q3 line 65 |
| Position / link | `Position` of the group and group UID are stored (row click selects the group and centres) | KM_Game.pas:1702; MM line 38 |
| Opt-out | `fDisableHungerMessage` (script) suppresses message only | KM_UnitGroup.pas:1999 |

Verbatim (KM_UnitGroup.pas:1975-2006):
```
procedure TKMUnitGroup.UpdateHungerMessage;
  if IsDead then Exit;
  someoneHungry := False;
  for I := 0 to Count - 1 do
    if (fMembers[I] <> nil) and not fMembers[I].IsDeadOrDying then
    begin
      someoneHungry := someoneHungry or ((fMembers[I].Condition < UNIT_MIN_CONDITION) and not fMembers[I].RequestedFood);
      if someoneHungry then Break;
    end;
  if someoneHungry then
  begin
    Dec(fTimeSinceHungryReminder, HUNGER_CHECK_FREQ);
    if fTimeSinceHungryReminder < 1 then
    begin
      gScriptEvents.ProcGroupHungry(Self);
      if not fDisableHungerMessage then
        gGame.ShowMessage(mkGroup, TX_MSG_TROOP_HUNGRY, Position, UID, Owner);
      fTimeSinceHungryReminder := TIME_BETWEEN_MESSAGES;
    end;
  end
  else
    fTimeSinceHungryReminder := 0;
end;
```

### Flags and discrepancies with the research note
- G4 line 28 matches the code: first message at the first check, then every 2400 ticks (the timer decrements only while
  hungry-unrequested, so time with food ordered does not count and resets to 0 on the first non-hungry check).
  Effective period while the condition holds: 2400 ticks (the check decrements by 10, 240 checks).
- **Discrepancy (note says "message window")**: Remake puts mkGroup in the LOG panel, not the stack/window E3 built.
  MM design hook line 76 already proposes one list with a `kind` (text/house/troop); the slice text says "window from E3",
  so it follows that hook. Owner confirmation below.
- **Discrepancy (Lost rule)**: Remake drops it for a Lost hand (KM_Game.pas:1699); our script `MissionMessage` has no
  Lost check (ADR-0031 line 44-45). Hungry notices should keep Remake's rule (no message once Lost).
- **Not stated in the note**: the member scan reads `RequestedFood` per member, so "no pending request" is per
  member (a group with one requested and one hungry-unrequested member still counts). Our `Unit::foodRequested` is the
  same flag (unit.hpp:873).
- **Text source**: 180 is in the GAME libx (text.eng.libx), not the mission libx; our log entry stores one `text` and the
  window resolves it through `m_missionTexts` only (see §2). Needs a kind/source discriminator.
- Sound: gain 2 (not the script's 4); our `playMessageNotice(float gain = 2.0F)` already exists
  (sound_director.hpp:83-87), the comment there names "troop hungry" as a later caller.
- `Position` (group centre) and clickable jump: in Remake only through the log row; E3's window has no Go to button
  (panel_ui.hpp:260 "Go to is never shown"). A jump needs either a Go to button (TX 170/171, spec in MM line 47) or is dropped.

## 2. Our code

### 2.1 Sim: unit condition, food, group (no hunger message code exists)
- `Unit::foodRequested` unit.hpp:873; `rules.hungryBelow` (=360, data) used at unit.hpp:962, house_panel.cpp:312,
  deliver.cpp:362, inn.cpp:153; `rules.feedBelow` (1485) at group_order.cpp:524-530.
- Order feed (verbatim group_order.cpp:516-532):
```
    void World::apply(std::uint8_t hand, const OrderGroupFeed& command) {
        ...
        const std::int32_t feedBelow = m_unitDefinitions.types.rules.feedBelow;
        for (const EntityId<Unit> member : group.members) {
            Unit& unit = *m_units.get(member);
            if (!unit.foodRequested && unit.condition < feedBelow) {
                unit.foodRequested = true;
                openFoodDemand(member);
            }
        }
    }
```
- Clear on delivery: deliver.cpp:173 `warrior.foodRequested = false;`.
- Group loop (the place for the check): group_order.cpp:709-754 `World::updateGroups()`, runs `m_groups.forEachAlive`, has
  `const std::uint32_t age = m_tick - group.bornTick;` and `if (fightEvery != 0 && age % fightEvery == 0)
  { checkForFight(group, combat); }` (lines 723,730-732). `age % 10 == 0` equals Remake's `fTicker mod 10`
  (Group::flagFrame, group.hpp:77-79, is the same counter). Called from world.cpp:986, before units, so a feed
  delivered in tick T clears `foodRequested` after the check of T (Remake: groups also update before units).
  Declaration world.hpp:1046.
- `Group` (group.hpp:37-126): add `std::uint16_t hungerTimer = 0;`. Its `visit` (group.hpp:83-125) is shared by
  save, load, hash and schema archives (`Pool<Group>::visit`, world_save.cpp:353), so adding `ar.value(self.hungerTimer)`
  at the end saves and hashes it; `operator==` is defaulted (group.hpp:75). Inference: hash goes through the same visit
  (HashArchive instantiations appear for EventState; verify the same holds for Pool<Group>).
- Group creation sites that must carry the timer: `createGroupFrom` group_split.cpp:102-127 (designated initialiser;
  add `.hungerTimer = like.hungerTimer` as Remake copies it, KM_UnitGroup.pas:1700,1821), barracks.cpp:160, world.cpp:262
  (default 0).
- Constants: 10 and 2400 belong in data. `GroupRules` (movement_rules.hpp:77-85, assets_src/units/movement.json:17-18 holds
  `orderDoneEvery`, `fightCheckEvery`, parsed at movement_rules.cpp:113-119) is the neighbour; add
  `hungerCheckEvery` (uint8, 10) and `hungerRepeat` (uint16, 2400). The 360 stays `rules.hungryBelow`.

### 2.2 Events up, message log (E2/E3)
- Existing path: `MessageAction` appends `{m_tick, text}` to `m_missionEvents.logs[hand]` and emits
  `MissionMessage{hand,text}` (event_state.cpp:176-179, world_event.hpp:254-262, variant at :280-285).
- `MessageLogEntry {uint32 tick; uint16 text;}` (event_state.hpp:78-83); log saved as `tick,text` pairs
  (event_state.cpp:138-151) with count bound `kMaxMissionEvents * kMaxEventActions` = 255*16 (event_state.hpp:23-24).
- **Hazard**: `EventState::isValid` rejects a load when `log.size() > delivered[hand]` where `delivered` counts message
  actions of fired events (event_state.cpp:101-119); hungry entries would break it. And a 2400-tick repeat per group over a
  long match could exceed the 4080 count bound. So: either a separate per-hand `std::vector<TroopNotice>`
  capped (drop oldest; Remake shows only the last 8), or add `kind`+`group` to `MessageLogEntry` and fix isValid and the
  bound. Recommended: keep `logs` for script messages untouched and add a second bounded list, see §3.
- Game side: `MessageStack` (game/src/message_stack.hpp:14-43) is a filter over `world.messageLog(hand)` by log INDEX
  (`sync(logSize)`, `restore(logSize, deleted)`), `match_screen.cpp:54-56` `localMessages`, `:100` restore, `:253-260` text
  resolved with `m_missionTexts.text(log[...].text)` (mission libx), `:433-441` `phaseEvents` syncs and plays
  `playMessageNotice(4.0F)` when `delivered > 0`. Icon sprite is a single constant `kMessageIconSprite = 491`
  (panel_ui.hpp:252); 493 is the group icon (MM line 15, e3-map.md:14). The game libx used for panel texts is
  `m_ui->panel().texts()` (match_screen.cpp:251), where TX 180 resolves.
- Saved view state: `m_session.setDeletedMessages(m_messages.deleted())` (match_screen.cpp:173,185), indices into the log;
  if hungry entries get a second list the deleted-index space must be unified (single merged index) or the stack must
  hold (source, index) pairs.

### 2.3 Save and hash
- `kWorldSaveVersion = 87` (src/sim/include/kr/sim/world_save.hpp:20). Adding `Group::hungerTimer` and any log/list change
  bumps it to 88. D2 (status.md:51) documents the version "before S3f, which bumps it" (S3f, status.md:52): whichever merges
  second takes the next number; no code conflict beyond that one constant and the docs list.
- Loader validation: Group::visit `ar.check`s; add none for the timer beyond range (uint16 is enough; <= hungerRepeat).

### 2.4 Scenario vocabulary (ADR-0017)
- Hand-scope: `messageCount` and `message` (by text index) in scenario_expect_table.cpp:1205-1220 read only
  `world.messageLog(hand)`; fields in scenario_file.hpp (HandE::messageCount/message). Nothing for kind or a notice list.
- Setup already exists: group `condition` (scenario_file.hpp:165-167) and `orders` with `feed` (feed_hungry_warrior.json:40);
  group expectation `foodRequested` (scenario_expect_table.cpp:898-905), `conditionMin/Max`.
- Needed: a hand field counting/asserting notices, e.g. `hungerMessageCount` (and optionally `hungerMessageGroup: "army"`),
  plus an `at`-tick form to pin first message at tick 10 and the next at +2400 (use `during`/`at` with the count, as
  existing `at`-expectations do). Scenario cases: (a) condition 300 -> count 1 at tick 10, still 1 at 2409, 2 at 2410;
  (b) feed ordered at tick N before the first check -> 0; (c) condition 2700 -> 0.
- Because the group is spawned at tick 0, `age = tick`, so the first check is tick 10 (`m_tick - bornTick = 10`).

## 3. Proposed design (for the implementer)
1. `Group::hungerTimer` (uint16, saved, hashed, copied on split). Constants in movement.json `group`.
2. `World::updateHungerMessage(Group&)` called from `updateGroups` when `age % hungerCheckEvery == 0`; scan members
   (alive, condition < hungryBelow, !foodRequested); logic exactly as the Pascal above. Skip when
   `handOutcome(group.owner) == Lost` and for non-human hands (`m_handControllers`, group_order_gate.hpp:11) so AI hands
   do not grow the list.
3. Output: new `WorldEvent` `TroopHungry{hand, group, tile}` appended to the variant (world_event.hpp:280-285) and an entry in a
   bounded per-hand notice list (last 8 would match Remake; or unbounded within a cap) saved in EventState or a new
   block; `Position` = leader tile. Game: stack gets a `kind` per item, icon 493 for the group kind, text from the game
   libx (TX 180) instead of mission libx, horn at gain 2 (`playMessageNotice()` default).
4. Version 87 -> 88.

## 4. Size (lines)
Excerpts above cover the core edit sites. Further to read: world.hpp group parts (~60), group_split.cpp (~60),
movement_rules.cpp group parser (~40), panel_ui.hpp message parts (~60), match_screen.cpp message code (~120), message_stack.cpp
(~55), scenario_file.hpp + expect table hand parts (~80), event_state.cpp save/valid (~60), tests CMake/scenario registry (~30)
= ~565.
Write: sim (group field, update fn, event, list, save) ~140; data + json + parser ~25; scenario vocabulary ~35 +
3 scenario files ~150; game (kind per stack item, icon, text source, gain) ~80; docs (sim.md, save list) ~20 = ~450.
Fits one opus agent only barely given the sim/game/scenario span (one slice should stay in one subsystem): **split**
- B-039a (opus, sim): timer, event, saved list, scenario vocabulary and three scenarios; read/write ~340/~300.
- B-039b (sonnet, game): stack kind, icon 493, game libx text, gain 2, optional Go to; read/write ~230/~100.
