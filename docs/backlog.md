# Backlog

Things noticed but not yet scheduled. An item lives either here or in the [roadmap](roadmap.md): when it is planned,
it moves to the roadmap and leaves this file.

## Military

- Woodcutters cutting point (Remake sets it by right click, also on the minimap): no sim state or command yet; needs a
  command, save and hash, then the minimap right click from slice M6.

Known bugs left open when phase 2 closed ([session 54 report](archive/sessions/2026-10/2026-10-30-astar-shape-ranged-facing.md),
"Otwarte"). Tests marked `knownBug` pin the current wrong behaviour.

**March stalls.** Troops wait behind their mates, and stand still before moving off when going round a mountain.
Tests `march_column_pass` and `march_mountain_detour` (`knownBug`).

**Archers keep shooting on retreat.** Campaign map 20: archers on a bridge over a river exchange fire with enemy
crossbowmen about 8–10 tiles away. After a march order to the rear most of them turn back, but some members stay on
the bridge and keep shooting. With a whole group of about 30 archers, rear rows that were out of range leave at once,
most shooters leave with a delay, and a few front-row archers keep shooting long after the rest have gone. In Remake
every archer stops shooting right after the order, turns and walks, even when blocked or waiting for a mate.

Research says a forced march ends a shooter's fight (AF:390) and a walking shooter does not look for targets (M9);
a one-shot delay does not explain the symptom. Most likely causes: the member is pulled back into the fight (the idle
scan, or the fight retry every 5 ticks with an enemy in the 4–10.99 range), or the march order does not replace the
shooting task for some members.

The `archer_retreat` scenario does not reproduce it in open field. Expected: from the tick the order takes effect no
member shoots (`projectilesMin` does not grow; needs a "no new group projectiles" condition). A variant with the bridge
and enemy shooters returning fire should require `inside` for all members by the deadline. `followTarget` after the
target's death works (`archers_stationary_target`).

**Archers at a house in a crowd.** With 6 archers the leader gets stuck 3 tiles from the house although the 4–10.99
band is free. Test `archers_house_crowd` (`knownBug`).

**Archers boxed in with no tile in house range.** The group never finishes the order: members retry the attack every
7 ticks. Research says 20 ticks of standing and the task ends, but does not establish what restarts the task; open
question. Test `archers_house_blocked`.

**Warrior switching from a civilian to a warrior target.** Accepted as [deviation #20](design/deviations.md), not
implemented. Test `warrior_civilian_switch` (`knownBug`).

## Look and UI

**Minimap extras.** Remake's alerts (fight pulses, a UI-side wall-clock wave), beacons (80 ticks, 5 per owner) and the
own/ally/enemy colour mode are not in [ADR-0032](decisions/0032-minimap.md); details in the
[research](research/kam-remake/minimap.md). Squad markers instead of unit dots wait for the owner's judgement of the
simple minimap (#66).

**Fog transition animation choice.** The owner picks the explore and visible↔grey variants late in development, after
people have played; first impression: instant. Until then the F9-F11 panel (`src/game/src/fog_debug_animation.*`)
stays, then it and the unused variants go.

- Field fences: [fences.md](design/fences.md).
- Animation smoothing, smoother movement frames: [proposal](research/kam-remake/animation-interpolation.md).
- UI scale: [deviation #16](design/deviations.md).
- Brightness option (Remake: 0..20, default 1): research what the value does to the image (gamma or multiplier, which
  layers) and add render support. Left out of the phase 4 options ([ADR-0024](decisions/0024-main-menu.md)).
- UI odds and ends: the "Otwarte" items of the [session 26 report](archive/sessions/2026-10/2026-10-23-ui-u6b.md).
- AltGr in keyboard shortcuts.
- Ware icons 351–378.
- Bar width in the camera view.
- Scroll lock while paused.
- Menu list widgets: key repeat while Up/Down is held (`window.cpp` drops GLFW repeat), arrow-button hover and
  hold-to-repeat on the scrollbar, the `$20FFFFFF` hover veil on list headers.
- Map description as Remake's scrollable memo with colour markup for the Author and Version lines; M7 shows a plain
  wrapped label that runs past the box when long ([m7-map.md](design/main-menu-recon/m7-map.md), decision 3).
- Single Map page: minimap preview of the selected map (Remake at 4,332, 191x191, sepia, start-location markers that
  pick the location) and the win/lose goal icons from the `.dat` (goals need the phase 4 research); the space stays
  empty for now ([m8-map.md](design/main-menu-recon/m8-map.md)).
- Dropdown: keyboard navigation, scroll bar graphic for lists over 10 rows (wheel only today), the empty-state caption
  (T300 "Location" on the location dropdown); Color dropdown does not keep its index across maps.
- Campaign leftovers (session 152): campaign id in the save header (a mid-mission save loaded later loses the campaign
  context, so a win does not unlock); campaign description as a scrollable memo (a wrapped label inside the bevel
  today); the column list's unfocused selection style ($66666666); results header `RESULTS_X_PADDING` unchecked;
  briefing mp3 plays on the music channel and menu music resumes on the next track.
- Minimap roads in the owner's colour, as Remake (`KM_MinimapGame.pas:105-115`; Remake shows no fields or vineyards
  and colours a road tile with a unit on it by that unit). The sim has no tile owner: it needs a per-tile owner array,
  set and cleared at ~8 road writes, saved and hashed with a save version bump, and kept in fog memory. One sim slice
  of ~130-170 lines with the minimap read folded in. It retires "roads without an owner" in
  [#66](design/deviations.md#d66). Session 151 drew roads warm grey cobble (`assets_src/ui/minimap.json`) as the cheap
  fix.

## Economy

**Marketplace look leftovers.** The market draws its body, site and largest ware stack (data in
`assets_src/houses/market.json`), but not its flags, fires or the two animated horses (`sprites-houses.md` around
:176 and :202). Horses have no stack sprite, so a market whose largest pile is horses shows no ware; Remake's choice
there is unchecked. The From and To selection frames on the market page are 1-px coloured outlines standing in for an
original sprite that was not found. The ware stack slot base (1723) is derived from research ids, not yet seen in game.

**Market leftover after the last trade.** When the last trade completes on a ware's arrival, any From left in In stays
there and is not offered; only the amount command moves In to Out. Check against Remake (MK §1.5).

**Saving in the same tick as a house destruction.** A save made right after `destroyHouse` within the same tick (before
the sweep) fails to load (found while writing the 14a recount test, not investigated). Real saves are taken between
ticks, so it may only affect tests.

**Passability relabel cost of tree growth.** A tree stage or a felled tree that changes passability marks the tile
dirty, and any dirty tile relabels walk connectivity over the whole map; growing trees spread such changes over the
map. Measure on a 1024×1024 map with many trees before G3 adds fields to the same wheel.

**Door step leftovers.** A worker leaving with the street tile and both side tiles taken waits inside; Remake also
pushes an idle allied unit off the street tile (rule 8c in
[economy-house-go-in-out.md](research/kam-remake/economy-house-go-in-out.md)). The unit's slide towards the doorway
during the step (house.dat entrance pixel offsets, row 3) is not drawn. Both matter once several workers share a
house front.

**Woodcutter pose rules in code.** The walk hand per field action (Remake's walk style to and from the work) and the
still frame 5 of the chop sit in `house_work.cpp` and `snapshot.cpp` instead of `work_plans.json`, against the
CLAUDE.md data rule; moving them needs a loader change. The swing still resets its frame at the start, while Remake
seems to continue the walk's frame counter (unverified inference in
[economy-woodcutter-render.md](research/kam-remake/economy-woodcutter-render.md)). Fall frame counts of the pine
rows 9–13 are not checked against `mapelem.dat`.

**Workshop output shelves.** The house draws every output slot as one pile of `supplyOut[slot][min(n, 5)]`. The
weapon and armor smithies and workshops show their outputs on 5 shelf places instead
([sprites-houses.md](research/kam-remake/sprites-houses.md) §4, rule summarised only). Needed with those houses in G3.

**House panel leftovers.** The panel has no closed triangle, no hungry-worker, under-construction or demolish states
and no woodcutter page ([economy-house-panel-layout.md](research/kam-remake/economy-house-panel-layout.md)). The town
hall has no −/+ row for its max gold, which stays at the data default
([economy-g5-townhall-gold.md](research/kam-remake/economy-g5-townhall-gold.md)). The magnifier cursor ignores the
build, road and delete cursor modes, for units and houses alike.

**Carrier switching targets.** After repeated walk failures a carrier with a ware can switch between two targets
forever, with a 5-tick `Rethink` pause each time. Not seen in game yet.

**Wolves cross fields.** In Remake wolves (and crabs on sand) cannot walk on corn and wine tiles. Our sim leaves
`TileSurroundings::cropField` unset, so they can. The field registry (ADR-0018 §10) can now feed it; `walk_connect`
needs the same input, and the passability update must follow field changes once fields are built in game (G2-12).

**Lock checks that block every lock.** Step-aside candidates (`unit_interaction.cpp`) and tree planting
(`tree_growth.cpp`) treat any lock as blocked, so they also avoid Fenced, RoadWork and FieldWork tiles, which Remake
allows for stepping aside (review S9, S22). `group_march.cpp` checks only `House`, so marching ignores sites. Check
these once the locks have writers (G2-4, G2-7, G2-11, G2-12).

**Builder hand-over leftovers.** A road builder waiting in phase 4 resumes on the stone's hand-over tick, not at the
end of its 30-tick wait loop (`build_road_work.json`: hand-over 131, resume 136); check against Remake in the review
session. The quirk of §10 item 17 in [economy-g2-construction.md](design/economy-g2-construction.md) (a serf arriving
during road dig2 skips phase 4) has no scenario: no layout gets a serf there in time, so it needs a setup unit that
starts carrying a ware.

**G2 fix leftovers (session 77).** `besideIn` (logistics.cpp) accepts the 8 tiles around a builder. Remake's
radius-1 route check (KM_Terrain.pas:4107-4152) accepts the builder's own tile and its 4 orthogonal neighbours, so
the shapes differ on diagonals. Site digging starts Work1 once per tile, while Remake restarts it on each 11-tick
stay; this shows only if the Work1 frame count does not divide 11. The hover highlight (`drawHighlight`) is still a
1 px line loop. The cursor's Block mark on unrevealed tiles waits for fog of war.

**G2 fix leftovers (session 78).** Mission `ADD_WARE_TO_LAST` wares for non-store houses (barracks arms, workshop
inputs and outputs) are skipped: the sim has no entry point for them (`World::addStoreWares` takes stores only), and
`UNIT_ADD_TO_LAST` is unhandled (barracks recruits and the barracks ware grid are in G4,
[ADR-0020](decisions/0020-economy-g4.md); mission stock for the barracks stays here).

**Hand-over timing leftovers (session 88).** After handing a ware to a builder Remake holds the serf 5 ticks
(`KM_UnitTaskDelivery.pas:525`, M5 in [ware-transfers.md](archive/recon/handoff-timing-recon/ware-transfers.md)); ours frees
him at once, and holding him needs a locked stay that also blocks `assignCarrier`. Scenarios cannot yet check what a
unit carries or a construction site's ware count (sites from plans have no `id`), so hand-over ticks are pinned only
indirectly. No scenario covers the farmer's cut→sow retarget: the second farmer abandons his walk while the first one
works the tile, so it needs a way to hold a unit inside or set a field's age at a chosen tick. `woodcutter_shared_tree`
never reaches the lost-target path (C5) its description claims and only checks one trunk in total.

**Troop hunger message.** Remake shows text 180 ("This troop is really hungry...") as a group message at the group's
position: checked every 10 ticks per group, first at once, then every 2400 ticks while a member is below 360 without a
food request, the timer reset when none is ([economy-g4-warrior-food.md](research/kam-remake/economy-g4-warrior-food.md)
§1). Needs a message list; until then the Eat bubble is the only signal ([G4 note](design/economy-g4-people.md) F8).

## Infrastructure and cleanup

- Phase 4 risk audit leftovers (session 139, [reports](design/reviews/)): the pending-command view replays the queue
  in insertion order while `World::tick` stable-sorts by hand first, and computes `SetDeliveryMode` with the pre-tick
  `m_tick` (display only); a match saved after it was decided does not reopen its results screen on load; step counts
  in `house_work.json`/`worker_steps.json` are unbounded and `beastNoises` house keys are not checked against
  `houses.json` (a bad value only silences a sound).
- Audio: the mono pan compensation (×2 for miniaudio's −6 dB centre) is applied after the final clamp, so a sound far
  to one side can reach ~1.8 in the near channel; a power-preserving pan would be cleaner. Message log open/close
  sounds (Remake 31/32) wait for the message log.

- Small army leftovers from session 123: the `assignGroupSlots` return value is unused; the scenario order `link`
  names its target as an object while `attackUnit` uses a bare string. The join mode click path in `GameInput` has no
  test, because no test drives a headless `GameInput` click.

- Three G1 cases wait for scenario vocabulary: FindHome retried every 20 ticks, the stand phases at a delivery, a serf
  staying on the road ([session 115 note](archive/sessions/2026-11/2026-11-20-risk-audit-3.md)).
- Scenarios #11 and #13–#20 from the [scenario list](design/scenario-tests.md#lista-scenariuszy); #1–#10 and #12
  exist ([ADR-0017](decisions/0017-scenario-expectations.md)).
- Importer and `assets_src/`: full scope, hierarchical hash, `GenerateAddnData`.
- Unify the markers and reference lines in [research/kam-remake](research/kam-remake/README.md).
- Items deferred in the Consequences of ADRs [0007](decisions/0007-houses.md), [0008](decisions/0008-units.md),
  [0009](decisions/0009-movement.md) and [0011](decisions/0011-combat.md); the overlay bit in `TerrainDirtyMask`.
- References to [ADR-0012](decisions/0012-alternative-movement-mode.md)
  ([session 52 report](archive/sessions/2026-10/2026-10-29-std2-only-projectiles.md)) and merged branches.
- Agent context cost, recommendations 2–4 of [context-cost.md](research/agent-workflow/context-cost.md): `sim`
  subsystem interface cards, splitting the `World` aggregate, a cheaper agent start. Deferred because the gain is
  uncertain and a stale card or a large refactor can cost more than it saves. Reconsider after re-measuring with
  `tools/agent_usage/` once the brief rules have run a few sessions, or when `world.hpp`/`world.cpp` grows further.
  The engine-layer assessment (session 80) ranks the `World` split as the largest structural gain for slice cost.
  The cleanup program closed without it (session 121, variant A): state owned by systems, starting with a
  `LogisticsState` boundary, and role structs in `House` (dropped ADR-0023 slice 7) wait until work on a system needs
  them ([assessment-sim.md](archive/recon/code-quality-recon/assessment-sim.md), proposals B and C).
- `stepChoice` helper for the school and barracks chooser clicks in `game_input.cpp` (about −14 lines); do it when
  that code is next touched.
- A state name for a unit (task, its phase, action) for debugging and an optional overlay. Today reading what a unit
  does needs `action`, `task`, `insideHouse`, `home` and, for warriors, the `Group`.
- Hard-coded keys `"serf"`, `"builder"`, `"timber"`, `"stone"` in `sim/src/world.cpp` (about :98 and :135) break the
  data rule and fail silently on a rename; give them roles in the data files.
- `scenario_palette` still lives in `data`, against [ADR-0022](decisions/0022-content-module.md).
- App state machine and screen stack, with keyboard focus and text input. Today `runApplication` starts the session
  directly and no screen states exist. Take up before the first phase 5 screen (main menu, save from the UI) or the
  first text input field, whichever comes first.
- UI layouts in data files instead of `constexpr` pixel boxes. Gain is moderate, since KaM layouts are fixed-pixel.
  Decide when the phase 5 menus are designed.
- Food for warriors at pickup: Remake lets a serf heading for a house switch to an open warrior food demand when it
  picks the ware up (`KM_HandLogistics.pas:1656-1690`). We retarget a food ware to another warrior only when its
  warrior target is gone (G4 slice 27b). Drawing the `FoodPreference` key in `findBetterTarget` in the same tick as the
  pairing pass may trip the debug duplicate-key guard, so it needs a small design first.
- Startup loading frame instead of Remake's loading splash (`TFormLoading`: version, credits, status line, progress
  bar), accepted by the owner in session 138. Today `runApplication` (`src/game/src/application.cpp`) parses all
  assets before the window exists, then uploads to the GPU without pumping events, so the window can show as not
  responding. Plan: create the window first, draw a loading frame (title, version, status line, progress bar from
  existing UI elements), parse files on a worker thread, upload to the GPU in steps with event pumping between them.
  Needs a deviations.md entry first.
- Fog test gap: no scenario pins that a house plan on grey ground follows remembered heights (S10). Scenario
  vocabulary cannot change terrain heights without a plan check; needs a key that sets heights at a tick (or houses
  placed as construction sites) first.
