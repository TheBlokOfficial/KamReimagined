# Backlog

Things noticed but not yet scheduled, grouped by area. An item lives either here or in [status.md](status.md), never both: it moves to status.md when it is planned and is deleted when it becomes obsolete. The list is reviewed at every phase close.

## Military

- **B-001** (2026-12-04) Woodcutters cutting point has no sim state or command yet.
  - Remake sets it by right click, also on the minimap.
  - Needs a command, save and hash, then the minimap right click from slice M6.
- **B-002** (2026-11-03) Known bug left open at phase 2 close, March stalls: troops wait behind their mates and stand still before moving off when going round a mountain.
  - Tests `march_column_pass` and `march_mountain_detour` (`knownBug`) pin the current behaviour.
- **B-003** (2026-11-03) Known bug left open at phase 2 close, archers keep shooting on retreat.
  - Campaign map 20, archers on a bridge about 8-10 tiles from enemy crossbowmen; after a march order to the rear some members stay and keep shooting (in a group of ~30 a few front-row archers shoot long after the rest left), while Remake stops every archer at once.
  - Research says a forced march ends the fight (AF:390) and a walking shooter looks for no targets (M9).
  - Likely causes: the idle scan or the 5-tick fight retry pulling the member back (enemy at 4-10.99), or the march order not replacing the shooting task.
  - Scenario `archer_retreat` does not reproduce it in open field.
  - Needs a "no new group projectiles" condition (`projectilesMin` must not grow after the order) and a bridge variant with returning fire requiring `inside` for all members by the deadline.
- **B-004** (2026-11-03) Known bug left open at phase 2 close, archers at a house in a crowd: with 6 archers the leader gets stuck 3 tiles from the house although the 4-10.99 band is free.
  - Test `archers_house_crowd` (`knownBug`).
- **B-005** (2026-11-03) Known bug left open at phase 2 close, archers boxed in with no tile in house range: the group never finishes the order.
  - Members retry the attack every 7 ticks.
  - Research says 20 ticks of standing end the task but not what restarts it (open question).
  - Test `archers_house_blocked`.
- **B-074** (2026-12-08) [Deviation #20](design/deviations.md#d20) (melee fighting a civilian switches to an arriving warrior) is rejected: the code already behaves as Remake, but the scenario [`warrior_civilian_switch`](../tests/data/scenarios/warrior_civilian_switch.json) still expects the switch under `knownBug`; rewrite it to pin Remake's behaviour.
- **B-075** (2026-12-08) Wolves and crabs are not stopped by crop fields in play: the sim never sets `TileSurroundings::cropField`, only mission import avoids fields.
  - See [steering of animals](architecture/movement/animals/steer.md).

## Look and UI

- **B-007** (2026-12-04) Minimap extras not in the ADR. [ADR-0032](decisions/0032-minimap.md)
  - Remake's alerts (fight pulses, a UI-side wall-clock wave), beacons (80 ticks, 5 per owner) and the own/ally/enemy colour mode.
  - Squad markers instead of unit dots wait for the owner's judgement of the simple minimap (#66).
- **B-008** (2026-12-03) Fog transition animation: the owner picks the explore and visible/grey variants late, after people have played.
  - First impression: instant.
  - Until then the F9-F11 panel (`src/game/src/fog_debug_animation.*`) stays, then it and the unused variants go.
- **B-009** (2026-11-03) Field fences. [fences.md](design/fences.md)
- **B-010** (2026-11-03) Animation smoothing, smoother movement frames. [proposal](research/kam-remake/animation-interpolation.md)
- **B-011** (2026-11-03) UI scale. [deviation #16](design/deviations.md)
- **B-012** (2026-11-22) Brightness option: research what the value does to the image and add render support; left out of the phase 4 options. [ADR-0024](decisions/0024-main-menu.md)
  - Remake: 0..20, default 1.
  - Open: gamma or multiplier, which layers.
- **B-063** (2026-12-07) Minimap keeps rendering live over screens that hide the game UI: the in-game settings and the end-of-game statistics screen show the minimap square; it disappears only on return to the main menu (map unloaded).
- **B-064** (2026-12-07) Camera bounds and minimap viewport are offset on most maps (repro: Barbarians).
  - The camera stops when the corner tile is near the screen centre, not at the screen edge.
  - The minimap's camera rectangle is shifted against Remake (owner's screenshots, session 164); likely one cause.
- **B-070** (2026-12-08) The breeder (hodowca) sprite in the world draws two sprites overlaid: its own animation texture and the axeman's texture. Owner report.
- **B-079** (2026-12-08) The game-time row on the in-game settings tab updates only when the tab is opened or refreshed, not live. Owner report.
- **B-078** (2026-12-08) On the fog-of-war border, units and crop-field borders draw over the fog instead of under it: only on tiles whose corners are not all darkened. Owner report.
- **B-072** (2026-12-08) The recruit's sprite inside the barracks does not render. Owner report.
- **B-073** (2026-12-08) The unit portrait in the unit info panel (civilian or troop) brightens too strongly on mouse hover; Remake's hover is probably milder (verify). Click moves the camera to the unit. Owner report.
- **B-017** (2026-11-03) Scroll lock while paused.
- **B-018** (2026-11-23) Menu list widgets lack some Remake behaviours.
  - Key repeat while Up/Down is held (`window.cpp` drops GLFW repeat).
  - Arrow-button hover and hold-to-repeat on the scrollbar.
  - The `$20FFFFFF` hover veil on list headers.
- **B-019** (2026-11-23) Map description as Remake's scrollable memo with colour markup for the Author and Version lines.
  - M7 shows a plain wrapped label that runs past the box when long.
- **B-020** (2026-11-23) Single Map page: minimap preview of the selected map and the win/lose goal icons are missing, the space stays empty for now.
  - Preview in Remake: at 4,332, 191x191, sepia, start-location markers that pick the location.
  - Goal icons come from the `.dat`; goals need phase 4 research.
- **B-021** (2026-11-23) Dropdown leftovers.
  - Keyboard navigation.
  - Scroll bar graphic for lists over 10 rows (wheel only today).
  - The empty-state caption (T300 "Location" on the location dropdown).
  - Color dropdown does not keep its index across maps.
- **B-023** (2026-12-04) Minimap roads in the owner's colour as Remake. [#66](design/deviations.md#d66)
  - Remake: `KM_MinimapGame.pas:105-115`; no fields or vineyards, a road tile with a unit takes the unit's colour.
  - The sim has no tile owner: needs a per-tile owner array set and cleared at ~8 road writes, saved and hashed with a save version bump, kept in fog memory.
  - One sim slice of ~130-170 lines with the minimap read folded in.
  - Retires "roads without an owner" in #66; session 151 drew roads warm grey cobble (`assets_src/ui/minimap.json`) as the cheap fix.

## Economy

- **B-077** (2026-12-08) School queue right-click fill: Remake fills all six slots (current plus five queued) when gold is in the school and five when it is not; ours always fills five. Verify in Remake. Owner report.
- **B-024** (2026-11-15) Marketplace look leftovers: the market draws body, site and largest ware stack but not its flags, fires or the two animated horses.
  - Draws via `assets_src/houses/market.json`; missing parts at `sprites-houses.md` ~:176, :202.
  - Horses have no stack sprite, so a market whose largest pile is horses shows no ware (Remake's choice unchecked).
  - From/To selection frames are 1-px outlines standing in for an original sprite not found.
  - Ware stack slot base (1723) is derived from research ids, not yet seen in game.
- **B-025** (2026-11-15) Market leftover after the last trade: any From left in In stays there and is not offered.
  - When the last trade completes on a ware's arrival; only the amount command moves In to Out.
  - Check against Remake (MK §1.5).
- **B-027** (2026-11-03) Passability relabel cost of tree growth.
  - A tree stage or felled tree that changes passability marks the tile dirty, and any dirty tile relabels walk connectivity over the whole map.
  - Measure on a 1024x1024 map with many trees before G3 adds fields to the same wheel.
- **B-028** (2026-11-04) Door step leftovers. [research](research/kam-remake/economy-house-go-in-out.md)
  - A worker leaving with the street tile and both side tiles taken waits inside; Remake also pushes an idle allied unit off the street tile (rule 8c).
  - The unit's slide towards the doorway during the step (house.dat entrance pixel offsets, row 3) is not drawn.
  - Both matter once several workers share a house front.
- **B-029** (2026-11-04) Woodcutter pose rules sit in code instead of data. [research](research/kam-remake/economy-woodcutter-render.md)
  - The walk hand per field action and the still frame 5 of the chop are in `house_work.cpp` and `snapshot.cpp` instead of `work_plans.json` (against the data rule; needs a loader change).
  - The swing resets its frame at the start while Remake seems to continue the walk's frame counter (unverified).
  - Fall frame counts of pine rows 9-13 not checked against `mapelem.dat`.
- **B-030** (2026-11-05) Workshop output shelves: weapon and armor smithies and workshops should show outputs on 5 shelf places; needed with those houses in G3. [sprites-houses.md](research/kam-remake/sprites-houses.md)
  - Today the house draws every output slot as one pile of `supplyOut[slot][min(n, 5)]`.
  - Rule only summarised.
- **B-031** (2026-11-05) House panel leftovers. [research](research/kam-remake/economy-house-panel-layout.md)
  - No closed triangle, no hungry-worker, under-construction or demolish states, no woodcutter page.
  - Town hall has no -/+ row for its max gold (stays at the data default).
  - The magnifier cursor ignores the build, road and delete cursor modes, for units and houses alike.
- **B-032** (2026-11-05) Carrier switching targets: after repeated walk failures a carrier with a ware can switch between two targets forever.
  - A 5-tick `Rethink` pause each time; not seen in game yet.
- **B-033** (2026-11-05) Wolves cross fields: in Remake wolves (and crabs on sand) cannot walk on corn and wine tiles.
  - Our sim leaves `TileSurroundings::cropField` unset.
  - The field registry (ADR-0018 §10) can now feed it, `walk_connect` needs the same input, and the passability update must follow field changes once fields are built in game (G2-12).
- **B-034** (2026-11-05) Lock checks that block every lock.
  - Step-aside candidates (`unit_interaction.cpp`) and tree planting (`tree_growth.cpp`) treat any lock as blocked, so they avoid Fenced, RoadWork and FieldWork tiles which Remake allows for stepping aside (review S9, S22).
  - `group_march.cpp` checks only `House`, so marching ignores sites.
  - Check once the locks have writers (G2-4, G2-7, G2-11, G2-12).
- **B-035** (2026-11-09) Builder hand-over leftovers. [economy-g2-construction.md](design/economy-g2-construction.md)
  - A road builder waiting in phase 4 resumes on the stone's hand-over tick, not at the end of its 30-tick wait loop (`build_road_work.json`: hand-over 131, resume 136); check against Remake.
  - The quirk of §10 item 17 (a serf arriving during road dig2 skips phase 4) has no scenario, since it needs a setup unit that starts carrying a ware.
- **B-036** (2026-11-10) G2 fix leftovers (session 77).
  - `besideIn` (logistics.cpp) accepts the 8 tiles around a builder, Remake's radius-1 route check (KM_Terrain.pas:4107-4152) accepts the builder's tile and 4 orthogonal neighbours.
  - Site digging starts Work1 once per tile while Remake restarts it on each 11-tick stay (shows only if the Work1 frame count does not divide 11).
  - Hover highlight (`drawHighlight`) is still a 1 px line loop.
  - The cursor's Block mark on unrevealed tiles waits for fog of war.
- **B-037** (2026-11-10) G2 fix leftovers (session 78): mission `ADD_WARE_TO_LAST` wares for non-store houses are skipped. [ADR-0020](decisions/0020-economy-g4.md)
  - Affects barracks arms, workshop inputs and outputs; `World::addStoreWares` takes stores only.
  - `UNIT_ADD_TO_LAST` is unhandled (barracks recruits and ware grid are in G4; mission stock for the barracks stays here).
- **B-038** (2026-11-12) Hand-over timing leftovers (session 88).
  - After handing a ware to a builder Remake holds the serf 5 ticks (`KM_UnitTaskDelivery.pas:525`), ours frees him at once (holding needs a locked stay that also blocks `assignCarrier`).
  - Scenarios cannot check what a unit carries or a site's ware count (sites from plans have no `id`).
  - No scenario covers the farmer's cut-to-sow retarget (needs a way to hold a unit inside or set a field's age at a tick).
  - `woodcutter_shared_tree` never reaches the lost-target path (C5) and checks only one trunk in total.
- **B-071** (2026-12-08) A worker without a home does not go to the inn when hungry, so it starves to death. Remake sends hungry units to the inn regardless of a home (verify). Owner report.

## Infrastructure

- **B-040** (2026-12-01) Phase 4 risk audit leftovers (session 139).
  - The pending-command view replays the queue in insertion order while `World::tick` stable-sorts by hand first, and computes `SetDeliveryMode` with the pre-tick `m_tick` (display only).
  - A match saved after it was decided does not reopen its results screen on load.
  - Step counts in `house_work.json`/`worker_steps.json` are unbounded and `beastNoises` house keys are not checked against `houses.json` (a bad value only silences a sound).
- **B-043** (2026-11-21) Three G1 cases wait for scenario vocabulary (session 115 note).
  - FindHome retried every 20 ticks.
  - The stand phases at a delivery.
  - A serf staying on the road.
- **B-044** (2026-11-10) Scenarios #11 and #13-#20 from the scenario list; #1-#10 and #12 exist. [scenario-tests.md](design/scenario-tests.md#lista-scenariuszy)
- **B-051** (2026-11-21) A state name for a unit (task, its phase, action) for debugging and an optional overlay.
  - Today reading what a unit does needs `action`, `task`, `insideHouse`, `home` and, for warriors, the `Group`.
- **B-052** (2026-11-21) Hard-coded keys `"serf"`, `"builder"`, `"timber"`, `"stone"` in `sim/src/world.cpp` break the data rule and fail silently on a rename; give them roles in the data files.
  - About :98 and :135.
- **B-069** (2026-12-08) Rule constants kept in code (`kMaxWareOut`, dig/hit/field ticks, slope limits, assignment cost weights, beast age) move to data files when the code is touched (game data lives in data files).
- **B-053** (2026-11-21) `scenario_palette` still lives in `data`, against ADR-0022. [ADR-0022](decisions/0022-content-module.md)
- **B-056** (2026-11-15) Food for warriors at pickup: Remake lets a serf heading for a house switch to an open warrior food demand when it picks the ware up; we retarget a food ware to another warrior only when its warrior target is gone (G4 slice 27b).
  - Remake: `KM_HandLogistics.pas:1656-1690`.
  - Drawing the `FoodPreference` key in `findBetterTarget` in the same tick as the pairing pass may trip the debug duplicate-key guard, so it needs a small design first.
- **B-058** (2026-12-04) Fog test gap: no scenario pins that a house plan on grey ground follows remembered heights (S10).
  - Scenario vocabulary cannot change terrain heights without a plan check, so it needs a key that sets heights at a tick (or houses placed as construction sites) first.
- **B-059** (2026-12-06) The in-game load list never gets keyboard focus, so since B-022c its selected row is always the grey inactive style; Remake probably focuses it (white style).
  - Fix: `setKeyList` in `LoadSidebar::open`; check first that arrow keys in the list do not clash with camera scrolling.
  - Same gap on the campaigns page: pressing the B-022b memo should take `m_keyList` off the campaign list, so its selection turns grey as in Remake.
- **B-060** (2026-12-06) The index table of `deviations.md` lacks entries #62–64.
- **B-066** (2026-12-07) Phase 8: peers receive the host's start snapshot instead of building the world locally (owner's decision, AU audit). Today the start world depends on the local hand (`--hand` clears that hand's AI setup, which changes the hashed controller type and fog), so local assembly would desync at tick 0 (`content/match_assembly.cpp`); the snapshot also removes the mission-events lookup by on-disk path (`original_map.cpp`) and the gaps in the rules fingerprint (`save_file.cpp`, inputs added since phase 4 that feed the sim).
- **B-068** (2026-12-07) Fog test gaps left by the AU audit, all partly covered: a house-source mid-match save (only via the `seen_house` scenario), a reject of seen-house rows in Classic fog (the seen-tile-in-Classic reject checks the same thing), and a scenario-level check that an event fires after a load (only the long mission run checks it).
  - Scenario vocabulary `saveAt`/reload would turn the C++ fog-memory cases in `tests/content/fog_hunger_save_test.cpp` into scenario files; the generic runner already saves mid-run.
- **B-067** (2026-12-07) Agent builds dominate session time: every worktree builds from scratch and `check.ps1` serialises them. Owner approved ccache (a new tool) on 2026-12-07.
  - First measure one agent run: cold build, quick suite and queue wait. Then add ccache to the build (MinGW, `base_dir` so worktree paths share hits) and measure again.
- **B-062** (2026-12-06) Chunked GPU upload at startup (was slice B-057b): the terrain, world-sprite and UI uploads still block the loading page for about 0.5 s in a debug build. [mapping](recon/b057-loading-recon/mapping.md)
- **B-076** (2026-12-08) No test ties `rulesInputs` (the rules fingerprint's file list) to what `loadSimData` actually reads, so a new data file can feed the rules without entering the fingerprint. [save file](architecture/content/save-file.md)

## Campaigns and events

- **B-065** (2026-12-07) Paused classic-AI and mission-event slices, back in phase 12 (ADR-0034); full rows with sizes in `status.md` at commit `524f6dc5`.
  - S4c-2 barracks equipping controller, brief in [S4c-handover.md](recon/ai-recon/S4c-handover.md).
  - E7a `randomCondition` (WIP on `feat/events-e7a-random-condition`, unbuilt), E7b importer P3. [e7-map](recon/mission-events-recon/e7-map.md)
  - E6a fog actions in `sim`, E6c1 keys, E6c2 content, E6b importer P4/P5. [e6-map](recon/mission-events-recon/e6-map.md)
  - E8 `unitBlock`, `setWareDistribution`, `setHouseAccept`; E4s TSK03 spawn.
