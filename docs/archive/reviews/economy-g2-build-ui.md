# Design review: economy G2, build UI and render

Subject: [economy-g2-build-ui.md](../../design/economy-g2-build-ui.md) (uncommitted, 2026-11-05). Criteria: contract, Notes, Design
review. Sources: gui-build-menu (BM), construction-render (CR), sprites-houses lines 40-115 (SH), g2-code-map "UI, render,
game", sibling note [economy-g2-construction.md](../../design/economy-g2-construction.md) (sim note), CLAUDE.md. Remake code not
read. Spot-checks in our code: `sprite_renderer.cpp` (mask use), `panel_layout.hpp`.

Result: **38 keep, 1 replace, 7 open (12 elements).** Elements B1-B10, M1-M14, W1-W10, C1-C11, H1-H5, plus section 6.

## 1. Verdicts

| Element | Class | Verdict | Reason / proposal |
|---|---|---|---|
| B1, B2, B4-B7, B9, B10 | Obs./Int. | keep | Match BM §1 (positions, sprites 335/337/336/340, 41, grid formula, 28 entries, order). B6: siege workshop is correctly absent from the 28-list, so the list file needs its own order and no siege entry |
| B3 cost line | Obs. | keep + correction | "(20x20 each)" reads as the icons. BM: icons 353/352 are 32x32, the 20x20 boxes are the number labels (outline font, left aligned). Fix the wording |
| B8 hints | Obs. | **open** | Texts 130/132/134/128/313/107 match BM. The hotkey suffix format ("name `\|` key"?) is not in BM (G:194-197 only cited). Question: what exact string is built, and where does the key name come from once rebinding exists? Read from `gui-texts.md` or the hint code before the ADR |
| M1, M2, M3, M5, M7, M10, M12, M13 | Obs./Int. | keep | Match BM §2/§3. M5: BM also keeps house mode when placing the first storehouse; drop it knowingly (no such start in G2) and say so. M10 is supported by PL §2 "Deleting" (sim P14), not only by the unverified BM line; cite it. M13: name the source (sim events `PlanPlaced`/`PlanRejected`/`PlanRemoved`, X2, filtered to the local hand) so the UI does not guess |
| M4 leave | Obs. | **open** | Esc/right click/Back match BM, but the note has no Back button element (position, sprite, text) and does not say which page shows afterwards. Question: take the Back button geometry and the page shown after leaving from `gui-gameplay-layout.md`, add as B11. Also BM: all build input is ignored when the Build main button is disabled (tactic maps, cinematic); say whether G2 has that state |
| M6 drag, point (1) | Int. (rules Obs.) | keep | See 2.1 |
| M8 house click | Obs. | keep + open anchor | See 2.4 |
| M9 erase | Obs. | keep | Order house, house plan, field plan, nothing matches BM §3 and sim P14. Needs the read queries of 2.5 |
| M11 fog | Obs. | **open** | See 2.2 |
| M14 replay/spectator | Obs. | keep | Reclassify Observable (the player cannot test-build); Remake allows a test build that discards commands, ignoring modes is a simplification of equal effect |
| W1, W2 | Obs. | keep | Sprites and colours match CR §1. Fog part: see M11. W2 needs the field-plan queries of 2.5 |
| W3, W4, W5 | Obs. | **open** | Look matches CR §2 (105/117, tablet `guiIcon - 50` at -0.25/-0.55, quads 105/107/108). The internal data path is undecided: how plans reach the renderer. Proposal: a per-frame draw list built by `game` from the plan index (P3) culled to the viewport, edge lists derived from the 4x4 footprint, no new texture and no per-tile scan of the map. Say it in the ADR (1024x1024 maps, thousands of field plans) |
| W6 | Obs. | keep + gap | Add: replay/spectator draws plans of all hands or the followed hand (CR §2), not the local hand |
| W7 | Obs. | keep | Matches CR §2 and sim S2. Render must read the tile lock (Fenced/Digged) from the sim, viewport only |
| W8, W9 | Obs. | **open** | Both inferred (CR §4 open). Question for the owner at the first in-game look, not a blocker: W8 fence vanishing at the first stone hit is consistent with sim S2; W9 mission fields drawing fences needs the `mission_terrain.cpp`/`tile_overlays.cpp` check already named in section 7. Leave both as flagged defaults |
| W10 | Int. | keep | Order matches CR §2 |
| C1, C2, C3, C5-C9 | Obs. | keep | Formulas match CR §3 and sim S14/S15. Add: snow variant is drawn only fully built (CR §3); shadows during construction are not covered by any briefed research (see Attention). Sim S2 gives `progress > woodCost*50` for the fence end while C2 flips to (1, stoneStep) at `progress == woodCost*50`: consistent, but pin both |
| C4 reveal, point (3) | Int. (look Obs.) | **open** | See 2.3 |
| C10 | Int. | keep | Fine; `addHouses` already has the fog filter |
| C11 builder animations | Obs. (not Int.) | **open** | The animation is visible, so classify Observable. The sim note leaves facing and Work1/Work2 frames open (RF Open, sim note §11 item 7). Question: which `units.dat` records and frame ranges give dig (4 x 11) and hammer (5 start + 6 hit), and does the sim publish the action and facing in the unit draw data? Needed before the implementer slice |
| H1-H5 | Obs. | keep | Positions and ids match BM §4. Missing for the implementer: delivered-count labels at 60,210 and 120,210; label 143 is wrapped, grey font, centred, 180 wide (BM). H2 and C6 both read sim `buildSupply` and `progress`; S14 (ware taken at the first hit of a band) matches the `ceil(progress/50)` term, pin it with a pure-function test |
| Section 6 tests | Int. | **replace** | "Mask array present and non-trivial" does not detect the real risk. Replace with: for the wood and stone body sprite (`Pic + 1`) of all 29 houses, the number of distinct non-zero mask values is at most `Steps` (`WoodPicSteps`/`StonePicSteps`), and every value equals `255 - round(v / Steps * 255)` for an integer v. This fails if team-colour values share the array (SH:146) and costs no pixel test. Add pure-function tests for C2 and H2 with CR/BM numbers, and one consistency test in the sim note: for a grid of positions the marker query is all-OK exactly when `PlaceHousePlan` is accepted |

## 2. Specific points

**2.1 Sent-tile set instead of fake plans (keep).** Explicit `AddFieldPlan`/`RemoveFieldPlan` are idempotent (a second
add or remove is dropped), so the set only saves redundant commands in the replay and later in the lockstep stream.
It is equivalent to Remake's last-tile check plus its fake-plan guard, with one invisible difference: a tile rejected
once is not retried when the cursor returns. No fake plan means the plan shows after the command executes (one tick,
more with lockstep delay); M7 records this as the multiplayer hook, which is the right place. Two additions: clear the
set also on mode reset (Esc, right click, Back, focus loss), not only on mouse up; and note that a double click inside
one tick sends two adds (the second is dropped) where Remake's toggle would remove, an unobservable edge.

**2.2 Fog and the one-rule claim (open, M11).** The sim note P13 and "Revealed-tile rule" make revelation a later hook
and "simply true", while this note puts fog marks into the query (W1) and does the fog test in the UI (M11). Two rules
then exist for one placement. Question: where does revelation live (sim state is the only deterministic home in
lockstep)? Recommendation: add a `revealed(hand, tile)` hook to the sim check now (constant true), have the marker query
return the fog mark from it, and keep M11 for the tile modes as the same predicate, so phase 4 changes one place.

**2.3 Reveal by `teamMask` (open, C4).** Keep the mechanism: the byte array is the build mask (SH:142, CR §4) and the
condition `mask/255 > 1 - step` equals Remake's alpha test. Findings:
- The renderer's existing path samples the same R8 array as team colour only when the instance has `vTeam > 0`
  (`sprite_renderer.cpp:73-79`), so house bodies drawn with team 0 are safe today. The name `teamMask` (`rxx_file.hpp:61-63`)
  is misleading for bodies; rename to `mask` with a comment (both meanings) or add a `buildMask` accessor.
- "Pixels revealed by stone hide the wood" needs no cross-sprite lookup: draw wood body, then stone body over it, both
  opaque where revealed. The stencil of Remake is only needed for semi-transparent edge pixels, an invisible difference.
  State this in C4 so the implementer does not build a two-texture shader.
- Bodies with id > 400 may carry team-colour values (SH:146): the effect would be pixels of such a body appearing at
  random moments during construction, not a crash. Concrete question: which of the 29 houses have `woodPic + 1` or
  `stonePic + 1` above 400? The distinct-value test of section 6 answers it in one run. If any fails, the visible
  fallback is a proposal (below), not a silent substitution.
- `step = 1` hides pixels with mask 0 (outside the steps sprite) until Done, as in Remake; fine, the final switch to the
  normal drawing covers them.

**2.4 Anchor convention (open, W1/W4/M8).** CR §1 gives footprint cells as `(loc.X+K-3-EntranceOffsetX, loc.Y+I-4)`,
the sim note S5 as `(X+K-3, Y+I-4)` with "the anchor convention of `House`" (P1), and W4 adds the entrance offset again
for the tablet. Question: does `PlaceHousePlan{x,y}` carry the cursor tile or the entrance-based `loc`, and who subtracts
`EntranceOffsetX`? Fix one conversion in one place (sim anchor, UI passes the cursor tile) and state it in both notes;
otherwise the cursor markers and the plan footprint can differ by the offset.

**2.5 Sim queries and command names (consistency with the sim note).** Names and payloads match X1: `PlaceHousePlan`,
`RemoveHousePlan{x,y}`, `AddFieldPlan{kind,x,y}`, `RemoveFieldPlan{x,y}`, `DemolishHouse{house id}`, `SetRepair{house
id, on}`; explicit add/remove agrees with M6, H3 sends `on`, not a toggle. Gaps:
- P13 covers house markers only. M6 (is there our plan of the same type here, can this tile take a plan), W2, M9 (which
  object is on the tile) also need read access: `fieldPlanCheck(hand, kind, tile)`, `planAt(hand, tile)` (house plan
  covering the tile / field plan kind / none) and `houseAt(tile)` (exists, linear scan, S3 flags an index). Add these to
  the sim note as the same functions the commands validate with.
- The query does not know the unlock rule (K2). With Shift the mode survives a later `ctBlockHouse`: all cells show OK and
  the command is dropped (`PlanRejected`). Either fold K2 into the query (all cells block) or have B7's per-frame check
  also reset the mode. Minor.
- `DemolishHouse` on a Fenced site: R3 refers to S21, which leaves nothing, but S11 (builder freed, entrance road,
  Dig3 overlay) is the rule for a site with a digging builder. Sim note should say which applies (sim note, not this one).
- Module boundary: the query returns semantic kinds (outline, entrance, block, block-entrance, block-mine) and sprite ids
  stay in `game`/`render`; this respects the rule that the sim knows nothing of UI. Keep.

## 3. Proposals for deviations.md (not edited), ranked

1. Fallback reveal for bodies whose mask is contaminated by team colour (only if 2.3 finds any): derive the build order
   from sprite rows, bottom first. Visible, low cost, risk of a different look. Decide after the test.
2. Erase of finished roads and fields (M10). Remake offers none; a player who mis-paints a road cannot undo it. Medium
   cost (sim removal, `killByRoad`-style side effects), needs an owner decision.

## 4. Missing for the implementer

Panel origin and size (BM: (9,44), 180 x 332; `kPanelWidth` in `panel_layout.hpp:15` is 224, so state which one
the page uses); Back button geometry (M4); hotkey suffix format (B8); delivered-count label positions (H1); fonts and
colours of the wire quad are in CR; path and format of the house-order data file (B6); builder animation records (C11).

## Attention

Shadows (`Houses_a.rxx`) of a site are not covered by the briefed research; ask `house-render.md` whether a shadow is
drawn during construction before C3 is final.
