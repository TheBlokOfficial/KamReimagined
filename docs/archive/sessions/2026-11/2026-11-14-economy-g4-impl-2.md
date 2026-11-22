# 2026-11-14: session 93, economy G4 implementation 2

## Scope

G4 slices 5 to 8 of the roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)): the rest of the school.

## Done

- **Slice 5** (`1634f7b`): `SchoolRemove{house, slot, andFollowing}` and `SchoolMove{house, from, to}` (variant indices
  18, 19), `SchoolEnqueue::moveTo` applied add-then-move. Remake confirms S3 and S5 (`KM_HouseSchool.pas:185-228`). No
  new state, no save bump.
- **Slice 7** (`4f580c5`): school page WIP button (sprite 41 when idle), progress bar, five queue icons
  (`141 + type`, recruit 154, checked against Remake's GUIIcon), gold stock − 1 while training, Train disabled at a
  full queue; the school animates Work1..Work5 from one phase helper shared with the bar (pure read in
  `houseAnimation`). Button icons now take the team colour (`widgets.cpp`).
- **Slice 6** (`8c30f0b`): scenario orders `schoolEnqueue` (with `moveTo`), `schoolRemove` (with `following`),
  `schoolMove`; house expectations `training`, `schoolQueue`; `school_queue_vocabulary.json`.
- **Slice 8** (`e1bf359`): slot input as in `KM_GUIGameHouse.pas:1457-1468` (RMB/Alt, then Shift, then Ctrl, else
  remove), Shift/Ctrl on Train.
- Docs (`94884cb`): deviation #39, S7 and the §12 lookups of slices 5 and 7 settled.

## Decisions

- Orchestrator: Remake refreshes the house panel every tick (`KM_InterfaceGamePlay.pas:4273` → `UpdateSelectedObject`
  → `Show`), so the live bar and queue are not a deviation.
- Orchestrator: progress 0 in the initial 10 ticks, 120/150 in phase 5 (deviation #39, under the session-91 rule of
  coherent mechanics over Remake bugs).

## Next steps

1. Fix two school page bugs the owner found in game (a fix session before slice 9): the gold row overlaps the queue
   (layout from slice 7 on top of the 6 px lift of slice 4; compare with the Remake rows in
   `docs/research/kam-remake/economy-g4-people-ui.md` §1), and the unit scrolls left and right of the chosen one must
   be greyed out, as in Remake. Third: the owner sees the bar start growing only after a while, but at once in
   Remake (r16397). Deviation #39 (0 in the initial 10 ticks) rests on a reading of `KM_HouseSchool.pas:293-305` in the
   reference checkout `c24539f`; recheck it, including the `fTrainProgress` field reset at `:278-279`, and whether the
   r16397 formula differs. If Remake fills the bar from the start tick, follow it and drop or rewrite #39. The rest of the school (bar, animation, slot clicks, Shift/Ctrl on Train) is still to
   be checked in game.
2. Slice 9 (thought bubbles). Its mapping was done and the implementer stopped before editing; rerun a short mapping
   or brief from these facts: `UnitThought{None, Quest, Home}` at `unit.hpp:696-701`, save check `<= Home` at
   `:854-855`, no bubble drawing anywhere yet; `unit_sprites.cpp` `addUnit` `:167-215`, `push` `:158-165`, flag depth
   model `:223-254`; thought ids in `sprites-units.md:171-191` are 0-based (RXX + 1), to verify against the archive.
   Planned: global `thoughtSprites` ranges in `units.json`, append `Build, Stone, Wood, Eat, Death` to `UnitThought`
   (stored values stay ≤ Home), pure `shownThought`. Builder thought points for the later small sim slice:
   `KM_UnitTaskBuild.pas:157,232,258,405,415,458,517,569,703`.
3. About 40 stale agent worktrees sit in `.claude/worktrees`; the owner may want them cleaned.

## State

- Branch `main` at `e1e7f39`, all slices merged and pushed; quick suite 1029/1029.
- Not reviewed: `c45fb84..main`, about 21k added lines in `src`.
