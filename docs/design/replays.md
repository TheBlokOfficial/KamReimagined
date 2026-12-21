# Replays (phase 10)

**State (19.12).** Moved by the owner from stage 8.7 to phase 10; nothing depends on it before then. Owner decisions:
the recommendations in section 10 are accepted, and seeking must work like a film (a slider to any moment in about a
second), replacing Remake's few checkpoint marks: a background headless run builds in-memory keyframes and a seek loads
the nearest one and re-simulates the rest. Measured cost: [8.7-seek-measure.md](../recon/replays-recon/8.7-seek-measure.md).
The replay bar uses Remake's speeds x1, x3, x6, x10. Estimated at about 10 slices, the stage waits for phase 10 or
later, since few players use replays.
Not yet applied: that seek design in section 6, and the findings of
[the review](reviews/replays-review.md) (verdict: adopt with changes), including Remake's AI playing on after the end of
the log.

Design note for recording matches and playing them back. Remake's behaviour is in
[replays.md](../research/kam-remake/replays.md) and its widget lists in
[replays-ui.md](../research/kam-remake/replays-ui.md); engine practice is in
[tech-stack/replays.md](../research/tech-stack/replays.md); what the code has now and the gap, with sizes, are in
[8.7-replay-gap.md](../recon/replays-recon/8.7-replay-gap.md) (G1-G11 below refer to its table). The container is
[ADR-0024](../decisions/0024-main-menu.md) "Maps, saves and replays"; the network side is
[multiplayer.md](multiplayer.md) "Save, load and replays" and [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md).
Player-visible differences from Remake are collected in section 9 and enter [deviations.md](deviations.md) only once the
owner decides them.

## 1. Goals

- Every match, single player or network, leaves a file that plays it back from its start to its last tick.
- A Replays page behind the main menu's Replays button (today disabled) lists them; playback has Remake's replay bar:
  restart, pause, step, resume, exit, speeds F5-F8, a choice of the watched hand and fog, and the end-of-replay panel.
- Divergence during playback is detected and shown, so every replay is also a determinism check.

**Fixed.** A replay needs to play only on the build that wrote it; the actor model change (B-085) does not block this
stage and will make older replays unplayable, which is accepted. No migrations.

**Non-goals.** Playback on another build or rules (the compatibility key refuses it); saving a game from a replay
(Remake allows it only in a debug build); free scrubbing to any tick; recording on the dedicated server; chat in replays
(chat is not in the command log); live spectators (multiplayer.md "Per-hand views and spectators"); Remake's
MP-replay autopause setting (default off there, so default behaviour is the same); compression (a new dependency).

## 2. What exists

The save container already is a replay: header, session, start snapshot (`sim::saveWorld` before the first tick) and the
command log, keyed by `tickCount()` before the tick that applies it, then the end world, controllers and sealed turns.
`enqueueLoggedCommands` as the `preTick` of `runCommandTick` replays a log with no controllers, and tests show a replay
reaches the recorded state hash. `readSaveHeader` serves the lists; `rulesFingerprint` is the compatibility key.
Every session (SP, MP host, MP guest) keeps the start snapshot and the full log in memory, but nothing is written at
match end or on Quit: the log is dropped in `closeMatch`. Speed and pause live in `host::Host`; the state hash is taken
every 10 ticks only when a paced peer exists and is never stored. `Viewpoint::spectator()` exists but no screen builds
one. Details and code references: gap note sections 1-2.

## 3. What Remake does (r16397)

**Observable** (the spec):

- Every save, autosaves included, is a replay; there is no other replay file and no record switch. The Replays page
  lists the saves that carry replay data, with a Singleplayer / Multiplayer radio, columns mode icon, file name, date,
  map name, time and version, and a minimap preview. Rows are green (same version), yellow (other version: the button
  becomes "Try to view") or red (invalid: button disabled). Rename and Delete act on the whole save.
- Bar: Restart, Pause, Step one tick, Resume, Exit, "Save checkpoint here", statistics. Pause is enabled while running,
  Step and Resume only while paused. Speeds are local, F5-F8 = x1, x3, x6, x10; speed changes recorded in the log do
  not change playback speed. A replay starts at x1.
- Seeking is only by checkpoint marks on the bar (yellow ticks; click loads, either direction; hint "Load replay at
  hh:mm:ss"). Checkpoints are made in memory while watching: at tick 1, at peacetime end and every 3000 ticks (5 min),
  at most 60, the spacing raised to last tick / 58 and rounded up to 300 ticks. After a load the view, pause state and
  viewpoint settings are kept; speed falls back to x1.
- Viewpoint: a drop list of all hands, "Show fog" (unchecked at start, so the whole map is open) and a player colour
  mode radio (Default, Ally / Enemy, Teams). No message stack, chat disabled, every hand's statistics visible.
- At the last recorded tick the game pauses under the panel "Replay has ended" with "Continue Watching" and "Quit to
  Menu"; Exit shows the same panel at any time. Continue hides it for the rest of the session. Quit goes through a
  results page headed "Replay ended - <map>" back to the Replays page.
- On a consistency failure a system dialog asks Yes / Yes to all / No.

**Internal** (context only): a save is `.sav` + `.bas` (start state) + `.rpl` (compressed command records, each with a
random check value) + optional `.spt` (compressed full-state checkpoints). The project replaces the random check with
the state hash ([ADR-0002](../decisions/0002-simulation-core.md) item 9).

## 4. Engine practice

OpenRA, 0 A.D., Spring, StarCraft II and Age of Empires II all write a separate replay per match, automatically, on
every client, into a replay folder. All start from a reference (map plus setup) and a command stream; none of the open
engines keeps keyframes. Same build only is the norm (Spring strict, OpenRA per-version folder, 0 A.D. warns).
OpenRA and 0 A.D. embed state hashes in the stream and detect divergence during playback; AoE2's field reports show the
cost of not doing so. Seeking is forward re-simulation (Spring `/skip`, 0 A.D.); SC2 and AoE2 jump by re-simulation.
Spring and 0 A.D. stream to disk as they play (0 A.D. flushes each turn; a crashed Spring demo plays to end of file).

## 5. Recording

### 5.1 Who writes, and when

| Variant | For | Against |
|---|---|---|
| A. Host only, at match end (multiplayer.md today) | One file per match | Guests, who hold the same log, get nothing; differs from every engine above |
| B. Every peer, one atomic write at match end or Quit | Reuses `writeSave` (temp file, rename); every player has their match | A crash loses the replay |
| C. Every peer, streamed append | Crash-safe up to the last flush (Spring, 0 A.D.) | New append-only layout, a reader for truncated files, end data only in a trailer |
| D. B plus an atomic rewrite at the autosave cadence | Crash loses at most one period; same writer and reader as B | Rewrites the start snapshot each period (size TODO, measured in 8.7b) |

**Recommended: B in the thin path, then D.** Every session already holds the log (SP is its own host), so recording
on every peer costs nothing more than the write; a guest's file needs the slot names from the match start. The write
happens when the session closes (results then Quit, Quit from the menu, window close), before `closeMatch` drops the
log. D rewrites the same file every 600 ticks (Remake's default autosave period) and at the end. A match closed before
its first tick writes nothing. The desync diagnostic save stays as it is.

A guest of a loaded network match keeps the loaded world as its start snapshot, so its replay starts at the load tick;
the host's starts at tick 0 (`restoreHistory`). The header therefore states the start tick instead of assuming 0.

### 5.2 File kind, place and version

| Variant | For | Against |
|---|---|---|
| A. Saves are the replays (Remake): the page lists `.krsave` | No new file kind; Remake's list | A finished match has a replay only if an autosave caught its end; autosaves rotate; guests have no saves; every replay carries the end world |
| B. `.krreplay` in `<install dir>/Replays/`, same container | Matches all engines and ADR-0024 ("distinct file kinds", "a finished match writes a replay"); the Load page filters by extension and needs no change | Saves no longer appear on the Replays page (deviation) |
| C. B, and the page also lists saves | Keeps Remake's "a save is a replay" | Autosaves and manual saves crowd the list; Delete on the page would delete saves |

**Recommended: B.** One folder with a multiplayer flag in the file feeds the page's SP/MP radio. The file name is
`<map>_<YYYY-MM-DD_HHMMSS>`, with a counter on a clash, and Rename changes it. Files are kept until the player deletes
them (OpenRA and Remake keep all); the size check in 8.7b decides whether a count limit is needed.

**Container.** No own replay version: the start snapshot is a world blob, so a replay is playable exactly when a save of
the same container is loadable. The container version goes from 8 to 9 for saves and replays together. The header
gains a kind (save or replay; a renamed file of the wrong kind is Corrupt). A replay holds header, session, start
snapshot, command log, and a new replay block; world, controllers and sealed turns stay empty. The replay block holds:

- start tick and end tick (the last tick played);
- multiplayer flag and the recorded local hand;
- per hand: display name, human / AI / empty, team, outcome;
- the alternative movement mode flag ([ADR-0012](../decisions/0012-alternative-movement-mode.md)), unless the start
  snapshot already carries it (TODO: check);
- peacetime end tick, when the match has one;
- the state hash every 10 ticks from the start tick, as a plain list of u64 (the cadence is implicit; about 29 KB per
  hour at 10 ticks per second).

**Compatibility rows.** Another container version, world version or rules fingerprint is Incompatible: red row,
button disabled. A matching key with another `buildId` is Remake's yellow row with "Try to view replay"; the hash check
then reports divergence if the code changed behaviour.

## 6. Seeking

| Variant | Determinism risk | Size and cost | Remake |
|---|---|---|---|
| S1. Forward only: Restart (reload the start snapshot) plus x10 | None beyond playback itself | No memory; minutes of waiting to reach late ticks | Restart only; no marks, no "Save checkpoint here" |
| S2. In-memory checkpoints while watching (Remake's rule) | A checkpoint is a `saveWorld` blob plus the log cursor; it rests on the same save/load exactness every scenario already checks at mid-match, and the hash list verifies every 10 ticks after a load | Up to 60 world blobs in memory (blob size TODO; no compression); ~200/350 lines | Same marks, same click behaviour, same button |
| S3. Re-simulation jump to any tick (SC2, AoE2) | As S1, plus S2 when it uses checkpoints | Wait proportional to the distance; a draggable bar | A scrub bar Remake does not have (deviation) |

**Recommended: S1 in the thin path, S2 within 8.7.** The gap note proposed forward only; on the evidence S2 is the
Remake-consistent answer and is cheaper here than in Remake: a replay world has no controllers, pending network turns
or AI state outside the world blob, so a checkpoint is one blob and one cursor. If the measured blob size makes 60
copies too heavy, the cap is lowered by bytes, keeping the rule otherwise.

## 7. Playback driver

| Variant | For | Against |
|---|---|---|
| P1. A replay mode of `GameSession` delegating to a small `ReplayDriver` (log, cursor, clock, speed, pause, step, checkpoints, hash check) | `MatchScreen` (73 uses of the session) keeps working; the driver ticks a bare world in headless tests | `GameSession` gains a third source beside host and guest |
| P2. A separate `ReplaySession` and screen sharing an extracted presentation part | Cleanest boundary | Splits `GameSession` and the 842-line `MatchScreen` first; largest change |
| P3. A fake host feeding turns from the log (OpenRA's replay connection) | Reuses the guest path | Step, restart and checkpoints do not fit lockstep sealing; the hash compare is host-side |

**Recommended: P1.** The driver loads the start snapshot into a rules world, ticks with `runCommandTick` and
`enqueueLoggedCommands` as `preTick`, runs no controllers and sends nothing. Its rules:

- **Speed.** Local, starts at x1; F5-F8 as in a match (x1, x3, x6, x10), through `FixedStepLoop::advance(elapsed,
  speed)`. Pause and speed are not commands, so the log holds none.
- **Pause and step.** Pause key and bar buttons; Step runs exactly one tick, then pauses.
- **End of log.** At the end tick the driver pauses and the end panel opens; after Continue the world ticks on with an
  empty queue and the panel never returns in this session, also after a checkpoint load.
- **Hash check.** After each tick whose count is a multiple of 10 the driver hashes the world and compares with the
  stored list, using one shared constant for the cadence (today defined twice, gap note section 4 item 7). The first
  mismatch pauses and opens a panel; later ones are ignored (Remake's "Yes to all").
- **No side effects.** No saves or autosaves, no replay of the replay, no campaign progress, no outcome hold or results
  on a hand's defeat, no desync overlay, no network.

## 8. Viewpoint, fog and UI

### 8.1 Viewpoint and fog

| Variant | For | Against |
|---|---|---|
| V1. Fixed recorded hand with its fog | Least work | Hides the other players; not Remake |
| V2. Remake: drop list of hands, "Show fog" (off at start), colour mode | Remake's viewer; the sim already keeps fog per hand and the fog design names this choice ([fog-of-war.md](fog-of-war.md)) | Whole-map fog needs a path in `buildFogVertices`; panels must read the watched hand |
| V3. V2 plus several hands' views at once | Analysis | No precedent in Remake; new UI |

**Recommended: V2.** The viewpoint gains a watching mode: a hand that the panels, selection and fog read, a fog flag,
and never a right to command (`canCommand` false). The default is the recorded local hand with fog off. Changing the
hand or the flag is a view setting and rebuilds the fog drawing. The message stack is hidden; goals and results do not
show. Double-click in the drop list jumps to that hand's centre (Remake: its last selected object or city centre; TODO
what centre means here). The colour mode radio is reproduced only if the match screen has those colour modes (TODO:
check); otherwise it is a deviation.

### 8.2 Widgets

Only Remake's sprites and the project's existing widgets; no new graphics. The implementer brief carries the lossless
tables of [replays-ui.md](../research/kam-remake/replays-ui.md):

- **Replays page** (section 4): title "List of savegames", bevel with the SP/MP radio, the column list (mode icon, file
  name, date, map name, time, version), minimap preview, View Replay / Try to view replay, Rename Replay, Delete
  Replay, Back to Menu, and the Delete and Rename forms. The menu already has a column list, radio, drop list and map
  preview; the mode icon sprites are not in the research (TODO).
- **Replay bar** (section 1): Panel_ReplayBar with the progress bar and its label; Panel_ReplayCtrl with Restart,
  Pause, Step, Resume, Exit, Save checkpoint here (rxGui 582-586, 592) and statistics (rxGui 669, opening the existing
  stats panel); Panel_ReplayFOW with statistics, Show fog, the colour mode label and radio, and the hand drop list.
  Which of the two panels at 320,37 shows when is not researched (TODO before the widget table is final).
- **Bar drawing** (section 2): bevel, green and blue fill, cyan peacetime line, yellow dashed marks, orange hovered
  mark, shadow lines; colours only, no sprite.
- **End panel** (section 3): Panel_PlayMore with image 556, "Replay has ended", Continue Watching, Quit to Menu; then
  the existing results page with the header "Replay ended - <map>" and Back to Menu to the Replays page.

TODO for 8.7e: confirm that rxGui 556, 582-586, 592 and 669 are in the imported GUI atlas.

## 9. Deviations needing the owner's approval

1. **Separate replay files.** Every match writes a `.krreplay` automatically; saves are not listed on the Replays page,
   and its delete confirmation cannot use Remake's text 801 ("also deletes the associated save"; replacement text TODO).
2. **Desync during playback.** An in-game panel (text 642) shown once per session with Continue and Quit, instead of a
   system dialog with Yes / Yes to all / No after each mismatch.
3. **After the end of the log** AI hands do nothing, since a replay runs no controllers. Remake's behaviour after the
   end is not researched (TODO); if its AI plays on, this is a difference.
4. **Speed after a checkpoint load** stays as set (proposed); Remake falls back to x1. Without approval, x1.
5. **No recorded speed in the clock.** Remake can show the recorded game speed; speed is not a command here, so the
   log has none.
6. **Guest replays of a loaded network match** start at the load tick.
7. **Colour mode radio**, only if the match screen lacks the modes (section 8.1).

## 10. Open questions for the owner

1. **Replay files.** Separate `.krreplay` files in `Replays/` (recommended) or, as in Remake, the saves themselves on
   the Replays page? Separate files give every finished match a replay on every machine.
2. **Who records.** Every player, guests included (recommended), or only the host? Guests hold the same log, and every
   engine studied records on every client.
3. **Seeking.** Remake's checkpoint marks within 8.7 after the thin path (recommended), or forward only (Restart and
   x10)? The gap note preferred forward only; checkpoints are cheap here and keep Remake's bar.
4. **Crash safety.** Rewrite the replay every 600 ticks (recommended), only at match end, or a streamed format?
5. **Speed after a checkpoint load.** Keep it (recommended) or Remake's reset to x1?
6. **Desync in playback.** One panel per session (recommended) or Remake's per-mismatch question?
7. **Retention.** Keep every replay until deleted (recommended, after the size check), or keep the newest N?

## 11. What the design review should pin with tests

From the original's numbers and rules:

- speeds x1, x3, x6, x10 on F5-F8 and x1 at replay start;
- Step advances exactly one tick and leaves the replay paused; Pause enabled only running, Step and Resume only paused;
- the end panel opens at exactly the recorded end tick, and Continue suppresses it for the session, including after a
  checkpoint load;
- checkpoint rule: at the start, at peacetime end, every 3000 ticks, at most 60 (the research also states "fewer than
  61"; the review settles the count), spacing raised to last tick / 58 rounded up to 300 ticks;
- bar geometry: mark x = `Round((W-2)*Max(0,v-1)/MaxValue)+2`, hover within 2% of the length, label `hh:mm:ss` at 10
  ticks per second, "current / last" while playing and "last" at the end;
- default viewpoint: the recorded hand, fog off.

Critical tests by CLAUDE.md: container version 9 round trip with the replay block and the kind; a replay of another
key is Incompatible; a recorded SP session and a recorded MP-style session replay through the driver to the stored
hash list (end to end, not only the log helper); a checkpoint load followed by playback gives the same hashes as a
straight run; a guest's replay from a loaded match starts at the load tick; scripted kills (test scenarios only,
outside the queue) are either in the log or rejected for recording, pinned by a test.

## 12. Slices

Thin end-to-end path first (8.7a-d: record, list, play at x1 from the recorded hand), then each slice deepens one
part. Sizes are `read/write` from the gap note, not yet mapped; 8.7a is a save slice and is mapped before it heads the
queue, and opus slices are doubled at the fit check.

| # | Slice | Gap items | Module | Size |
|---|---|---|---|---|
| 8.7a | Container 9: kind, replay block, hash list; tests | G2, G10 (format) | `content` | 230/150 |
| 8.7b | Write the replay at session close on every peer, with names and hashes; name, folder; measure the file size | G1, G3 (writer), G10 (record) | `game` | 340/200 |
| 8.7c | `ReplayDriver` and the replay mode of `GameSession` at x1, recorded hand and its fog, pause at the end; headless tests | G5 | `game` | 500/300 |
| 8.7d | Minimal Replays page (list, View, Back), `PlayReplay` transition, Replays button enabled | G3 (list), G4 (part) | `menu`, `game` | 250/220 |
| 8.7e | Replay bar: Restart, Pause, Step, Resume, Exit, speeds; end panel; results page and return | G6, G9 | `game`, `ui` | 450/400 |
| 8.7f | Viewpoint: hand drop list, Show fog, whole-map fog, panels of the watched hand, message stack off | G8 | `game` | 450/300 |
| 8.7g | Full Replays page: SP/MP radio, columns, row colours, Try to view, minimap, Rename and Delete forms | G4 (rest) | `menu` | 200/200 |
| 8.7h | Checkpoints, bar marks and drawing, Save checkpoint here | G7 | `game`, `ui` | 300/450 |
| 8.7i | Playback hash check with its panel; periodic rewrite every 600 ticks | G10 (playback), G1 (periodic) | `game` | 150/150 |
