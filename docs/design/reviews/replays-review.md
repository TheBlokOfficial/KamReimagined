# Replays design review

**Adopt with changes** for [the note](../replays.md). Three must-fix, twelve should-fix and eleven nit findings.
The recommended variants hold up: every peer records, `.krreplay` with container 9, the 600-tick rewrite,
Remake-style checkpoints, a driver with no controllers, the hash check and the V2 viewpoint. The defects are in how
the variants are specified, not in which variants were chosen. The container lives in `content`
(`src/content/include/kr/content/save_file.hpp:25`, version 8), as the note says. The 8.7a mapping is still needed
(contract "Mapping": save slice). No build or test was run for this review.

## Must-fix

1. **§5.2 lines 117-118, §7 line 153: the hash list's implicit cadence breaks every replay of a loaded match.**
   When an SP or host session loads a save, `restoreHistory` (`src/game/src/game_session.cpp:300-311`) brings back
   the tick-0 snapshot and the log, so the replay starts at tick 0. Hashes exist only from the load tick on, because
   no save stores them. Example: the player loads an autosave at tick 6000 and plays to the end. The replay then
   compares `hashes[0]` (the hash of tick 6010) at tick 10 and reports a false desync on the first check. Fix: make
   the hash list part of the history that both container-9 kinds carry (start snapshot, log, hashes), written by
   `matchSave` (`src/game/src/shell.cpp:175-191`) and restored by `restoreHistory`. Add an explicit `firstHashTick`
   so that a gap or a non-zero start is never inferred. Test: save at T, load, play on, write the replay, and play it
   through the driver with no mismatch.
2. **§3 line 48, §7 lines 148-149, §11 line 227: the speeds are wrong.** In a match, F5-F8 give x1, x1.5, x3, x10
   (deviation #79, `src/game/include/kr/game/game_speed.hpp:16-18`), not Remake's x1, x3, x6, x10. The text "as in a
   match" contradicts the numbers next to it, and the §11 pin would test Remake's set. Fix: in §7, write "F5-F8 as in a
   match (deviation #79) through `nextSpeed` with `startSpeed = kNormalSpeed`". In §11, pin x1 at replay start and
   the match set.
3. **§5.2 lines 102, 110-113: the list data is in the wrong block.** The page reads only headers (`readSaveHeader`,
   `save_file.hpp:175`; `SaveCatalog::scan`). With the multiplayer flag in the replay block, the SP/MP radio has to
   read every whole file, start snapshot included. Fix: put the kind, the multiplayer flag and the start tick in
   `SaveHeader`. `gameTicks` stays the end tick, which feeds the Time column. The replay block keeps the per-hand
   table and the hashes.

## Should-fix

4. **§1 lines 20-23 against §5.2 lines 120-122: "same build" is not enforced.** The compatibility key is the
   container version, the world version and the rules fingerprint (`save_file.cpp:353-361`). `buildId` is only the
   semver `x.y.z` (`shell.cpp:167-171`), so a sim change without a version bump shows a green row, and a yellow row
   almost never appears. Fix: store `core::build::kVersionLabel` (version plus commit, `cmake/KrBuildInfo.cmake:30`)
   in the header and show yellow on a mismatch. Reword the non-goal: another key is refused; another build with the
   same key is "Try to view", and the hash check reports any divergence.
5. **§5.2 line 116, §3 line 51, §8.2 line 189, §11 line 231: peacetime does not exist** (deviation #89, B-088).
   Drop the peacetime field, the peacetime checkpoint and the cyan line and blue fill from 8.7a and 8.7h. They come
   with B-088, read from the world, not from the replay block. A field added now would be speculative.
6. **§5.2 lines 114-115: the TODO is resolved, so drop the field.** ADR-0012 is superseded and the mode was removed;
   `src/` has no `MovementMode`.
7. **§5.1 lines 86-88: the write point is incomplete.** `closeMatch` (`shell.cpp:1254-1264`) is the common exit for
   EndMatch, Restart, in-match Load, ShowError and `returnToLobby` (`:1165-1170`). It clears `m_diagnosticBase`
   (`:1257`), which the guest header needs. Quit returns at once (`:488-489`) and window close leaves the loop
   (`:481`); neither calls `closeMatch`. Fix: write the replay at the top of `closeMatch`, guarded by "not a replay
   session and at least one tick run". Call it on Quit and after the loop ends.
8. **§5.1 lines 91-92, §9 item 6, §11 line 240: guests of loaded network matches are out of scope for 8.7.** MP
   save is 8.9 and rejoin is 8.8 (`docs/status.md:57-58`). The note also misses a hazard. A world loaded at T keeps
   its pending queue in the snapshot, and the entry of tick T logs `pendingCommands()` again (`save_file.cpp:396-400`).
   The replay would apply those commands twice. Fix: move deviation 6 and its test to 8.8/8.9. State the invariant
   "a replay start snapshot at T > 0 holds an empty pending queue; entry T holds the queue", and pin it there.
9. **§6 lines 129-135: a checkpoint load must rebuild the presentation.** A checkpoint is taken after `observe` and
   before the next `preTick`, when the replay world's queue is empty; state this. A load must rebuild the seen view,
   the fog animation, the falling trees and the terrain renderer (`game_session.cpp:187-206`, `:355-374`). Fix: load
   a checkpoint through the same path that opens the replay (a fresh replay session from the blob and the cursor), as
   Remake builds a new game object. The settings to keep (§3 line 53) go across as view state.
10. **§5.1, §12 8.7b: hashing in SP is a new cost.** `reportHash` skips SP and a host with no paced peers
   (`src/game/src/match_pacer.cpp:68`). The full hash visits the whole terrain, and its cost is unverified
   (`multiplayer.md:196-197`). At x10 it runs 10 times per second. Fix: 8.7b measures it on the largest map next to
   the file size. §2 should also say that a guest hashes always.
11. **§5.2: ADR-0024 lines 57-58 say "Any save can later be played back as a replay up to its tick".** Variant B
   drops that. Fix: the 8.7 ADR amends that sentence. Keep the driver able to open a save kind, with end tick =
   `gameTicks` and no hash check (tests use it), even though the page lists only `.krreplay`.
12. **§9 item 3: the TODO is resolved, and the deviation is real.** Remake runs every hand's AI on each replay tick
   (`KM_Game.pas:3193` `gHands.UpdateState`, `KM_Hand.pas:2123` `fAI.UpdateState`), so after the end its AI plays on.
   The Remake-consistent option is cheap. Store the end controllers in the replay (the container's existing
   `controllers` part) and restore them when the world reaches the end tick after Continue. Without divergence that
   world equals the recorded end state, so the restore is exact. Recommendation: do that (default per the contract);
   otherwise deviation 3 needs approval.
13. **§5.2 line 103: the file name.** Map names can hold characters a path cannot. Two instances on one machine (local
   MP tests) close in the same second and collide on the name and on `<name>.tmp`. Fix: sanitise the map name and
   append the local player name or hand index.
14. **§8.2 line 182: the minimap preview has no source.** A replay must not need the map file (ADR-0024), and the
   existing preview reads a `.map` (`src/menu/include/kr/menu/single_map_page.hpp:28-31,90-91`). Fix: render from
   `header.mapPath` when the file exists, else hide it. Remake's source for this preview was not researched.
15. **§11 lines 240-241: scripted kills.** Decide now that a session with a scenario driver (`shell.cpp:1574`, a test
   path) writes no replay, because `applyScriptedKills` bypasses the log (`scenario.hpp:83-100`). Pin that with the
   test.

## Nit

16. **The §8.2 TODOs are resolved.**
    - Mode icons are rxGui 657 and 658 (`KM_GUIMenuReplays.pas:399`), already used by `load_page.cpp:30-31`.
    - In a replay both panels at 320,37 are visible. Panel_ReplayFOW sits at top 37 with its children shifted:
      checkbox 32, drop list 55, label 0, radio 20. Button_ShowStatsSpec is hidden (`GI:2492-2501`).
    - The game loads the whole `GUI_a.rxx` (`src/game/src/game_ui.cpp:58`). Sprites 556 and 669 are already in use
      (`src/ui/src/halt_overlay.cpp:9`, `src/ui/include/kr/ui/stats_panel.hpp:66`), so 582-586 and 592 lie in the
      pack. Check them by eye in 8.7e.
    - The end panel and the desync panel should reuse `halt_overlay` (dim, banner 556, title, buttons).
17. **§8.1 line 166: the whole-map fog path already exists.** `buildFogVertices` shows everything for a hand it does
   not track (`src/game/include/kr/game/fog_texture.hpp:23-24`). The real work is the seen view and the panels.
   8.7c can open with fog off (the Remake default) at no extra cost.
18. **§8.1 line 173: no colour modes exist in `src/`.** The Remake default is to build the radio in 8.7f as a
   per-hand colour swap (cost not checked); otherwise deviation 7 applies.
19. **§8.1 line 172: what "centre" means on double-click.** The CENTER_SCREEN tiles
   (`src/content/include/kr/content/original_map.hpp:185-188`) are not saved. Add a start tile to the per-hand table.
   Use the viewer's last selected object of that hand, else the start tile.
20. **§5.2 line 112:** the "recorded local hand" duplicates `header.localHand`; reuse that.
21. **§3 lines 51-52 and §11 lines 231-232: the checkpoint count, settled.**
    - Remake makes an automatic checkpoint while `Count <= 60` (`KM_Game.pas:3161`), so at most 61.
    - The spacing is `ceil(max(3000, lastTick div 58) / 300) * 300` (`:3319-3326`). Tick 1 plus the periodic marks
      give at most 59 in a run to the end; the cap binds only past the end.
    - "Save checkpoint here" ignores the cap (`GI:2015-2019`; `MakeSavePoint` `:2763` skips only a tick already
      stored).
    - No checkpoint is made on the first tick after a load (`:3153`).
    - Remake's "tick 1" is our start snapshot: Restart reloads it.
    - Pin the schedule as a pure function. The byte cap of §6 also covers manual checkpoints.
22. **§11 line 233:** the bar formula is a pixel detail (CLAUDE.md "Tests"). Pin it only as a pure function, or drop
   it. Add these pins:
    - the loaded-match replay with no mismatch (1);
    - closing a replay session writes no file;
    - a file from the periodic rewrite plays to its own end tick;
    - a header-only read gives kind, MP flag and ticks (3).
23. **§12:** 8.7i mixes two topics (the playback panel and the periodic writer); split it along that seam. 8.7c at
   500/300 is below G5's 700/450 with no reason given.
24. **§1:** Remake's build menu still places marks in a replay (Changelog.txt:1628). Name it as a non-goal or as a
   row.
25. **§7:** say that sound cues follow the world and the watched hand as in a match.
26. **§9 item 2:** the panel text id 642 comes from a system dialog; check that its wording fits two buttons.

## Open questions (§10)

1. **Replay files:** separate `.krreplay` (agree). Guests and dedicated-server players have no saves, and the 8.7 ADR
   amends ADR-0024 (finding 11).
2. **Who records:** every peer (agree). In a dedicated-server match every player is a guest, so "host only" would
   give that match no replay at all.
3. **Seeking:** checkpoints (S2) within 8.7. This is the Remake default by the contract. Decide the byte cap after
   8.7b measures the blob size.
4. **Crash safety:** rewrite every 600 ticks (agree). 8.7b should also measure the write time on a guest, where a
   main-thread hitch delays the lockstep. Streaming is not worth a new layout.
5. **Speed after a checkpoint load:** Remake's x1 (default by the contract; no deviation entry needed). Keeping the
   speed is a small improvement only if the owner wants it.
6. **Desync in playback:** one panel per session (agree). After a divergence every 10-tick check fails, so a
   per-mismatch question would reopen every second.
7. **Retention:** keep everything until the player deletes it (agree). Revisit only if the 8.7b measurement makes a
   folder of hundreds of files heavy.
