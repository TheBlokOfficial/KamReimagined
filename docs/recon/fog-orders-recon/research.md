# Orders onto never-revealed fog tiles: recon

Read-only. `git log` could not be run (no shell in this session), so commit messages are not covered. Remake paths are
under `D:\Projekty\kam_remake_ref\src` (untrusted, read only). Owner correction applied: Remake allows ordering into
fog; refusing it is OUR planned deviation, modelled on Remake's forbidden-tile refusal.

## 1. Remake r16397 behaviour

**Fog value.** `CheckTileRevelation` returns a byte (`game\KM_FogOfWar.pas:414`): 0 = never seen, `FOG_OF_WAR_MIN` 80 =
explored but not visible, 255 = visible (`common\KM_Defaults.pas:531-534`). Remake's own gates on clicks use `= 0` /
`> 0`, i.e. never-seen only.

**Walk onto a fogged tile: not refused by fog (Observable, the leak).** Only real terrain refuses.
- Right button down, own group selected, SP/MP: if the cursor is not on an enemy unit or any house, `group.CanWalkTo(cell, 0)`
  decides. True: the direction arrow starts. False: `gSoundPlayer.Play(sfxCantPlace, gCursor.Cell, False, 4)` and no
  arrow (`gui\KM_InterfaceGamePlay.pas:3659-3700`, sound at 3699). Observable.
- `CanWalkTo` is terrain only: `TKMTerrain.RouteCanBeMade` passability plus WalkConnect (`units\KM_Units.pas:2095`,
  `terrain\KM_Terrain.pas:4107-4131`). No fog read. Internal.
- Right button up: `CmdArmy(gicArmyWalk, ...)` and `PlayWarrior(spMove)` only `if fSelectingTroopDirection and
  group.CanWalkTo(P, 0)` (`KM_InterfaceGamePlay.pas:4117-4120`). A press on a forbidden tile started no arrow, so on
  release: no order, no voice, silence. Observable.
- Minimap right click: `CanWalkTo` then order and voice; refusal is silent, no sound (`KM_InterfaceGamePlay.pas:746-764`).
- Rally/cut point (barracks, town hall, woodcutters): `RouteCanBeMade` fails, `sfxCantPlace` (4085); no fog test
  (`4063-4087`).

**Forbidden-tile refusal to copy (Observable).** On press: reject sound `sfxCantPlace` at the clicked cell (gain 4);
no direction arrow; on release: no order, no acknowledgement voice, no marker. Cursor: unchanged (default); no refusal
cursor. The refusal needs the selected group to be own (`IsSelectedMyObj`), not joining, no beacon, SP/MP and not lost
(`3659-3665`). An ally unit on the tile does not block the press; an enemy unit or any house on the tile skips the
check (`3672-3678`: no arrow, no sound; release then attacks).

**Attack unit under fog: impossible (Observable).** `ObjectUID = -1` when `CheckRevelation(cursor) <= FOG_OF_WAR_MIN`
(`render\KM_RenderPool.pas:1961-1962`, via `gui\KM_InterfaceGame.pas:694`), so `HitTestCursor` finds no unit there.
That covers grey tiles too (<= 80). The attack cursor needs `CheckTileRevelation > 0` (`KM_InterfaceGamePlay.pas:3853-3865`):
never-seen tiles get the default cursor, grey tiles still show it if something is hit, but the unit hit already fails.

**Attack hidden house: allowed in Remake (Observable, the leak L1).** `HitTestCursor` falls back to `gHands.HousesHitTest(cell)`,
no fog test (`hands\KM_HandSpectator.pas:203-209`); `MouseUp` sends `gicArmyAttackHouse` plus attack voice
(`KM_InterfaceGamePlay.pas:4110-4114`). Already closed here (section 3).

**Other orders.**
- Left-click select on a never-seen tile (`= 0`): no selection; sound `sfxCantPlace` only when the cursor mode is
  erase/road/field/wine/houses and not replay/spectate (`3947-3952`). Plain selecting gives silence. Observable.
- Building and fields: road, field and wine drag/press require `> 0` (`3650`, `3793`); house plans, `CanAddHousePlan`
  fail with `sfxCantPlace` (`4003-4013`); first-storehouse exception (`hands\KM_Hand.pas:1099-1100`). Observable.
- Storm, halt, formation, feed, split, link: no tile, no fog read (not in the fog grep of `units\KM_UnitGroup.pas`).
- Script orders (`scripting\KM_ScriptingActions.pas:5382`) check `CanWalkTo` only, no fog. Internal.

**Changelog.txt (post r16397 entries).** The grep of `Changelog.txt` for fog, reveal, unexplored, black found nothing about
orders; nothing touches the findings above. (Lines 461, 649, 1884, 1969 are map actions, beacons, lobby: unrelated.)
Verified by grep only, not by reading the whole file.

## 2. Why it was skipped here

**Verdict: found by research, but the design decided the opposite; it was never written down as a deviation and never
planned.** The slice that implemented orders under fog (S7, S11) built exactly what the design said: walk onto an
unexplored tile is ALWAYS accepted.

Evidence:
- Research saw the leak: `docs/research/kam-remake/fog-of-war-player.md:53` "L3 ... Probing blocked vs free tiles in black
  areas", `:51` L1, `:55` L5 "Walking into fog is not stopped ... L3 gives the pre-check".
- The design chose to remove the probe by accepting everything, not by refusing: `docs/design/fog-of-war.md:84`
  "On an unexplored tile the walk order is always accepted with arrow and voice"; `:85` rally "Accepted on unexplored tiles
  without the route check"; `:63` "so no order gives feedback about what the hand has not seen".
- Plan: `docs/design/fog-of-war.md:214` S7 "walk and rally on unexplored tiles accepted ... plans refused on never-explored
  tiles"; `:220` "S1-S11 are done (session 148)".
- ADR-0029: `docs/decisions/0029-fog-of-war.md:42` "walk and rally targets check only believed passability. Orders under
  fog follow the table in the note."; consequence `:97` "orders that give no feedback about unseen ground".
- Code that implements it: `src/sim/src/group_order.cpp:209-211` `canOrderWalk` returns true for an unexplored tile
  (doc comment `src/sim/include/kr/sim/world.hpp:596-600`). Tests pin it: `tests/data/scenarios/fog_dynamic_unexplored_walk.json`.
- Not a deviation: `docs/design/deviations.md:10` (#12) lists only classic/dynamic modes, radius, memory; no word on orders
  into fog. Only plan placement on never-explored tiles is a written refusal (`fog-of-war.md:82`, "owner, session 141").
- The old UI note "The cursor's Block mark on unrevealed tiles waits for fog of war" (`docs/backlog.md:85`, B-036) was
  about the build cursor, not orders. It is the only backlog hit.
- No evidence in these documents that the owner was asked to accept walk-into-fog; the session-141 owner remark covers
  plans only. Not verified against session logs or git history.

So: not "dropped" and not "broken": the opposite was chosen in the design review of the research leaks, on the reasoning
that accepting every unexplored tile leaks nothing. The owner's rule (refuse like a forbidden tile) also leaks nothing
for those tiles, but it costs something the design preserved: marching a scout into the black to explore (Remake allows it).

## 3. Our code today

- Walk press (right button down): `src/game/src/game_input.cpp:1073-1086` makes a `MarchPress`; `GroupMarch::update/start`
  `src/game/src/group_march.cpp:63-129`. `start` returns silently when `walkOrder` fails (`:118-120`); release rechecks
  `world.canOrderWalk` (`:83`). There is no `raiseSound` in `group_march.cpp`, so today even a forbidden-tile walk
  refusal (mountain) plays no reject sound, unlike Remake's `IGP:3699`. Inference from absence of any call there and in
  `game_input.cpp:1073-1107`; not run.
- Minimap right click: `game_input.cpp:392-395` via `GroupMarch::walkOrder` (`group_march.cpp:93-112`), silent as in Remake.
- Attack: `src/game/src/group_attack.cpp:6-31`: not visible tile means only a remembered enemy house (ghost) is
  a target; an unexplored hidden house is therefore NOT attackable, it becomes a walk. The owner's report of clicking a
  hidden house to attack is not reproduced by this code; what happens instead is a walk order accepted onto the house's
  tile? `walkOrder` refuses only `playerTile(...).lock == House` (`group_march.cpp:104-107`), which is empty ground on an
  unexplored tile, so the walk is accepted (no voice difference: Send voice). Worth the owner re-checking whether what he saw
  was the walk (troops march up to the house), not an attack.
- Sim validation: `World::apply(OrderGroupWalk)` `src/sim/src/group_order.cpp:477-482` runs only `mayOrderGroup`
  (`acceptsGroupOrder`, `src/sim/src/group_order_gate.cpp:5-17`: fight and player-block flags) and `orderGroupWalk`, which
  replaces an unreachable target (`world.hpp:586`). The sim does NOT call `canOrderWalk`. `canOrderWalk` is a UI-only
  query. A modified client could walk anywhere; harmless for probing only because the order is accepted either way.
  Attack on unknown houses is gated in the sim (S7, `fog.seenHouseAt`).
- Fog readable for the local hand: `world.fog().isExplored(hand, tile)` (`src/sim/include/kr/sim/fog.hpp:156`,
  `fog.cpp:127`), `isVisible`. The UI already reads it (`group_attack.cpp:15`).
- Existing reject sound: `raiseSound(kSoundCantPlace, kSoundCantPlaceGain)` `game_input.cpp:30-34` (ordinal 30, gain 4,
  Remake's value), used for rally refusal `:390`, `:1081` and plan refusals `:868`, `:914`, `:931`.

## Proposed fix

Layers: both. The UI refuses (arrow, sound, no order); the sim also rejects for multiplayer safety and replay consistency.

1. `sim` (`group_order.cpp:204-217`): `canOrderWalk` returns false for an unexplored tile (hand-owned groups). Keep grey
   handling (believed passability).
2. `sim` `apply(OrderGroupWalk)` (`group_order.cpp:477`): for Player source, drop the command when
   `!canOrderWalk(group, tile)` (determinism: same on every machine, a drop is a no-op). AI source: leave (the AI uses
   `ignoreFog` and `canGroupWalkTo`, `classic_controller.cpp:239,312`); Mission/Script exempt as now (`fog-of-war.md:88`).
3. `sim` rally: `canSetRallyPoint` (`barracks.cpp:89` already tests `isExplored` for something; check it) refuses
   unexplored tile; UI already plays cantPlace at `game_input.cpp:390,1081`.
4. `game`: on right press with an own group selected, an eligible tile, no enemy unit and no house (the Remake conditions
   `IGP:3659-3678`) and `!canOrderWalk`: `raiseSound(kSoundCantPlace, kSoundCantPlaceGain)`, no arrow. Today no sound exists
   even for a mountain, so this adds the missing Remake sound for both, which the owner should know changes terrain refusals too.
5. Cursor: no change (Remake keeps the default cursor).
6. Docs: add the deviation to `deviations.md` (#12 or a new number, Polish) and amend `fog-of-war.md:84-85,214`,
   ADR-0029 `:42`; update `world.hpp:596-600`.

**Size.** Read ~250 lines (group_order.cpp 190-220 and 470-510, group_march.cpp, game_input.cpp 1060-1110, barracks.cpp 80-95,
the scenarios). Write ~40-60 production lines (sim ~15, game ~25, comments) plus doc edits and ~3 scenarios. Modules:
`sim`, `game`, `content` only if scenario vocabulary is missing (`canOrderWalk` exists, `scenario_file.hpp:286`). One slice,
fits one agent.

**Tests to pin.** Scenarios (ADR-0017), since the sim validates:
- Rewrite `fog_dynamic_unexplored_walk.json` (it pins the opposite behaviour, 4 `canOrderWalk` hits) to expect `allowed: false`;
  check `fog_classic_keeps_explored.json`, `fog_dynamic_grey_walk_*.json` still hold (grey tiles unchanged).
- New scenario: player `OrderGroupWalk` onto an unexplored tile is dropped (group stays idle, no state change); same order from a
  Mission source is applied.
- Scenario: rally onto an unexplored tile refused.
- `game` side: sound refusal is UI, not simulation: no pixel/UI test needed (CLAUDE.md); optionally one unit test that
  `walkOrder` returns nullopt.
- Save/determinism: the existing fog determinism and mission run cover the dropped command; AI mission replays (TSK02/TSK08
  scripted attacks) must still pass, as they use `Mission`.

## Open questions

1. **Meaning of "fog".** The deviation text does not exist, so undecided. Recommendation: never explored only (value 0 in
   Remake terms, the classic black), grey tiles stay orderable. It matches Remake's `= 0` gates, the plan rule
   (`fog-of-war.md:82`) and keeps remembered ground usable. In dynamic mode "not visible" would block marching to any
   remembered tile and conflicts with `fog-of-war.md:65`.
2. **Scouting.** Refusing never-explored tiles means troops cannot be sent into the black to explore, unlike Remake and the
   original. Players can still walk to the edge of the explored area and reveal by moving. Recommendation: accept, but let the
   owner confirm because it changes how scouts work. If not wanted, alternative: allow, but refuse by forbidden terrain
   (what Remake leaks).
3. **Missions needing orders into black.** Remake campaign missions and AI orders: AI unchanged, Mission unchanged;
   recommendation as in point 2 above.
4. **Sound on refusal of terrain tiles.** Adding the Remake reject sound to ordinary mountain refusals follows Remake
   (`IGP:3699`); recommendation: do it in the same slice.
5. **Owner's hidden-house attack.** Our code refuses it; recheck what he saw (walk, not attack), or a classic-mode ghost case.
