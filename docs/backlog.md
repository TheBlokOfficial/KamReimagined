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

- **B-084** (2026-12-10) Group movement slices deferred by the owner (work moves to phase 7 onward). Map: [mv2-map.md](recon/group-movement-recon/mv2-map.md).
  - MV2b2 (Sim, opus, 640/290): a group order starts by row from the front, one tick per row, not random ([ADR-0040](decisions/0040-group-movement-slot-claim-and-lanes.md) pt 2, owner 10.12). The row comes from the position at the order, the march direction rounded to 8 directions, one formation row is one start row (owner 10.12; add to ADR-0040 pt 2). The start peak is counted per row: the delay is saved (renamed `stormDelay`, save layout unchanged), with a save scenario at order tick +1, +2 and during the march; a unit already walking changes target at once.
  - MV2b3 (Sim, opus, 595/165): tie-breaker for all units with `RngDomain::UnitRoute`, a measurement, tighter ceilings of the squad_* scenarios, drop `knownBug`. Re-measure after A4 (B-085) if A4 happens: it was planned together with the withdrawn lanes.
  - M1b4 (Content): flat-terrain scenarios, squads 3x5, 5x5 and a few other sizes, infantry march and charge straight and diagonal; expected: everyone arrives, all stand evenly on their formation slots, no stops. Missing vocabulary first (step count, "each on its slot", charge order; gaps in the [charge diagnosis](recon/group-movement-recon/ch1-charge-start.md)); the charge part after ST1.
  - ST1 (Sim, opus, 560/345; split ST1a/ST1b): charge without the jam in the current unit model (ADR-0040 pt 5, deviation #81), deferred by the owner on 2026-12-10. Map with spec rows, split and owner questions Q1-Q5 (unanswered): [st1-map.md](recon/group-movement-recon/st1-map.md).
  - Related known bug: B-002.
- **B-085** (2026-12-10) Actor model A1-A4 deferred by the owner. [comparison](recon/unit-actor-recon/actor-model-comparison.md)
  - A1 (Sim): action set per unit kind (civilian, soldier, animal). A2: one start place for every action, interrupts declared at the action.
  - A3: tasks decide only after an action ends (save change). A4: walking as single step actions (save change, the biggest risk).
  - A3 and A4 change the save format: done after phase 8 they would invalidate replays, so decide before phase 8.
- **B-088** (2026-12-10) Peacetime left out of phase 7 by the owner: Remake's version (no troop training, armies frozen) is unpleasant. Later, after our own map format and editor: a barrier from the map metadata that no unit can cross until peacetime ends, units move freely meanwhile (like "The Walls" minigames). [match-lobby.md](research/kam-remake/match-lobby.md)

## Look and UI

- **B-007** (2026-12-04) Minimap extras not in the ADR. [ADR-0032](decisions/0032-minimap.md)
  - Remake's alerts (fight pulses, a UI-side wall-clock wave), beacons (80 ticks, 5 per owner) and the own/ally/enemy colour mode.
  - Squad markers instead of unit dots wait for the owner's judgement of the simple minimap (#66).
- **B-008** (2026-12-03) Fog transition animation: the owner picks the explore and visible/grey variants late, after people have played.
  - First impression: instant.
  - Until then the F9-F11 panel (`src/game/src/fog_debug_animation.*`) stays, then it and the unused variants go.
- **B-009** (2026-11-03) Field fences. [fences.md](design/fences.md)
- **B-010** (2026-11-03) Animation smoothing, smoother movement frames. [proposal](research/kam-remake/animation-interpolation.md)
- **B-086** (2026-12-10) HD1 (Render) deferred by the owner: smooth movement as "HD movements" in Remake. [research](recon/smooth-anim-recon/research.md)
  - Turn the current interpolation behind `--smooth-units` into a checkbox setting, off by default; direction and step from the current tick.
  - Then projectiles, leaving a house and the fog edge as HD2-HD3; split and sizes in the research (together ~850/200); animations in B-083; see also B-010.
- **B-087** (2026-12-10) P2c (UI) deferred by the owner: results graph lines smooth at a non-integer scale (e.g. x1.5 on 4K).
  - Today they are stepped: drawn without edge smoothing, and at a non-integer scale maybe also in the logical-pixel texture ([deviation #16](design/deviations.md); to confirm).
  - Draw them in physical pixels with smoothing.
- **B-011** (2026-11-03) UI scale. [deviation #16](design/deviations.md)
- **B-012** (2026-11-22) Brightness option: research what the value does to the image and add render support; left out of the phase 4 options. [ADR-0024](decisions/0024-main-menu.md)
  - Remake: 0..20, default 1.
  - Open: gamma or multiplier, which layers.
- **B-072** (2026-12-08) The recruit's sprite inside the barracks does not render. Owner report.
- **B-081** (2026-12-09) Script messages are missing from the message log; they arrive with the mission scripts in phase 12.
- **B-080** (2026-12-09) Order rows (house order -/+ rows) change the amount only by click; add the mouse wheel and press-and-hold repeat.
- **B-017** (2026-11-03) Phase 8: in multiplayer, scroll and zoom are blocked on pause unless speed changes are allowed (Remake `KM_InterfaceGamePlay.pas:3107-3111`); single player keeps them.
- **B-018** (2026-11-23) Menu list widgets lack some Remake behaviours.
  - Arrow-button hover and hold-to-repeat on the scrollbar.
  - The `$20FFFFFF` hover veil on list headers.
- **B-020** (2026-11-23) Single Map page: minimap preview of the selected map and the win/lose goal icons are missing, the space stays empty for now.
  - Preview in Remake: at 4,332, 191x191, sepia, start-location markers that pick the location.
  - Goal icons come from the `.dat`; goals need phase 4 research.
- **B-021** (2026-11-23) Dropdown leftovers.
  - Keyboard navigation.
  - Color dropdown does not keep its index across maps.
- **B-023** (2026-12-04) Minimap roads in the owner's colour as Remake. [#66](design/deviations.md#d66)
  - Remake: `KM_MinimapGame.pas:105-115`; no fields or vineyards, a road tile with a unit takes the unit's colour.
  - The sim has no tile owner: needs a per-tile owner array set and cleared at ~8 road writes, saved and hashed with a save version bump, kept in fog memory.
  - One sim slice of ~130-170 lines with the minimap read folded in.
  - Retires "roads without an owner" in #66; session 151 drew roads warm grey cobble (`assets_src/ui/minimap.json`) as the cheap fix.

## Economy

- **B-024** (2026-11-15) Marketplace look leftovers: the market draws body, site and largest ware stack but not its flags, fires or the two animated horses.
  - Draws via `assets_src/houses/market.json`; missing parts at `sprites-houses.md` ~:176, :202.
  - Horses have no stack sprite, so a market whose largest pile is horses shows no ware (Remake's choice unchecked).
  - From/To selection frames are 1-px outlines standing in for an original sprite not found.
  - Ware stack slot base (1723) is derived from research ids, not yet seen in game.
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
  - Town hall has no page with a -/+ row for its max gold (stays at the data default; needs a command, save and hash).
  - Market has no trade lock.
  - Both are sim features that need a design first.
- **B-032** (2026-11-05) Carrier switching targets: after repeated walk failures a carrier with a ware can switch between two targets forever.
  - A 5-tick `Rethink` pause each time; not seen in game yet.
- **B-035** (2026-11-09) Builder hand-over leftovers. [economy-g2-construction.md](design/economy-g2-construction.md)
  - A road builder waiting in phase 4 resumes on the stone's hand-over tick, not at the end of its 30-tick wait loop (`build_road_work.json`: hand-over 131, resume 136); check against Remake.
  - The quirk of §10 item 17 (a serf arriving during road dig2 skips phase 4) has no scenario, since it needs a setup unit that starts carrying a ware.
- **B-036** (2026-11-10) G2 fix leftovers (session 77).
  - Site digging starts Work1 once per tile while Remake restarts it on each 11-tick stay (shows only if the Work1 frame count does not divide 11).
  - Hover highlight (`drawHighlight`) is still a 1 px line loop.
  - The cursor's Block mark on unrevealed tiles waits for fog of war.
- **B-038** (2026-11-12) Hand-over timing leftovers (session 88).
  - After handing a ware to a builder Remake holds the serf 5 ticks (`KM_UnitTaskDelivery.pas:525`), ours frees him at once (holding needs a locked stay that also blocks `assignCarrier`).
  - Scenarios cannot check what a unit carries or a site's ware count (sites from plans have no `id`).
  - No scenario covers the farmer's cut-to-sow retarget (needs a way to hold a unit inside or set a field's age at a tick).
  - `woodcutter_shared_tree` never reaches the lost-target path (C5) and checks only one trunk in total.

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
- **B-059** (2026-12-06) The campaigns page memo (B-022b) should take `m_keyList` off the campaign list when pressed, so its selection turns grey as in Remake.
- **B-066** (2026-12-07) Phase 8: peers receive the host's start snapshot instead of building the world locally (owner's decision, AU audit). Today the start world depends on the local hand (`--hand` clears that hand's AI setup, which changes the hashed controller type and fog), so local assembly would desync at tick 0 (`content/match_assembly.cpp`); the snapshot also removes the mission-events lookup by on-disk path (`original_map.cpp`) and the gaps in the rules fingerprint (`save_file.cpp`, inputs added since phase 4 that feed the sim).
- **B-068** (2026-12-07) Fog test gaps left by the AU audit, all partly covered: a house-source mid-match save (only via the `seen_house` scenario), a reject of seen-house rows in Classic fog (the seen-tile-in-Classic reject checks the same thing), and a scenario-level check that an event fires after a load (only the long mission run checks it).
  - Scenario vocabulary `saveAt`/reload would turn the C++ fog-memory cases in `tests/content/fog_hunger_save_test.cpp` into scenario files; the generic runner already saves mid-run.
- **B-090** (2026-12-14) Owner questions carried unanswered since session 178; decide or drop at the phase 7 close.
  - The source for the pikemen-vs-cavalry rule in `design/strategy.md`; P7 (b) terrain types from tiles at import; the start-camera centre check; the builder tower-range rule in `GetOutOfTheWay`; the M1a doorway gap; the package build log.
- **B-091** (2026-12-14) ccache hits only ~40% between agent slots because test sources embed absolute `__FILE__` paths; `-ffile-prefix-map` did not help. [measurements](research/tech-stack/build-speed.md)
- **B-083** (2026-12-09) HD animations: instead of importing Remake's `.rxa`/`interp.dat` sub-frames (blocked by ADR-0003 pt 6), generate our own in-between frames procedurally at import time from the original sprites (owner: Remake's were generated, not hand-drawn). Needs research on how Remake made them and a method that fits the palette and the import pipeline. [cost study](recon/smooth-anim-recon/research.md)
- **B-082** (2026-12-09) Subsystem knowledge trees D3 (enemy AI), D4 (fog and minimap), D7 (UI, menu, sound) taken off the queue: the owner saw no gain from the trees so far. Write one only if a concrete slice shows it would cut reading.
- **B-089** (2026-12-12) An intent the host drops (terrain edit, a future `DefeatHand`) stays in `GameSession`'s in-flight list forever and keeps its ghost; no game call site sends one today. When such a command appears, either keep it off `enqueue` or drop it client-side. `Host::dropped()` is not logged in game.
- **B-062** (2026-12-06) Chunked GPU upload at startup (was slice B-057b): the terrain, world-sprite and UI uploads still block the loading page for about 0.5 s in a debug build. [mapping](recon/b057-loading-recon/mapping.md)
- **B-092** (2026-12-14) Phase 8 network gaps left by the phase 7 audit. [audit](recon/phase7-audit-recon/host-pipeline.md)
  - The host does not refuse commands from a Lost hand (Remake `ALLOWED_AFTER_DEFEAT`); only the UI locks input.
  - `MatchStart` has no room owner, so pause and speed ownership cannot follow it.
  - A start refused for a map-hash mismatch is dropped silently: no log line, no notice to the player.
  - MP outcome lines name hands by `handOwnerName`, not nicknames, because `MatchStart` carries none.

## Campaigns and events

- **B-065** (2026-12-07) Paused classic-AI and mission-event slices, back in phase 12 (ADR-0034); full rows with sizes in `status.md` at commit `524f6dc5`.
  - S4c-2 barracks equipping controller, brief in [S4c-handover.md](recon/ai-recon/S4c-handover.md).
  - E7a `randomCondition` (WIP on `feat/events-e7a-random-condition`, unbuilt), E7b importer P3. [e7-map](recon/mission-events-recon/e7-map.md)
  - E6a fog actions in `sim`, E6c1 keys, E6c2 content, E6b importer P4/P5. [e6-map](recon/mission-events-recon/e6-map.md)
  - E8 `unitBlock`, `setWareDistribution`, `setHouseAccept`; E4s TSK03 spawn.
