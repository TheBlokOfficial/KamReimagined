# Smoothed animations (Remake "HD movements" / "HD animations"): cost study

Read-only study, no build. Remake paths are under `D:\Projekty\kam_remake_ref` (r16397, untrusted, read as behaviour
reference only). Tags: **O** Observable, **I** Internal. "Verified" = read in code; "inferred" = not read.

## 0. Deferral: where and why

- **B-010** (2026-11-03) "Animation smoothing, smoother movement frames", pointing at the Polish research
  `docs/research/kam-remake/animation-interpolation.md` (`docs/backlog.md:28`). It sits under "Look and UI"; triage
  calls it a look decision (`docs/recon/backlog-triage-recon/triage.md:70`). No reason beyond "not scheduled" is
  written; the research note itself says "proposal, no decision" and "slice after W6, close open questions 1 and 2
  first" (`animation-interpolation.md:139-142`).
- **Why it could not simply be done (verified, from the decisions):**
  - ADR-0003 point 6: "`.rxa` is skipped; interpolated frames can be rebuilt later in our own pipeline"
    (`docs/decisions/0003-asset-pipeline.md:39`). Sub-frames exist only in `Units.rxa/Houses.rxa/Trees.rxa` plus
    `interp.dat` (`animation-interpolation.md:21-32`). Adding them amends the ADR and is a visible deviation (the
    research calls it D3, `:123`).
  - ADR-0002 point 8 gives movement a prev/curr snapshot but says "Animations: frames change every tick, no
    interpolation" (`docs/decisions/0002-simulation-core.md:113`).
  - ADR-0011 point 15 / `projectile_sprites.cpp:33`: projectiles are "drawn from the flight's progress, jumping each
    tick".
- **What is already done (important, changes the cost):** position interpolation of units exists and is tested, behind
  the command-line flag `--smooth-units`, off by default "because KaM Remake moves a unit together with its animation
  frame once per tick" (`src/game/include/kr/game/application.hpp:46-48`, `README.md:86`,
  `src/game/src/command_line.cpp:189-190`, `tests/game/unit_sprites_test.cpp:432-442`). The "HD movements" and "HD
  animations" checkboxes exist as disabled placeholders (`src/menu/src/game_options_page.cpp:81-82`,
  `src/menu/src/options_page.cpp:72`; Remake rows `docs/recon/ingame-settings-recon/p0-mapping.md:105-106`).
- Not found in `deviations.md` (no match for interpolat/smooth/wygład).

## 1. Remake r16397

### 1.1 Settings (O)

- "HD movements" (TX 1516, hint 1518: "Increase units and projectiles movement resolution") =
  `GFX.InterpolatedRender`; "HD animations" (TX 1526, hint 1528: "Increase number of frames used in animations") =
  `GFX.InterpolatedAnimations`. Both default `False`. Animations take effect only with movements
  (`getter = InterpolatedRender and fInterpolatedAnimations`); the checkbox is disabled while movements is off.
  Source: `animation-interpolation.md:8-19` citing `src/settings/KM_GameSettings.pas:21-29,273-276,492-493` and
  `src/gui/pages_common/KM_GUICommonOptions.pas:294-300,582-584,659-662` (copied from the existing note; the
  `KM_Game.pas` use below re-verified by me).
- Sub-frames come from `.rxa` atlases, loaded only when `AlphaShadows` is on (default true); missing sprite falls back to
  the base frame per sub-frame (`animation-interpolation.md:17,84`).

### 1.2 What is interpolated and how

| Thing | Behaviour | Tag | Source |
|---|---|---|---|
| Time base | `tickLag = clamp(1 - TimeSince(fLastUpdateState)/GameTickInterval, 0, 1)` if movements on, else 0; `TickFrac = 1 - tickLag` published to render | I | `src/game/KM_Game.pas:1539-1552` |
| Tick interval and speed | interval = `SpeedPace / speed` (x multiplier), so alpha is relative to the current speed's interval; `fLastUpdateState` set at each played tick (and each MapEd tick) | I | `KM_Game.pas:1907,1912,3088,3175,3275` |
| Unit position and door/exchange slide | per unit three states (`fCurr`, `fPrev`, `fPrevPrev`), updated once per unit per tick; drawn `Lerp(curr, prev, tickLag)`, i.e. the render shows the previous tick moving to the current one (one tick behind) | I (look: O) | `src/units/KM_UnitVisual.pas:90-113,170-175`; `KM_UnitsCollection.pas:352-365` |
| Unit leaving a house | special case: previous slide gets the door offset so the unit does not "jump" | O | `KM_UnitVisual.pas:98-109`; changelog r13380 "fixed unit jumpy exit from the house" (`Changelog.txt:755`) |
| Unit action, direction, anim step | while moving: from `fPrev` (a new action or direction does not start until the last finished); a unit that just started moving uses `curr` dir/action and `animStep-1` (wrap to `Count-1`); standing: `fPrev`, fraction only if same action/dir and step +1 else 0; `tickLag = 0` gives `curr` | I | `KM_UnitVisual.pas:114-166` |
| Animation sub-frame | `subStep = clamp(floor(8 * stepFrac), 0, 7)` indexes `interp.dat[type][action][dir][step][subStep]`; per-sub-frame fallback to the base sprite | O | `animation-interpolation.md:76-85` |
| Projectiles | position `fPosition - tickLag*speed` (rendered a fraction of a tick back), skipped while negative; frame from `UnitActionByPercent` (arrow/bolt/sling stone/tower stone use `uaSpec` of bowman/crossbowman/rogue/recruit) | O | `src/KM_Projectiles.pas:362-381`; `animation-interpolation.md:88` |
| Group flags | rendered from the flag bearer's `GetLerp` pose; changelog r13380 "smooth render of group flags" | O | `src/units/KM_UnitGroup.pas:2335`; `Changelog.txt:754` |
| Trees, fields, houses (work, smoke, flags, fire), house beasts, thought bubbles | no delay (current `gTerrain.AnimStep`), only the sub-frame from `TickFrac`; needs HD animations | O | `src/render/KM_RenderPool.pas:611,641,855-862,987,1132`; `animation-interpolation.md:98-100` |
| Camera | not tied to this feature (scroll is wall-clock smooth); terrain water/lava tiles do not use `TickFrac` | O | `animation-interpolation.md:114` |
| Hit-testing | tile based on the simulation position (`TKMUnitsCollection.HitTest(X, Y)`), not on the drawn position | I | `src/units/KM_UnitsCollection.pas:213-219`, `src/hands/KM_Hand.pas:370-372` |

### 1.3 Edge cases

- **Spawn, house exit:** `fVisual` created with prev = curr = unit state at creation (`KM_UnitVisual.pas:80-87`), so no
  lerp from nowhere; house exit handled as above. (O/I)
- **Pause:** `fLastUpdateState` is not touched while paused, so `TimeSince` grows and `tickLag` clamps to 0: the frame
  shows `curr`. Inferred from the clamp (`KM_Game.pas:1542-1544`); the pause path itself not read.
- **Game speed:** interval changes with speed; at high speed alpha is still the fraction of the current interval
  (`KM_Game.pas:1907-1912`). (I)
- **Fog:** nothing special in the unit visual; fog is laid over sprites per pixel (existing finding in
  `economy-g4-people-ui` and our `push()` comment `unit_sprites.cpp:218-220`). Not re-verified.
- **Map editor:** visual state updated separately (`KM_UnitsCollection.pas:340-349`, asserts MapEd).

### 1.4 Changelog after r16397

`Changelog.txt:17-21` lists the only entries after r16397 (terrain connectivity, replays without AI, animals blocking
diagonal walking). None touches interpolation. The interpolation entries are older: r13380 initial implementation
(`:749-755,770`), "Fixed HD animations flickering" (`:68`), "Interpolated animation setting should be saved in
settings.xml" (`:386`), RXA modding with interpolated sprites (`:347`).

## 2. Our architecture

### 2.1 How the renderer reads sim state today (verified)

- Overview: fixed tick 10 Hz, render at a variable rate "with interpolation between ticks"
  (`docs/architecture/overview.md:67`); render module has "interpolation" in its remit and reads sim only (`:48`).
- **Loop:** `FixedStepLoop::advance(elapsedNs, speed)` multiplies elapsed by speed, runs `ticks` ticks (capped), and
  returns `alpha = accumulated / tickNs`, a float in [0, 1) (`src/game/src/fixed_step_loop.cpp:23-42`,
  `fixed_step_loop.hpp:7-11`). `GameSession::advance` stores it in `m_alpha`; `frameAlpha()` converts it to
  `core::Fixed` (`game_session.cpp:47-50,234-237`). Paused: `phaseSimulation` calls `holdFrame()` and does not advance,
  so alpha stays frozen (`match_screen.cpp:545-549`). Game speed just scales elapsed time, so more ticks per frame and
  the same alpha semantics as Remake.
- **Snapshot:** `sim::UnitSnapshot` (SoA: generation, posX/posY raw Fixed, direction, animId, animStep, hand, carry,
  owner, flags), two buffers swapped at the end of every tick, "not state: neither saved nor hashed"
  (`src/sim/include/kr/sim/snapshot.hpp:44-81`, swap at `src/sim/src/world.cpp:1059-1063`; capture on load with
  `kNoInterpolate` at `world.cpp:168-172`). Position = tile + `step/stepTotal` of the way to `next` (`snapshot.cpp:16-33`),
  i.e. the sim's own walk progress is already what the snapshot stores. `kNoInterpolate` is set on spawn, load and
  entering a house (`world.cpp:170,233`, `world_houses.cpp:257`); leaving a house (`world_houses.cpp:313,333`) sets
  none, so that frame lerps from the entrance tile (see risks).
- **Drawing:** `buildWorldDrawList(world, unitDat, archive, alpha, filter, out)` calls `poseOf`, which lerps
  previous to current position with Fixed arithmetic (floored to 1/5 px) when generations match and
  `kNoInterpolate` is clear; direction, action and animStep always come from current
  (`src/game/src/unit_sprites.cpp:58-84`, `unit_sprites.hpp:89-91,164-175`). The caller passes
  `unitAlpha(frameAlpha(), m_smoothUnits)`: alpha 1 (current as is) unless `--smooth-units`
  (`game_session.cpp:272`, `unit_sprites.hpp:173-175`). Flags, thoughts, the hand layer and carried wares ride on the
  same pose, so they already follow the interpolated position (`unit_sprites.cpp:324-398`).
- **Projectiles:** `ProjectileSnapshot` is a single buffer holding `progress`, `travelled`, `arc`, start/end; drawn
  at the tick's progress, no alpha (`snapshot.hpp:83-106`, `projectile_sprites.cpp:24-50`,
  `unit_sprites.cpp:450-488`). `buildWorldDrawList`'s alpha is not passed into `addProjectiles`.
- **Animals** are units in the same snapshot (draw list "animals last", `unit_sprites.hpp:84`), so they already follow
  the same path.
- **Houses, terrain, fog, map objects:** `const` views between ticks, no interpolation (ADR-0002 `:114`); house work
  animation steps come from tick counters.
- **No `.rxa` support at all:** no source, tool or test reads RXA (a single grep hit in `cmake/Dependencies.cmake`
  only); `tools/asset_import` has `pack_import`, `input_files` and script converters only.

### 2.2 Determinism and hit-testing

- Interpolation is render-side: alpha is a float in the game layer; the unit lerp uses `core::Fixed` in the game
  layer, nothing written back to `sim`. The snapshot is not saved or hashed, so none of the options changes the state
  hash or save format (unless a slice adds sim state; none below does).
- **Hit-test consistency holds by construction:** `unitAt` picks from the sprites of the last `buildWorldDrawList`
  (`m_drawList`, `m_frameSprites`, `m_sprites->lastFrameOrder()`) with the same alpha, so a click hits what is drawn
  (`game_session.cpp:133-141`, `unit_pick.hpp:58-72`); `unitMapPoint` uses the same `unitPose` and alpha
  (`game_session.cpp:239-249`). Remake picks by tile instead (1.2), so ours is stricter and needs no change. A frame
  of `m_drawList` is stale only for the interval between draw calls.
- Visibility: units, flags and projectiles are culled by the tile of the current state (`unit.tile`,
  `bearer->tile`, projectile `floor(tileX)`; `unit_sprites.cpp:518,531-532,470-474`), not by the drawn position.

## 3. Options with cost

Sizes are estimates, `read/write` lines (Heliotrop mapping rule); tests listed per option. None measured by building.

### Option (a): render-side from the sim's walk progress

Meaning: compute the drawn position from `Unit::step/stepTotal` plus alpha, without a snapshot pair.
Verdict: **not worth it, and weaker than the snapshot.** The sim already advances `step` once per tick and the
snapshot's `posX/posY` already encode it; extrapolating forward from `step/stepTotal` would show a position ahead of
the sim (needs an extra "next step" prediction, wrong at turns, stops and exchanges), whereas Remake and our snapshot
render the known past. Touches game and sim reads, no gain over (b). Not costed further.

### Option (b): previous/current snapshot in the game layer (what exists), finished

Position smoothing for units and animals is done; what is missing is a setting, projectiles, and (optionally) the
Remake delayed-pose rules. Modules: `data` (settings), `menu` (checkbox), `game` (session wiring, projectile drawing),
`sim` (projectile snapshot columns only). Risks:

- Determinism: none (snapshot not state). Save: none (the saved world is unchanged; the setting is in
  `settings.json`, whose schema grows by one field: check how `data::Settings` versions itself).
- Multiplayer: presentation only, each client draws its own alpha; no impact.
- Performance: one Fixed lerp per visible unit per frame; already in place.
- F2 (unit fade at the fog border, status row `docs/status.md:52`): F2 changes how the fog alpha is applied to unit
  sprites; interpolation changes only the feet position. With smoothing on, the fog sample under the feet moves
  continuously, which is what F2 wants (smooth fade as the unit walks into grey). Cull by the current tile (above) means
  a unit stepping into grey disappears at the start of its last-step tick and one stepping out appears at the start of
  the step, up to one tick (100 ms / speed) earlier than its position suggests; with F2's per-pixel fade this should
  be invisible, but F2 should read `footX5/footY5` from the pose (not the tile) and own that cull rule. Order F2 after
  or independent of this feature; they do not touch the same lines except `push()` (inferred).
- Leaving a house: no door slide in our game (`docs/research/kam-remake/economy-house-go-in-out.md:39`), but the
  exit frame lerps from the entrance tile of the inside state; if the position differs from the first outside
  position there is a one-tick slide. Verify with a scenario; fix by setting `kNoInterpolate` at the exit
  (`world_houses.cpp:313,333`), a one-line sim change that is safe (flag not hashed).
- Direction and animStep come from current while the position runs from previous to current. At a turn the unit
  starts turning one tick earlier than Remake's delayed pose. Observable difference only with HD movements on, and
  arguably more consistent with the motion; keep, document as a deviation if the owner cares (open question 3).

Test needs: existing `unitPose` test already pins alpha and `kNoInterpolate`; add (1) a projectile placement test at
alpha 0 / 0.5 / 1 incl. the negative-lag skip and the tick it spawns; (2) settings read/write round trip of the new
field (parser/format rule in CLAUDE.md); (3) a scenario or a draw-list test that a house exit does not slide.
No determinism test change.

### Option (c): HD animations with the Remake sub-frames (.rxa + interp.dat)

The only way to match "HD animations". Modules: `tools/asset_import` (read `.rxa`, `interp.dat`), `data` (new pack
tables), `render` (atlas, 2-4x sprite count), `game` (sub-frame select), `menu` (checkbox), ADR-0003 amendment.

- **Asset cost:** RXA reading = zlib atlases + per-sprite size/pivot/SizeNoShadow/mask (format in
  `docs/research/kam-remake/data-formats.md`, per the note `animation-interpolation.md:125-130`); `interp.dat`
  6 sections of `i32[30][8]` per key, about 4.6 MB (`data-formats.md:27`). Sprite counts quoted by earlier research:
  63198 + 10173 + 2869 interpolated frames (`original-assets.md:46`, not verified here); the boundary of `.rxx` ids vs
  `.rxa` ids is unresolved (`animation-interpolation.md:146`, open question 1). Needs a one-off check of enum
  dimensions against the file size.
- **Asset licence/consent:** the sub-frames are Remake-made (AI-generated, DAIN) graphics from the installation, not
  new content, but they are not part of the base game; per CLAUDE.md "Never add content that needs new graphics ...
  without the owner's approval" the owner must approve, and ADR-0003 point 6 must change. `.rxa` is a Remake
  installation file, so importing it at build time follows ADR-0003 and commits nothing from Remake.
- **Render rules to copy:** sub-frame = `min(7, floor(8 * alpha))`; units use the delayed pose rules (1.2); trees and
  houses use the current tick plus alpha, house work needs "step = previous + 1" else no sub-frame, school clock
  excluded (`animation-interpolation.md:53-54,98-99`). Our sim keeps no house `WorkAnimStepPrev`; the render would
  have to derive "previous step" from the tick counter (it does: steps are tick-derived).
- Risks: memory and atlas size (up to ~10x more unit sprites), load time, build time (importer runs as a build step),
  mod/asset path drift, team-colour mask per sub-frame, per-sub-frame fallback. Determinism and save unaffected.
- Tests: importer parser test on a tiny synthetic RXA and `interp.dat` fixture (format rule), a table-index test for
  the sub-frame function (`floor(8*alpha)` bounds 0 and 7, slow animations `8*pace` blocks, fallback), a
  reader test that the `interp.dat` size equals the sum of section sizes.

## 4. Recommendation and slice cut

**Recommended: option (b) first, as "HD movements" (units, animals, flags, thoughts and wares on their pose, plus
projectiles), shipped as the real setting; defer (c) "HD animations" as a separate, owner-approved block.**
Deciding reason: (b) is mostly built, is cheap, carries no determinism or save risk, matches Remake's observable
"HD movements" and needs no asset or ADR change; (c) is an order of magnitude larger and needs an ADR and an owner
decision on look and size. Runner-up: (b) plus (c) as one block, which only makes sense if the owner wants the Remake
HD look complete; it can still be sliced as below, S4 to S7 after S1 to S3.

| Slice | Topic seam | Modules | Read/write lines (estimate) | Main green how |
|---|---|---|---|---|
| S1 | Setting "HD movements": `data::Settings` field (default false as Remake), enable the checkbox in `options_page.cpp` and `game_options_page.cpp` (wire hint 1518), hand the value to `GameSession` in place of `smoothUnits` (keep `--smooth-units` as an override that forces it on) | data, menu, game | 350 / 90 | Behaviour unchanged by default; settings round-trip test |
| S2 | Projectile smoothing: add per-tick step to `ProjectileSnapshot` (progress and travelled advance per tick), pass alpha to `addProjectiles`, draw `progress - (1 - alpha) * step`, skip when below 0; `unit_sprites.hpp/.cpp`, `projectile_sprites.cpp` | sim (snapshot only), game | 300 / 70 | Off at alpha 1 gives identical output to today; placement test |
| S3 | Edge fixes found by checking: `kNoInterpolate` on house exit, fog cull using the pose, scenario or draw-list test; visual check with F2 | sim, game | 200 / 40 | Small, independent |
| S4 | ADR amendment: ADR-0003 point 6, a design note (the Remake rules from section 1.2), owner decision on size and look | docs | 150 / 120 | docs only |
| S5 | Importer: read `.rxa` and `interp.dat` into pack tables (unit, tree, house, beast), translated names, no Remake ids; parser tests | tools/asset_import, data | 900 / 650 | Pack unchanged until the runtime reads it |
| S6 | Runtime: atlas loading of sub-frames (lazy, only when the option is on), table lookup, fallback, `floor(8 * alpha)` for units on the delayed pose | render, game | 700 / 450 | Off by default |
| S7 | House, tree, beast and thought sub-frames and the "HD animations" checkbox (disabled while movements is off, as Remake) | game, menu | 500 / 250 | Off by default |

S1 to S3: about 850 / 200 lines, three small agents, no new dependency. S4 to S7: about 2250 / 1470 lines on top, over
two or three agents (S5 and S6 each at the edge of a 150k budget with the fixed 40k for build and test; cut S5 into
reader and table translation if it measures above budget when mapped). All estimates, to be re-measured by the
mapping step before a slice heads the queue.

## 5. Open questions with recommendations

1. **Default on or off?** Remake: both off. Recommend off for HD animations; for HD movements recommend on only if the
   owner prefers modern feel, otherwise off like Remake (CLAUDE.md: Remake is the default when consistent).
2. **Scope now: movements only (S1 to S3) or with HD animations (S4 to S7)?** Recommend movements now; animations need
   the owner's look and size decision and an ADR amendment.
3. **Delayed pose rules (direction/action/step from the previous tick) or current?** Recommend current (as built):
   no one-tick delay of turns. Revisit when HD animations land, because the sub-frame needs a consistent step pair
   (S6 then needs the previous-state animStep, a snapshot read we already have in `previous`).
4. **Remove the `--smooth-units` flag?** Recommend keep it as a developer override of the setting.
5. **Camera smoothing:** not part of Remake's feature; out of scope.
6. **`.rxx` vs `.rxa` id boundary and enum sizes** (open questions 1 and 2 of the existing note): resolve in S5 with the
   reader; cannot be read without a binary reader.
7. **Pause behaviour:** ours freezes alpha; Remake appears to show the current tick. Visually a pause jump of up to one
   tick in Remake; recommend keep ours (no jump).
