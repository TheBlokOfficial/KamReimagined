# Backlog

Things noticed but not yet scheduled, grouped by area. An item lives either here or in [status.md](status.md), never both: it moves to status.md when it is planned and is deleted when it becomes obsolete. The list is reviewed at every phase close.

## Military

- **B-001** (2026-12-04) Woodcutter's cutting point: deferred by the owner on 2026-12-22, may never be added. [map](recon/gameplay-gaps-recon/map.md)
- **B-002** (2026-11-03) Known bug left open at phase 2 close, March stalls: troops wait behind their mates and stand still before moving off when going round a mountain.
  - Tests `march_column_pass` and `march_mountain_detour` (`knownBug`) pin the current behaviour, but their deadlines are shorter than infantry can walk even on an empty map: re-base both from a metrics run first (tests only, ~200/30). A real excess remains at the one-wide pass, cause unknown. [diagnosis](recon/group-movement-recon/b002-diagnosis.md)
- **B-119** (2026-12-23) A fighting unit that gets a move order it ignores still plays the order-accepted sound; in Remake it keeps fighting too, but silently.
- **B-003** (2026-11-03) Known bug left open at phase 2 close, archers keep shooting on retreat.
  - Campaign map 20, archers on a bridge about 8-10 tiles from enemy crossbowmen; after a march order to the rear some members stay and keep shooting (in a group of ~30 a few front-row archers shoot long after the rest left), while Remake stops every archer at once.
  - Likely cause: one member still standing in range puts the enemy back on the group's list, and the group's help check pulls the marching members back to shoot. Scenario `archer_retreat` does not reproduce it in open field.
  - Ready slice (~900/160): the "no new shots" condition and two bridge scenarios first, the fix only if one of them fails. [diagnosis and map](recon/archer-retreat-recon/diagnosis.md)

- **B-084** (2026-12-10) Group movement slices deferred by the owner (work moves to phase 7 onward). Map: [mv2-map.md](recon/group-movement-recon/mv2-map.md).
  - MV2b2 (Sim, opus, 640/290): a group order starts by row from the front, one tick per row, not random ([ADR-0040](decisions/0040-group-movement-slot-claim-and-lanes.md) pt 2, owner 10.12). The row comes from the position at the order, the march direction rounded to 8 directions, one formation row is one start row (owner 10.12; add to ADR-0040 pt 2). The start peak is counted per row: the delay is saved (renamed `stormDelay`, save layout unchanged), with a save scenario at order tick +1, +2 and during the march; a unit already walking changes target at once.
  - MV2b3 (Sim, opus, 595/165): tie-breaker for all units with `RngDomain::UnitRoute`, a measurement, tighter ceilings of the squad_* scenarios, drop `knownBug`. Re-measure after A4 (B-085) if A4 happens: it was planned together with the withdrawn lanes.
  - M1b4 (Content): flat-terrain scenarios, squads 3x5, 5x5 and a few other sizes, infantry march and charge straight and diagonal; expected: everyone arrives, all stand evenly on their formation slots, no stops. Missing vocabulary first (step count, "each on its slot", charge order; gaps in the [charge diagnosis](recon/group-movement-recon/ch1-charge-start.md)); the charge part after ST1.
  - ST1 (Sim, opus, 560/345; split ST1a/ST1b): charge without the jam in the current unit model (ADR-0040 pt 5, deviation #81), deferred by the owner on 2026-12-10. Map with spec rows, split and owner questions Q1-Q5 (unanswered): [st1-map.md](recon/group-movement-recon/st1-map.md).
  - Related known bug: B-002.
- **B-085** (2026-12-10) Actor model A1-A4 deferred by the owner. [comparison](recon/unit-actor-recon/actor-model-comparison.md)
  - A1 (Sim): action set per unit kind (civilian, soldier, animal). A2: one start place for every action, interrupts declared at the action.
  - A3: tasks decide only after an action ends (save change). A4: walking as single step actions (save change, the biggest risk).
  - A3 and A4 change the save format. They do not block phase 8: a replay plays only on the build that wrote it, like a save (owner, 2026-12-14).
- **B-088** (2026-12-10) Peacetime left out of phase 7 by the owner: Remake's version (no troop training, armies frozen) is unpleasant. Later, after our own map format and editor: a barrier from the map metadata that no unit can cross until peacetime ends, units move freely meanwhile (like "The Walls" minigames). [match-lobby.md](research/kam-remake/match-lobby.md)

## Look and UI

- **B-117** (2026-12-23) Flowing water has a random direction per tile; look at a wide painted river and align it if it looks chaotic. [editor-brush-options.md](research/kam-remake/editor-brush-options.md)
- **B-007** (2026-12-04) Minimap extras not in the ADR. [ADR-0032](decisions/0032-minimap.md)
  - Remake's alerts (fight pulses, a UI-side wall-clock wave), beacons (80 ticks, 5 per owner) and the own/ally/enemy colour mode.
  - Squad markers instead of unit dots wait for the owner's judgement of the simple minimap (#66).
- **B-008** (2026-12-03) Fog transition animation: the owner picks the explore and visible/grey variants late, after people have played.
  - First impression: instant.
  - Until then the F9-F11 panel (`src/game/src/fog_debug_animation.*`) stays, then it and the unused variants go.
- **B-009** (2026-11-03) Field fences. [fences.md](design/fences.md)
- **B-086** (2026-12-10) HD1 (Render) deferred by the owner: smooth movement as "HD movements" in Remake. [research](recon/smooth-anim-recon/research.md)
  - Turn the current interpolation behind `--smooth-units` into a checkbox setting, off by default; direction and step from the current tick.
  - Then projectiles, leaving a house and the fog edge as HD2-HD3; split and sizes in the research (together ~850/200); animations in B-083.
- **B-087** (2026-12-10) P2c (UI) deferred by the owner: results graph lines smooth at a non-integer scale (e.g. x1.5 on 4K).
  - Today they are stepped: drawn without edge smoothing, and at a non-integer scale maybe also in the logical-pixel texture ([deviation #16](design/deviations.md); to confirm).
  - Draw them in physical pixels with smoothing.
- **B-011** (2026-11-03) UI scale. [deviation #16](design/deviations.md)
- **B-012** (2026-11-22) Brightness option: research what the value does to the image and add render support; left out of the phase 4 options. [ADR-0024](decisions/0024-main-menu.md)
  - Remake: 0..20, default 1.
  - Open: gamma or multiplier, which layers.
- **B-081** (2026-12-09) Script messages are missing from the message log; they arrive with the mission scripts after 1.0.
- **B-080** (2026-12-09) Order rows (house order -/+ rows) change the amount only by click; add the mouse wheel and press-and-hold repeat (~600/110). [map](recon/ui-pack-recon/map.md)
- **B-020** (2026-11-23) Single Map page: the win/lose goal icons are missing (~700/190). [map](recon/ui-pack-recon/map.md)
- **B-023** (2026-12-04) Minimap roads in the owner's colour as Remake. [#66](design/deviations.md#d66)
  - One ready slice (~1400/180): a per-tile road owner in sim and fog memory, with a save version bump. [map](recon/gameplay-gaps-recon/map.md)
  - Retires "roads without an owner" in #66; session 151 drew roads warm grey cobble (`assets_src/ui/minimap.json`) as the cheap fix.
- **B-099** (2026-12-20) On launch the window shows a black frame before the loading screen; it should appear only once the textures for the loading screen or main menu are ready. Owner report, session 203. The window is shown before the loading page's textures exist; ready slice (~250/35). [map](recon/ui-pack-recon/map.md)
- **B-106** (2026-12-22) Painted terrain: sand or water right against rock ends in a hard row of tiles, and a large painted rock shows a repeating tile grid (seen in the editor's Terrain page).
- **B-107** (2026-12-22) In a match on our own map a closed location leaves its roads, fields and levelled ground, while a Remake map drops them: our format stores them without an owner. Fix with the next format change.
- **B-109** (2026-12-22) Closing the program's window asks nothing, neither in a match nor in the editor with unsaved changes; only the editor's close button asks.
- **B-110** (2026-12-22) Terrain kinds in the editor, to discuss with the owner: 24 of the reference's 29 kinds are offered and the brush reaches about 158 of 597 tiles; moss plays exactly as grass and differs only in look. Options: keep the kinds (recommended), fewer kinds with variants, or a page of single tiles, which [editor.md](design/editor.md#from-remake-rejected) rejects because repainting breaks hand-placed tiles.
- **B-111** (2026-12-22) The flag of the selected group or house in the side panel waves in real time, so it ignores game speed and pause; compare with the reference.
- **B-112** (2026-12-22) A map may have 24 players and the lobby has 12 places; a player added in the editor has no computer settings, so nobody plays it in a test match until phase 12.
- **B-113** (2026-12-22) A match started with `--map` gives the human the map's default player even where every player is a computer, so it is no longer a run of computers only; phase 12 tournaments need a way to ask for one.
- **B-114** (2026-12-22) Imported Remake maps keep ground the editor's brush cannot repaint cleanly: about 11 % of vertices (335 of 414 maps) are `Custom`, and a tile with such a corner keeps its saved picture when its neighbour is painted. Four in five could take their kind from the pictures around them, but hand-placed and special tiles (waterfalls, bridges) must keep theirs, so first measure where the computed picture equals the saved one.
- **B-120** (2026-12-23) Editor: a bucket that fills a connected area of one ground kind with the chosen kind, as a third brush shape beside the circle and the square, so the swatches keep choosing what to pour. Bounded by the kind, not by single tile pictures. Needs a new icon.
- **B-121** (2026-12-23) Check that the lobby opens with the map's own teams, colours and places and overrides only what it shows; close whatever gap is found.

## Economy

- **B-108** (2026-12-22) A sinking stone mountain more often leaves stone that no mason can stand beside. [ADR-0059](decisions/0059-mining-reveals-the-ground.md)
  - In a sample of 32 maps and 3 mining orders: 64 stand tiles unwalkable with stone left, 25 before the rule. Nobody gets trapped.
  - Whether later mining opens such places again is not checked. Keeping the last stand tile walkable would change the ADR.
- **B-115** (2026-12-22) Town hall hiring must respect the unit locks: refuse a unit on `World::unitLocked` or `World::townHallMilitiaLocked`. The locks are stored, saved and imported, with nothing to enforce them until hiring exists.
- **B-027** (2026-11-03) Passability relabel cost of tree growth.
  - A tree stage or felled tree that changes passability marks the tile dirty, and any dirty tile relabels walk connectivity over the whole map.
  - Measure on a 1024x1024 map with many trees before G3 adds fields to the same wheel.

## Infrastructure

- **B-118** (2026-12-23) `tools/kr.ps1 format -All` fails on Windows because the file list is longer than a command line; pass the files in batches.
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
- **B-052** (2026-11-21) Hard-coded keys `"serf"`, `"builder"`, `"timber"`, `"stone"` in `sim/src/world.cpp` break the data rule and fail silently on a rename; give them roles in the data files (~900/190). [map](recon/data-rules-recon/map.md)
- **B-069** (2026-12-08) Rule constants kept in code (`kMaxWareOut`, dig/hit/field ticks, slope limits, assignment cost weights, beast age) move to data files when the code is touched (game data lives in data files). Three slices: slope limits, production and delivery weights, construction ticks; the map also lists constants not named here. [map](recon/data-rules-recon/map.md)
- **B-053** (2026-11-21) `scenario_palette` still lives in `data`, against ADR-0022. [ADR-0022](decisions/0022-content-module.md)
- **B-058** (2026-12-04) Fog test gap: no scenario pins that a house plan on grey ground follows remembered heights (S10).
  - Scenario vocabulary cannot change terrain heights without a plan check, so it needs a key that sets heights at a tick (or houses placed as construction sites) first.
- **B-068** (2026-12-07) Fog test gaps left by the AU audit, all partly covered: a house-source mid-match save (only via the `seen_house` scenario), a reject of seen-house rows in Classic fog (the seen-tile-in-Classic reject checks the same thing), and a scenario-level check that an event fires after a load (only the long mission run checks it).
  - Scenario vocabulary `saveAt`/reload would turn the C++ fog-memory cases in `tests/content/fog_hunger_save_test.cpp` into scenario files; the generic runner already saves mid-run.
- **B-093** (2026-12-14) No rule says when a save version must go up because a saved field changes meaning while the layout stays (phase 7 audit, finding m3). The version test needs a new layout per version, so the rule needs a small decision first.
- **B-083** (2026-12-09) HD animations: instead of importing Remake's `.rxa`/`interp.dat` sub-frames (blocked by ADR-0003 pt 6), generate our own in-between frames procedurally at import time from the original sprites (owner: Remake's were generated, not hand-drawn). Needs research on how Remake made them and a method that fits the palette and the import pipeline. [cost study](recon/smooth-anim-recon/research.md)
- **B-062** (2026-12-06) Chunked GPU upload at startup (was slice B-057b): the terrain, world-sprite and UI uploads still block the loading page for about 0.5 s in a debug build. [mapping](recon/b057-loading-recon/mapping.md)
- **B-096** (2026-12-17) Linux build of the dedicated server and a gate comparing the same match's hashes on Windows and Linux (cut from stage 8.5, owner: low priority; no CI or Docker exists, a manual WSL gate was recommended). [the map's Linux slices](recon/server-recon/8.5-map.md)
- **B-097** (2026-12-18) A network compatibility version (protocol version, a manually bumped simulation version, a build-time hash of the game data) instead of the exact build label, so client-only patches need no new server. Owner: low priority, exact same version stays the rule; only for the release candidate, when client-only patches appear; desync detection (8.3) is the safety net for a forgotten bump.
- **B-095** (2026-12-17) Equal command lag for remote players (deviation #96): a guest's command enters the game about one RTT later than the host player's, invisible on a LAN. Deferred by the owner until internet play makes it matter. [variants](design/network-session.md)
  - (a) The peer keys its intent `p + D`: cheap (about one `host` slice), but D grows to about RTT/100 + margin for everyone, the host included, more than Remake.
  - (b) Remake's per-hand input streams: equal and small lag, but it undoes ADR-0041 decision 1 and rewrites `TurnScheduler`, `TurnInbox`, `TurnBundle`, `SavedTurns`: 2-3 opus slices and a new ADR. D would then use Remake's sum of the two worst pings.
  - Whichever is chosen, `Host::adjustDelay` (8.4d) stays the single place D is set.
- **B-092** (2026-12-14) Phase 8 network gaps left by the phase 7 audit (report `docs/recon/phase7-audit-recon/host-pipeline.md` in git at `50a4190c`); planned for stages 8.1-8.2.
  - The owner of a dedicated room gets no notice when their SetMap is refused for a map-hash mismatch (the server only logs it): it needs a new refusal message on the wire and a line of text for the lobby chat.
  - MP outcome lines name hands by `handOwnerName`, not nicknames (e.g. `match_screen.cpp` ~422); `MatchStart` slots now carry the nickname, so this is unblocked.
- **B-101** (2026-12-21) Phase 8 audit leftovers in saved multiplayer matches (not fixed at the close).
  - A save stores the lobby's start speed (`SaveNetMatch::speedTenths`), not the speed in force at the save, and a guest save records the match's start D, not the adaptive D. Both are pacing only (no hash effect). Open design question: keep two values (the lobby default and the one overridden in play) and restore the overridden one, or document the field as the start speed.
- **B-102** (2026-12-21) Phase 8 audit nits left as they are.
  - `EnetTransport::disconnect` uses `enet_peer_disconnect_later`, so for an already lost peer the `Disconnected` event arrives only at ENet's timeout (30 s); only a delay in freeing the slot. `enet_peer_disconnect_now` raises no event, and callers wait for it (`PeerRouter` forgets the peer and reports the loss on it, the server logs `disconnect`), so the transport would have to queue a `Disconnected` entry of its own.
  - A scenario goal tree `All(Lost(h1), Lost(h2))` holds with only h1 absent (`World::updateGoals`); real missions name one other hand, so only hand-written scenario trees can hit it.
- **B-103** (2026-12-22) The multiplayer plumbing stays in `Shell` until a multiplayer feature needs it moved (ADR-0054); the maps for a `MultiplayerSession`, with their known gaps, are `docs/recon/phase9-recon/mp-session-a.md` and `mp-session-b.md` at commit `958142af`.
- **B-105** (2026-12-22) `tools/check.ps1` blames a missing Remake data directory for every skipped test, also when the test needs something else (`KR_TEST_LAN_IPV4` for the network test).
- **B-104** (2026-12-22) Asset ids and UI sound clean-up, deferred by the owner: it changes nothing for the player. Do it when our own sounds, graphics or texts replace the originals; until then new texts and sounds get a named constant.
  - Sound: `Shell` loads the clips, holds the click sounds with their number in `sounds.dat` and drives the music; all of it belongs beside `SoundDirector`.
  - Texts: Remake text numbers are constants spread over about 30 files, plus about 108 bare numbers in `texts.text(N)`; one file of named ids, and a translation layer only if our own languages need it.
  - Sprites: about 24 bare sprite numbers in the UI code need names; the atlas itself is fine.

## Campaigns and events

- **B-065** (2026-12-07) Paused classic-AI and mission-event slices, back with the campaigns after 1.0 (ADR-0054); full rows with sizes in `status.md` at commit `524f6dc5`.
  - S4c-2 barracks equipping controller, brief in [S4c-handover.md](recon/ai-recon/S4c-handover.md).
  - E7a `randomCondition` (WIP on `feat/events-e7a-random-condition`, unbuilt), E7b importer P3. [e7-map](recon/mission-events-recon/e7-map.md)
  - E6a fog actions in `sim`, E6c1 keys, E6c2 content, E6b importer P4/P5. [e6-map](recon/mission-events-recon/e6-map.md)
  - E8 `unitBlock`, `setWareDistribution`, `setHouseAccept`; E4s TSK03 spawn.
