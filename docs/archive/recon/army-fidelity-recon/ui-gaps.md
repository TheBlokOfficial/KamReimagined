Pinned to commit `844ce41` (main). Recon of army UI gaps: join, split, scroll click. Not updated after this commit.

Remake paths: `G` = `kam_remake_ref/src/gui/pages_game/KM_GUIGameUnit.pas`, `IGP` = `src/gui/KM_InterfaceGamePlay.pas`, `UG` = `src/units/KM_UnitGroup.pas`, `GIP` = `src/game/gip/KM_GameInputProcess.pas`. Most Remake UI facts are already in `docs/research/kam-remake/gui-unit-panel.md` (Q2, Q4) and `gui-selection-orders.md`; this note adds the sim-side reading and the our-code audit.

## 1. Join (link) and split in Remake r16397

**Buttons (Observable).** `Panel_Army` at (0,160), row 4 at y=138, 56x34, `bsGame`: Split (0,138) rxGui 31, hint `TX_TROOP_SPLIT_HINT` (text 624, "Separate troop (%s). Separate one unit from troop (Ctrl + %s)"), key S; Join (62,138) rxGui 30, hint `TX_TROOP_LINK_HINT` (text 623, "Link up troop|Hold Shift to link several groups"), key L. Our `kArmyButtons` already has both with these ids and keys (`src/ui/include/kr/ui/army_panel.hpp:83-84`). Enable rule (G:519-539): Split = acceptOrders and Count > 1; Join = acceptOrders. A hotkey equals a left click with the held modifiers, so Ctrl+S = split single (G:557-558, research Q2).

**Split flow (Observable, G:494-501, UG:1724-1793, 1620-1719).** No confirmation, no target. Click sends `gicArmySplit`, Ctrl+click `gicArmySplitSingle`; the group's voice `spSplit` plays at click time. Rejected when Count < 2 or the leader (members[0]) is in a storm action (UG:1735-1737, 1636). Rules:
- One unit type: the new group gets floor(Count/2) members. Correction to the research note, which quotes the outer formula: the outer leader pick (`Count div 2 + ...`, UG:1750) only fixes the type; the inner `OrderSplit` recomputes the leader as `fMembers[clamp(Count - newCnt + min(unitsPerRow, newCnt) div 2, 0, Count-1)]` (UG:1654). The new group is the last newCnt members, led by that middle-of-first-row member, who is removed from the old list and becomes members[0] of the new group; the others are inserted behind him in their old order (UG:1675-1686).
- Mixed types: new leader = first member whose type differs from members[0]; the new group = all members of that type, unless `mixed` (script only) (UG:1752-1778, 1680).
- Split single: new 1-man group from the LAST member (`fMembers[Count-1]`, UG:1747); same code path as the normal split with newCnt = 1 (not `OrderSplitUnit`). If the player still has the old group selected, selection moves to the new group (UG:1787-1792).
- Both groups: `unitsPerRow` kept (UG:1696-1697, clamped by the setter to the new Count); old group `OrderRepeat(False)`; new group `CopyOrderFrom(old, ...)` (UG:1712-1713, 1576-1602): same order kind (walk, attack), `fOrderLoc` copied; if old order is WalkTo and the new leader is mid-walk, the new group's order point = that leader's current walk target (UG:1704-1709); no order -> halt at the new leader's tile with the old direction. Hunger reminder timer copied. Order is "not forced" (`aForced=False`).
- Selection of the old group otherwise stays; the shown member moves to the nearest remaining one if he left (UG:1689-1693).
- Peacetime blocks split and link (`BLOCKED_BY_PEACETIME`, GIP:153-155; Internal gate, Observable in MP only).
- No dedicated cursor. No timing: the split is instant in the command's tick.

**Join flow (Observable, G:503-509, IGP:3912-3933, G:542-550).** Click or L on Join: `Panel_Army` hides, `Panel_Army_JoinGroups` shows at (0,160): label `TX_ARMY_JOIN_SELECT` "Select|group" (fntOutline, (0,30) 180x65) and a Cancel button (0,95) 180x30 (`TX_ARMY_JOIN_CANCEL`). Mode flag `fJoiningGroups`. While on: cursor `kmcJoinYes` over an own warrior not in the selected group with the same `GroupType`, otherwise `kmcJoinNo` (IGP:3815-3837); left click on a valid target plays `spJoin` and sends `gicArmyLink(selected, targetGroup)`; target must already have a group (a barracks leaver may not: click ignored, mode stays); Shift held keeps the mode for the next link, otherwise it ends. Invalid target: nothing, mode stays. Cancel: Cancel button, Esc (first in the close order, IGP:3341), RMB (IGP:4057-4061), the group entering a fight, cinematic; army hotkeys and march orders are blocked in the mode (IGP:3662, 4092). Selection change to a house clears it (IGP:4222); changing selection by hotkeys is unverified.
- Shift+digit (IGP:3397, 2878-2889): `Selection_Link` joins the selected group into the group remembered on that digit slot (same GroupType, not itself), `spJoin`; SP/MP only. This is a second entry to the same command.

**Link rules (Observable, UG:1514-1559).** Same `GroupType` only (melee, anti-horse, ranged, mounted via `UNIT_TO_GROUP_TYPE`); not itself; both alive and owned by the issuer (GIP:941-951). Unit types inside a type may differ (pikemen into lancers). Source members are moved one by one into the target at the END of its list (`AddMember(..., -1)`), each turned to the target's direction (UG:683-697); the target keeps its leader and formation (`unitsPerRow` unchanged unless the setter clamps); the source group ceases to exist. If the source was selected, selection and the shown member move to the target. Target then `OrderRepeat(False)`: repeats its own order so the newcomers walk to their new slots (a halted group walks to the current order point). Instant, no timing.

**Internal.** Command wire form: `gicArmySplit/SplitSingle` Int1 (group id), `gicArmyLink` Int2 (both ids) (GIP:227-229); executed in `ExecCommand` GIP:1004-1007. Script events `ProcGroupOrderSplit/Link/BeforeOrderSplit` are out of scope.

## 2. Scroll (unit picture) click

**Observable.** The picture is `Image_UnitPic` at (0,38) 54x100 (rxGui 521+id, team colour) with hint `TX_UNIT_SCROLL_HINT` "Go to selected unit" and a 0.1 hover highlight (G:106-110). Click -> `UnitScrollClick` (G:366-388): the shown unit is the selected unit for a unit selection, or the group's `SelectedUnit` (the member the panel shows; flag bearer by default, the clicked member otherwise) for a group; `fSetViewportEvent(U.PositionF)` sets the viewport position to that unit's float position, a hard jump, no animation, no zoom change; ignored while the hand is in a cinematic (IGP:738-742). No sound. Works for civilians and for allied or enemy units too (no ownership check in G:366). Related "jump to" in IGP: `SelectNextGameObjWSameType` selects the next object of the same type and centres on a unit via `PositionF` (IGP:3000-3016, key unknown); houses select-next centre similarly (IGP:3018+, not read); `kfCenterAlert` (IGP:3147) centres on the last alert; house panel has no picture click in the unit page. Nothing else on the unit panel jumps.

## 3. What we have

| Piece | State | Source |
|---|---|---|
| Split / Join buttons | built with sprite, hint, key; `armyButtonEnabled` returns false for both (comment "shown disabled until sim has those orders"); disabled button ignores mouse and key | `army_panel.cpp:64-66,91-95`, `army_panel.hpp:83-84,115` |
| Command wiring | `armyCommand` returns `nullopt` for Split/Join | `game/src/group_panel.cpp:158-162` |
| Sim commands | none: the Command variant has Halt, Formation, AttackUnit/House, Storm, Feed, no Split/Link; no World::orderGroupSplit/Link | `sim/command.hpp:52-77,253-257`; grep `Split|Link` in `src/sim` finds only the barracks recruit join |
| Existing join helper | `World::nearestJoinableGroup` + `kJoinRadius = 5` for a fresh recruit (ADR-0020 point 1: rally and linking), same GroupType rule; NOT the player link; there is no "move members between groups" routine | `sim/src/barracks.cpp:24,132,169`, `world.hpp:690-696` |
| Join mode UI | absent: no join page, no Select/Cancel labels, no JoinYes/No cursor, no Esc/RMB handling; ADR-0010 lists it as deferred | `docs/decisions/0010-in-game-ui.md:154-156` |
| Scroll picture | `m_scroll` is a plain image (no hint, no hover, no click action); `ArmyPanel::actionOf` knows only the 9 buttons; `UiClick` for it is not routed | `army_panel.cpp:85,123-126,144-151` |
| Camera API | `game::Camera{centreX, centreY, zoom}` in tile units, plus `clampCamera(camera, map, view)`; no helper "centre on point"; nothing calls it from the panel. A fix sets `centreX/centreY` and clamps | `game/camera.hpp:27-42,63` |
| Position source | `GroupSelection{group, member}` already holds the shown member (like Remake's SelectedUnit); `shownMember()` exists; a float position for a unit comes from the pose code (`UnitPose`) or the integer tile | `unit_pick.hpp:93-98`, `group_panel.hpp:40`, `unit_sprites.hpp:127` |
| Command pipeline | UI click -> `PanelUi` update.army vector -> `GameInput` `armyCommand` -> `session.enqueue` (replay-safe) | `game_input.cpp:477-489` |
| Sounds | no warrior speech (`spSplit`, `spJoin`, etc.) at all in `src`; ADR-0010 defers them | grep `spJoin|WarriorSpeech` empty |

## 4. Other army-related gaps (list only)

- Warrior voices on every army button and selection (`spHalt`, `spRotLeft/Right`, `spStormAttack`, `spFormation`, `spEat`, `spSplit`, `spJoin`, `spSelect`): none (ADR-0010:155).
- Selection hotkeys 1-20 (`kfSelect1..20`): Ctrl+N assigns, N selects, Shift+N links (IGP:3370-3400): none (ADR-0010:154 defers them; the "remembered group" store must replay).
- Select next object of the same type with centring (IGP:3000-3016): not found in our `src` (key unverified).
- Alert centring `kfCenterAlert` (IGP:3147) and beacon `kfBeacon` (IGP:3328): not checked in our code; outside the army panel.
- Attack order and cursor `kmcAttack`: deferred in ADR-0010; GoTo/Attack buttons are hidden in Remake, so nothing to add.
- Esc as first-in-order "close mode" (IGP:3338-3342): needed with join mode.
- Panel hotkeys while joining are disabled (G:562), Shift-hold keeps join mode: part of the join flow above.
- Flag hint, name, bar, formation stack, Stop/Rotate/Storm/Rows/Feed: present (checked `army_panel.cpp`).
- Unverified in Remake: the behaviour of Join mode after a selection change by key; r16397 key tables per language (`Changelog.txt:2269`).

## 5. Proposed slices (each <= 300 production lines)

Order follows the workflow rule: thin visible path first, but split needs the sim, so S1 is small.

1. **sim: split command** (~250). Goal: `OrderGroupSplit{group, single}` run as `World::orderGroupSplit`: UG:1620-1793 rules (floor(Count/2), inner leader index, mixed-type split, single from last, reject Count<2 or leader storming, peacetime/acceptsGroupOrder gate, `unitsPerRow` clamp, old `OrderRepeat`, new group copies order incl. mid-walk target, new Group in pool, determinism). Files: `sim/command.hpp`, `sim/world.hpp`, `sim/src/group_split.cpp` (new) or `world.cpp`, scenario vocabulary (`tests/data/scenarios/`) for `split` plus one scenario. Needs a mapping slice first (world group insert, `insertGroup`, order repeat) per the contract.
2. **sim: link command** (~200). Goal: `OrderGroupLink{group, target}`: same GroupType, not self, both alive and own; append members, face target direction, remove source group, target repeats its order; scenario. Files: `sim/command.hpp`, `world.hpp`, `src/group_link.cpp`, scenario vocab.
3. **UI+game: Split button live** (~120, check in game). Goal: enable Split when `acceptsOrders` and members > 1, Ctrl modifier = single, `armyCommand` returns `OrderGroupSplit`; the selection follows the new group on single split. Files: `ui/army_panel.cpp` (enabled rule + test), `game/group_panel.cpp`, `game/game_input.cpp`.
4. **UI+game: Join mode** (~300). Goal: join page (label 'Select|group' text id for `TX_ARMY_JOIN_SELECT`, Cancel), `fJoiningGroups` in `GameInput`, valid-target pick on a left click (own warrior, other group, same type, has a group), `OrderGroupLink`, Shift keeps mode, Esc/RMB/Cancel/fight exit, army keys and march orders blocked in mode, JoinYes/No cursors (rxGui cursor ids need a check in the cursor code). Files: `ui/army_panel.{hpp,cpp}` (join page), `game/game_input.cpp`, `game/group_panel.cpp`, cursor code. May split in two: mode+click (a), cursors+Esc/RMB (b).
5. **UI+game: scroll click centres the view** (~100). Goal: scroll image gets interactive + hover highlight 0.1 + hint `TX_UNIT_SCROLL_HINT` (also on the unit page), click -> centre camera on the shown member (`GroupSelection.member`, or the selected citizen) and `clampCamera`; Remake sets the position without animation and keeps the zoom. Files: `ui/army_panel.{hpp,cpp}` (action `Scroll`), `game/panel_ui.cpp`, `game/game_input.cpp`/application camera hook. Do first if the owner wants a quick win (no sim).
6. **Optional (needs owner direction): warrior voices** for the buttons (audio asset path, ADR-0010 defers it). Not sized.

Open questions for the owner: which of 3-5 first; whether Shift+digit link and selection hotkeys belong to the same phase; deviation entries needed? None proposed, all of the above is Remake-faithful.
