# Backlog

Things noticed but not yet scheduled, grouped by area. An item lives either here or in [status.md](status.md), never both: it moves to status.md when it is planned and is deleted when it becomes obsolete. The list is reviewed at every phase close.

## Military

- **B-002** (2026-11-03) Known bug left open at phase 2 close, March stalls: troops wait behind their mates and stand still before moving off when going round a mountain.
  - Tests `march_column_pass` and `march_mountain_detour` (`knownBug`) pin the current behaviour, but their deadlines are shorter than infantry can walk even on an empty map: re-base both from a metrics run first (tests only, ~200/30). A real excess remains at the one-wide pass, cause unknown. [diagnosis](recon/group-movement-recon/b002-diagnosis.md)
- **B-119** (2026-12-23) A fighting unit that gets a move order it ignores still plays the order-accepted sound; in Remake it keeps fighting too, but silently.

- **B-084** (2026-12-10) Group movement slices deferred by the owner (work moves to phase 7 onward). Map: [mv2-map.md](recon/group-movement-recon/mv2-map.md).
  - MV2b2 (Sim, opus, 640/290): a group order starts by row from the front, one tick per row, not random ([ADR-0040](decisions/0040-group-movement-slot-claim-and-lanes.md) pt 2, owner 10.12). The row comes from the position at the order, the march direction rounded to 8 directions, one formation row is one start row (owner 10.12; add to ADR-0040 pt 2). The start peak is counted per row: the delay is saved (renamed `stormDelay`, save layout unchanged), with a save scenario at order tick +1, +2 and during the march; a unit already walking changes target at once.
  - MV2b3 (Sim, opus, 595/165): tie-breaker for all units with `RngDomain::UnitRoute`, a measurement, tighter ceilings of the squad_* scenarios, drop `knownBug`. Re-measure if the actor model ever changes: the slice was planned together with the withdrawn lanes.
  - M1b4 (Content): flat-terrain scenarios, squads 3x5, 5x5 and a few other sizes, infantry march and charge straight and diagonal; expected: everyone arrives, all stand evenly on their formation slots, no stops. Missing vocabulary first (step count, "each on its slot", charge order; gaps in the [charge diagnosis](recon/group-movement-recon/ch1-charge-start.md)); the charge part after ST1.
  - ST1 (Sim, opus, 560/345; split ST1a/ST1b): charge without the jam in the current unit model (ADR-0040 pt 5, deviation #81), deferred by the owner on 2026-12-10. Map with spec rows, split and owner questions Q1-Q5 (unanswered): [st1-map.md](recon/group-movement-recon/st1-map.md).
  - Related known bug: B-002.
- **B-088** (2026-12-10) Peacetime left out of phase 7 by the owner: Remake's version (no troop training, armies frozen) is unpleasant. Later, after our own map format and editor: a barrier from the map metadata that no unit can cross until peacetime ends, units move freely meanwhile (like "The Walls" minigames). [match-lobby.md](research/kam-remake/match-lobby.md)

- **B-126** (2026-12-23) Release candidate: archers keep shooting on a retreat order. First two scenarios with a bridge, a fix only if one fails (900/160). [diagnosis](recon/archer-retreat-recon/diagnosis.md)
- **B-127** (2026-12-23) Release candidate: recruiting in the town hall with unit locks (`World::unitLocked`, `World::townHallMilitiaLocked`); the recruiting itself does not exist yet.

## Look and UI

- **B-008** (2026-12-03) Fog transition animation: the owner picks the explore and visible/grey variants late, after people have played.
  - First impression: instant.
  - Until then the F9-F11 panel (`src/game/src/fog_debug_animation.*`) stays, then it and the unused variants go.
- **B-009** (2026-11-03) Field fences. [fences.md](design/fences.md)
- **B-086** (2026-12-10) HD1 (Render) deferred by the owner: smooth movement as "HD movements" in Remake. [research](recon/smooth-anim-recon/research.md)
  - Turn the current interpolation behind `--smooth-units` into a checkbox setting, off by default; direction and step from the current tick.
  - Then projectiles, leaving a house and the fog edge as HD2-HD3; split and sizes in the research (together ~850/200).
- **B-011** (2026-11-03) UI scale. [deviation #16](design/deviations.md)
- **B-080** (2026-12-09) Order rows (house order -/+ rows) change the amount only by click; add the mouse wheel and press-and-hold repeat (~600/110). [map](recon/ui-pack-recon/map.md)
- **B-020** (2026-11-23) Single Map page: the win/lose goal icons are missing (~700/190). [map](recon/ui-pack-recon/map.md)
- **B-107** (2026-12-22) In a match on our own map a closed location leaves its fields and levelled ground, while a Remake map drops them: our format stores fields without an owner and keeps levelled ground as plain heights. Fix with the next format change.
- **B-111** (2026-12-22) The flag of the selected group or house in the side panel waves in real time, so it ignores game speed and pause; compare with the reference.
- **B-114** (2026-12-22) Imported Remake maps keep ground the editor's brush cannot repaint cleanly: about 11 % of vertices (335 of 414 maps) are `Custom`, and a tile with such a corner keeps its saved picture when its neighbour is painted. Four in five could take their kind from the pictures around them, but hand-placed and special tiles (waterfalls, bridges) must keep theirs, so first measure where the computed picture equals the saved one.
- **B-120** (2026-12-23) Editor: a bucket that fills a connected area of one ground kind with the chosen kind, as a third brush shape beside the circle and the square, so the swatches keep choosing what to pour. Bounded by the kind, not by single tile pictures. Needs a new icon.
- **B-122** (2026-12-23) Editor: cut, copy, paste, move and flip a region of the map, as Remake's editor can. It speeds work up and is not needed to make a map; the owner wants it noted, without a date. [editor.md](design/editor.md)
- **B-123** (2026-12-23) Open points of the match's gizmo box: the Ground layer can draw purple marks that its legend does not name, a legend's last row sits close to the next checkbox, and folding by a click on a heading was not tried with a mouse. [gizmo.md](design/gizmo.md)
- **B-124** (2026-12-23) A map's teams, colours and places edited in place reach the lobby only after the map list is rescanned.
- **B-139** (2026-12-23) The owner sees only a few maps in our game (The River among them), while Remake's editor lists dozens from the same installation; find out whether they are not imported or not listed. Low priority.
- **B-140** (2026-12-24) Layers in the editor (was 11.5c, 2400/1350): slices 3 to 5 of the layers design (file, panel, the generator's layers), and the generator writing its map in layers. A stroke that leaves the flat map unchanged is dropped today; the panel must widen this, or painting under a covering layer does nothing. [ADR-0060](decisions/0060-editor-layers.md).
- **B-141** (2026-12-24) Painted terrain (was 11.4): a hard edge of sand and water at rock, and a repeating grid of tiles visible at a large scale.
- **B-142** (2026-12-24) Maps above 256 a side (was 11.9): measure today's A* on large maps, then search ways by blocks (far off only reachability and an estimate, exact only for the nearest stretch); starts with research and a design.
- **B-125** (2026-12-23) Small gaps left by the phase 10 audit, details in git at `efcae56b` under `docs/recon/phase10-audit-recon/` (`map-format.md`, `map-import.md`).
  - Before maps above 256: about a million field entries pass the checker but exceed the 16 MB JSON limit, so such a map cannot be saved.
  - `--map` with a non-ASCII name fails; a map file is not flushed to disk before its rename; `defaultHuman` may name a place no person can take.

- **B-128** (2026-12-23) Release candidate: a black frame at startup before the loading page appears (250/35). [map](recon/ui-pack-recon/map.md)
- **B-129** (2026-12-23) Release candidate: ask before the window closes during a match, a test match from the editor included, where unsaved map changes are lost.
- **B-143** (2026-12-24) A tile with water on two facing corners has no whole picture, so the renderer builds it from a thin mask and the land nearly vanishes. The generator avoids such tiles; maps painted by hand in the editor can still show them.

## Economy

- **B-108** (2026-12-22) A sinking stone mountain more often leaves stone that no mason can stand beside. [ADR-0059](decisions/0059-mining-reveals-the-ground.md)
  - In a sample of 32 maps and 3 mining orders: 64 stand tiles unwalkable with stone left, 25 before the rule. Nobody gets trapped.
  - Whether later mining opens such places again is not checked. Keeping the last stand tile walkable would change the ADR.

- **B-130** (2026-12-23) The cost of recomputing passability as trees grow on a 1024x1024 map with many trees is not measured; matters once generated maps get that large.

## Infrastructure

- **B-069** (2026-12-08) Rule constants kept in code (`kMaxWareOut`, dig/hit/field ticks, slope limits, assignment cost weights, beast age) move to data files when the code is touched (game data lives in data files). Three slices: slope limits (mapped, first), production and delivery weights, construction ticks; the map also lists constants not named here. [map](recon/data-rules-recon/map.md)
- **B-053** (2026-11-21) `scenario_palette` still lives in `data`, against ADR-0022. [ADR-0022](decisions/0022-content-module.md)
- **B-062** (2026-12-06) Chunked GPU upload at startup (was slice B-057b): the terrain, world-sprite and UI uploads still block the loading page for about 0.5 s in a debug build. [mapping](recon/b057-loading-recon/mapping.md)
- **B-096** (2026-12-17) Linux build of the dedicated server and a gate comparing the same match's hashes on Windows and Linux (cut from stage 8.5, owner: low priority; no CI or Docker exists, a manual WSL gate was recommended). [the map's Linux slices](recon/server-recon/8.5-map.md)
- **B-095** (2026-12-17) Equal command lag for remote players (deviation #96): a guest's command enters the game about one RTT later than the host player's, invisible on a LAN. Deferred by the owner until internet play makes it matter. [variants](design/network-session.md)
  - (a) The peer keys its intent `p + D`: cheap (about one `host` slice), but D grows to about RTT/100 + margin for everyone, the host included, more than Remake.
  - (b) Remake's per-hand input streams: equal and small lag, but it undoes ADR-0041 decision 1 and rewrites `TurnScheduler`, `TurnInbox`, `TurnBundle`, `SavedTurns`: 2-3 opus slices and a new ADR. D would then use Remake's sum of the two worst pings.
  - Whichever is chosen, `Host::adjustDelay` (8.4d) stays the single place D is set.
- **B-092** (2026-12-14) Phase 8 network gaps left by the phase 7 audit (report `docs/recon/phase7-audit-recon/host-pipeline.md` in git at `50a4190c`); planned for stages 8.1-8.2.
  - The owner of a dedicated room gets no notice when their SetMap is refused for a map-hash mismatch (the server only logs it): it needs a new refusal message on the wire and a line of text for the lobby chat.- **B-101** (2026-12-21) Phase 8 audit leftovers in saved multiplayer matches (not fixed at the close).
  - A save stores the lobby's start speed (`SaveNetMatch::speedTenths`), not the speed in force at the save, and a guest save records the match's start D, not the adaptive D. Both are pacing only (no hash effect). Open design question: keep two values (the lobby default and the one overridden in play) and restore the overridden one, or document the field as the start speed.
- **B-104** (2026-12-22) Asset ids and UI sound clean-up, deferred by the owner: it changes nothing for the player. Do it when our own sounds, graphics or texts replace the originals; until then new texts and sounds get a named constant.
  - Sound: `Shell` loads the clips, holds the click sounds with their number in `sounds.dat` and drives the music; all of it belongs beside `SoundDirector`.
  - Texts: Remake text numbers are constants spread over about 30 files, plus about 108 bare numbers in `texts.text(N)`; one file of named ids, and a translation layer only if our own languages need it.
  - Sprites: about 24 bare sprite numbers in the UI code need names; the atlas itself is fine.

- **B-131** (2026-12-23) Release candidate: a network compatibility version (protocol, simulation, data hash) instead of the exact build label.
- **B-136** (2026-12-23) Map download is not implemented: a guest without the map sees "Download", the click draws a bar that stays at 0 and nothing is sent. Workaround: copy the map folder. Until the transfer exists the button should not be offered.
- **B-138** (2026-12-23) Two fresh installs both play as "NoName", so the second is refused as a taken name, and the server log records only a disconnect, not the refusal. Ask for a name before the first network game or number the default, and log why a join was refused.
## Autonomous AI

- **B-132** (2026-12-23) A computer player on a map from the editor: its settings, and maps for up to 24 players against 12 lobby places.
- **B-133** (2026-12-23) A run of computer players only with `--map`; today a human gets the map's default place. Needed for tournaments.
- **B-134** (2026-12-23) A readable unit state (task, phase, action) for diagnosis, together with overlay G5.
- **B-135** (2026-12-23) The keys `"serf"`, `"builder"`, `"timber"`, `"stone"` in `sim/src/world.cpp` become roles in the data (900/190). [map](recon/data-rules-recon/map.md)

## Campaigns and events

- **B-065** (2026-12-07) Paused classic-AI and mission-event slices, back with the campaigns after 1.0 (ADR-0054); full rows with sizes in `status.md` at commit `524f6dc5`.
  - S4c-2 barracks equipping controller, brief in [S4c-handover.md](recon/ai-recon/S4c-handover.md).
  - E7a `randomCondition` (WIP on `feat/events-e7a-random-condition`, unbuilt), E7b importer P3. [e7-map](recon/mission-events-recon/e7-map.md)
  - E6a fog actions in `sim`, E6c1 keys, E6c2 content, E6b importer P4/P5. [e6-map](recon/mission-events-recon/e6-map.md)
  - E8 `unitBlock`, `setWareDistribution`, `setHouseAccept`; E4s TSK03 spawn.
