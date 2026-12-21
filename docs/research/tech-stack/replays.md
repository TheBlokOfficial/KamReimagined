# Replays: engine practice and project gap

Stage 8.7 input. Part A (Remake) is in [../kam-remake/replays.md](../kam-remake/replays.md). Part B below was researched
on the web on 2026-12-19. Source quality is mixed: several wiki sites blocked fetching, so some items rest on search
summaries and are marked "unverified".

## B. Mature engines (web)

### OpenRA (open source; verified from source)

- Layout: `.orarep` is a flat sequence of records `int32 clientId, int32 length, bytes`. The payload starts with an
  `int32` frame number. Metadata (`ReplayMetadata`, incl. game info and end time) is appended AFTER the packet records;
  the reader stops when it reads the metadata start marker in the clientId slot. No separate header.
  Source: [ReplayRecorder.cs](https://github.com/OpenRA/OpenRA/blob/bleed/OpenRA.Game/Network/ReplayRecorder.cs),
  [ReplayConnection.cs](https://github.com/OpenRA/OpenRA/blob/bleed/OpenRA.Game/Network/ReplayConnection.cs).
- Start state: no snapshot. Lobby settings (map, options, seed) travel as frame-0 orders (`SyncInfo`, `StartGame`); the
  map is referenced by id. Packets before `StartGame` are buffered in memory and written first.
- Recording is the network stream itself: the recorder is a connection wrapper, so orders, sync hashes and chat are
  ordinary packets in the same stream. Files go in `Replays/<mod id>/<mod version>/`.
- Versions: the reader has no explicit version check (only `IsValid` after `StartGame`); compatibility is by folder
  per mod version. Same build is the practical rule.
- Seeking and speed: playback is a fake connection that releases a chunk when its frame <= `NetFrameNumber +
  orderLatency`; speed comes from the lobby `gamespeed` option (the replay-viewer speed and pause controls are in the
  game UI, not in this file).
- Desync: sync hashes recorded in the stream are fed to `ReceiveSync` on playback, so a mismatch is detected during
  replay.

### 0 A.D. / Pyrogenesis (open source; verified from source)

- Layout: a directory per replay: `commands.txt` plus `metadata.json` (written at the end from the GUI's
  `GetReplayMetadata`). Text format: first line `start <JSON game attributes>` (map, settings, seed, timestamp,
  `engine_serialization_version`, mod list with versions); then per turn `turn <n> <turnLength>`, `cmd <player> <JSON>`,
  `end`; flushed every turn. Source:
  [Replay.cpp](https://sources.debian.org/src/0ad/0.28.0-3/source/ps/Replay.cpp).
- Start state: attributes only (map + seed), no snapshot.
- Hashes: `hash <hex>` (full) and `hash-quick <hex>` lines in the log; on playback `TestHash` recomputes and prints
  ok/MISMATCH, enabled by test flags (used by the developers for regression checking).
- Versions: the mod list is checked and a mismatch is only a warning; the serialization version is written but no
  playback check was visible. Replays are kept in a per-version folder (forum report, unverified).
- Seeking and speed: playback is fast-forward only. A GUI session panel with pause, speed and rewind is still an open
  backlog ticket ([#3261](https://trac.wildfiregames.com/ticket/3261)); rewinding exists only as a developer
  "Timewarp" debug tool (via simulation snapshots, per the same ticket thread).
- Observer: the design goal is a view from any player's perspective and a changeable speed
  ([ticket #9](https://trac.wildfiregames.com/ticket/9)).

### Spring / Recoil (open source; header verified, rest from search summaries)

- Layout (`.sdfz`, gzip): header `DemoFileHeader` (magic "spring demofile", version 5, `headerSize` as minor version,
  engine `versionString`, 16-byte `gameID`, unix time, game seconds, wall-clock seconds, sizes of the following
  chunks), then the start script (full game setup text: map, mod, options, seed), then the demo stream, then player
  and team statistics. Stream = chunks of `{float gameTime, int length}` + raw network messages, so chat, commands
  and sync data are all in it; a crashed file has `demoStreamSize = 0` and runs to EOF. Source:
  [demofile.h](https://raw.githubusercontent.com/beyond-all-reason/spring/master/rts/System/LoadSave/demofile.h).
- Versions: replays are only playable on the same engine version (strict `versionString` match);
  [Spring_Replays wiki](https://springrts.com/wiki/Spring_Replays) (via search summary).
- Seeking: forward only. `/skip n`, `/skip +n`, `/skip f n` fast-forward by re-simulating; backward jump is stated
  impossible (forum threads, old, unverified). Speed changes with keypad +/-.
- Observer: a replay joins as a spectator; the view can be switched to any team and fog of all (spectator commands).

### StarCraft II (closed; third-party documented)

- Layout: MPQ archive `.SC2Replay` with separate streams: `replay.details` (map, players), `replay.initData`,
  `replay.game.events` (commands), `replay.message.events` (chat), `replay.tracker.events` (state statistics for
  analysis, not needed by playback). Header holds a signature and the base build. Source:
  [Blizzard/s2protocol](https://github.com/Blizzard/s2protocol), [icza/s2prot](https://pkg.go.dev/github.com/icza/s2prot).
- Versions: the decoder is selected by base build (one protocol module per build), but the game itself plays older
  replays by shipping old game logic builds (client downloads the matching build; unverified here).
- Start state: map reference + player setup; no snapshot.

### Age of Empires II DE (closed; third-party documented)

- Layout: header = snapshot of the initial game state (map, players, settings), body = list of player actions the game
  applies according to the rules. Source: [aoc-mgz](https://github.com/happyleavesaoc/aoc-mgz).
- Versions: replays break across patches. The forum has repeated threads "all recorded games before update X give an
  out-of-sync error" and "recorded game from the same version goes out of sync"
  ([example](https://forums.ageofempires.com/t/all-recorded-games-before-update-46295-give-out-of-sync-error/121659)).
  Format changes also break third-party parsers (the full body parser is not supported after DE 26.21).
- Seeking and observers: the DE viewer has speed control and a jump with re-simulation; perspective can switch between
  players (forum "AGE 2 DE Replay Controls", unverified in detail).

### Comparison

| Engine | Container | Start state | Command framing | Versions | Seeking | Desync check in replay | Chat |
|---|---|---|---|---|---|---|---|
| OpenRA | binary records, metadata appended | lobby orders, map id | `clientId,len,frame+data` | per-mod-version folder, no check | forward (release gate) | sync hashes in stream | in stream |
| 0 A.D. | text dir + JSON | attributes (map, seed) | `turn/cmd/end` per turn | warning on mods | forward only, no UI | `hash` lines | via cmds |
| Spring | binary header + gzip stream | start script | timed chunks of net messages | strict same build | fast-forward `/skip` | in stream | in stream |
| SC2 | MPQ with streams | map + setup | `game.events` | per-build protocol | re-simulation with jump | none known | `message.events` |
| AoE2 DE | binary header + body | header snapshot | action list | breaks per patch | jump + speed | out-of-sync error stops it | in recording |

No source gave size per hour. Estimated from the framing: Spring and OpenRA store raw network messages, 0 A.D. text
JSON; all are small (command streams, tens of KB per hour; unverified, no measurement found).

### Takeaways

1. The consensus is start state by reference plus an ordered command stream; none of the open engines keeps keyframes.
   The project's "start snapshot + command bundles" is the stronger variant (no dependence on the map file) and costs
   nothing extra.
2. Same-build-only is the norm (Spring strict, OpenRA per-folder, 0 A.D. warns). Write the build id in the header,
   refuse on mismatch with a clear message, and do not write migrations.
3. Seeking is forward-only everywhere (fast-forward by re-simulation, `/skip`); backward needs a snapshot. Because the
   container already has start snapshots, a cheap rewind is possible by restoring a periodic snapshot (for example
   every N minutes) and re-simulating, but it is optional.
4. Embed periodic state hashes in the stream (OpenRA, 0 A.D., Widelands do) so a replay itself detects divergence and
   doubles as a determinism regression test; AoE2's field reports show what happens without it.
5. Keep chat and observer info out of the sim command stream, or at least mark them as non-state; replay viewers
   (Spring) switch perspective and fog freely, which needs only that the sim computes full state independent of the
   viewing player.

## C. Project gap

See [../../recon/replays-recon/8.7-replay-gap.md](../../recon/replays-recon/8.7-replay-gap.md).
