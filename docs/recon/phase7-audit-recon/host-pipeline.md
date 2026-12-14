# Risk audit 2/3: match host, command pipeline, hash reporting

Scope: `35e12fc3..main` (read at `b16d9d02`, main checkout) in `src/host`, `src/net`, `src/server` and the
`src/game` code that ticks the world or issues commands (`game_session`, `match_screen` simulation phase,
`lobby_session`, `dev_guest`, `shell` match start, `fixed_step_loop`). Read-only review; nothing changed.

Verdict: **approve with fixes**. Counts: 0 blocker, 3 major, 6 minor, 3 missing critical tests.
Today's solo/loopback path is deterministic. The major findings are latent: they break once phase 8 adds a
second machine or a D above 1.

## Confirmed sound (no finding)

- Hand stamping: `Host::receive` takes the hand from the registered peer, never from the message, and drops
  terrain edits and messages from receive-only or unknown peers (`src/host/src/host.cpp:50-59`).
  Controllers go through the same scheduler (`host.cpp:74-80`). A test shows this gives the same log, save
  and hash as the direct path (`tests/content/controller_host_test.cpp:150`).
- Scheduler: keys are gap-free and keep arrival order. Held means nothing is sealed (`turn_scheduler.cpp:16-30`).
- Pause and speed never reach the sim. Speed only scales `FixedStepLoop` (`fixed_step_loop.cpp:23-45`). Pause
  drops the frame's time (`game_session.cpp:63-66`). A hold set by a tick stops the ticks still due in that
  frame (`game_session.cpp:74`).
- Hash point: the soak hashes in the `observe` slot, after `World::tick()` and before the controllers, where
  the queue is empty (`soak.cpp:171-177`, `command_loop.cpp:12-24`). The controllers only submit to the host,
  so they cannot change the world between the hash and the next tick. The test "the headless soak logs the
  same hashes twice" exists (`tests/server/soak_test.cpp:105`).
- Match start: the room draws all randomness (locations, team shuffles, colours, seed) from one
  `RandomStream` keyed by `entropy` and the state version, in a fixed order (`lobby_room.cpp:372-436`).
  Only the owner draws the entropy (`shell.cpp:528`). In a lobby match the local hand does not change the
  world: `assembleMatch` builds from the slots, and `request.hand` only picks `localHand` (`match_assembly.cpp:45-70`, `:219-226`).
- Hazards: the only hashed container on the path is `LobbySession::m_mapHashes`, and it is lookup-only
  (`lobby_session.hpp:118`). `float` (alpha) and wall-clock time (fog animation, save time) are presentation
  only (`game_session.cpp:244`, `:281-284`; `shell.cpp:682`). `Host::poll` compares pointers only for equality.
- Wire decode: every kind has strict length, trailing-byte, enum, bound and ack-count checks
  (`message.cpp:18-223`), each with a malformed-input test (`tests/net/message_test.cpp:90-343`).

## Findings

**[major] src/game/src/game_session.cpp:164-178, :67-75; src/server/src/soak.cpp:158-168.** The client end
applies every received bundle as soon as it arrives and never reads `bundle->key`. Ticks run on the local
wall clock and do not wait for the bundle of `tickCount()`. This is correct only because the in-process
host at D = 1 seals exactly key `tickCount()` inside the same `preTick`. Failure scenario, reachable today:
`TurnScheduler::setDelay(2)` (public, `turn_scheduler.hpp:48`). `sealThrough(T)` then seals keys T and T+1
and puts the intents into T+1 (`turn_scheduler.cpp:18-28`). `deliverTurns` enqueues T+1's commands before
tick T, so they run one tick early. A replay sorted by key differs. In phase 8 a delayed or early network
bundle runs its commands at a different tick on each peer (desync), and a missing bundle lets the tick run
without its commands. Design: "without bundle k it waits" (`docs/design/multiplayer.md:143-147`, collision 4
at `:166`). Fix (one implementer): add a client-side turn inbox in `host` (e.g.
`host/include/kr/host/turn_inbox.hpp`), an ordered buffer by key that refuses a duplicate key or a key
below `tickCount()`. Add `bool ready(tick)` and `take(tick)`. In `GameSession::deliverTurns`, push decoded
bundles into the inbox and enqueue only `take(m_world.tickCount())`. In `GameSession::advance`, stop the
tick loop when `!inbox.ready(tickCount())` (at D = 1 it is always ready after the seal). Use the same inbox
in `soak.cpp:158-168`. Test: see T1.

**[major] src/game/src/shell.cpp:747-753.** `--seed` overrides the room's seed for a lobby match ("--seed
still wins"). Failure scenario: in phase 8 one peer starts the game with `--seed 5` (a dev habit, also in
launch configurations). Its world differs from the others' from tick 0, and nothing notices until hash
comparison exists. The room is meant to be the only seed source (`multiplayer.md:244-245`). Fix: in
`Shell::startMatch`, apply `m_options.matchSeed` only when `request.slots.empty()` (not a lobby request).
For a lobby request, log a warning that `--seed` is ignored. To keep `--seed` for reproducing a lobby match,
pass it as the room's entropy when creating `LobbySession` (`shell.cpp:528`) instead of `drawMatchSeed()`.
Only the owner draws it, so every peer still gets the same seed through `MatchStart`.

**[major] src/net/include/kr/net/message.hpp:153-159; src/game/src/lobby_session.cpp:258-264.**
`MatchStart` carries no map hash. Each peer finds the map by name in its own catalogue. `LobbyJoin`
(`message.hpp:86-89`) carries no build label and no rules fingerprint. Failure scenario: a guest has
another version of a map with the same name, or different rules data. It reports no `MapMissing`, the
room starts, and the guest assembles a different world: a silent desync from tick 0. Collision 8
(`multiplayer.md:170`) requires the host to compare the map hash, build label and `rulesFingerprint` at join
and start. Two more gaps in the same message:
- `MatchStart` has no owner peer, so `GameSession::setViewpoint` always makes the local player the owner of
  pause and speed (`game_session.cpp:205-208`).
- `MatchStart.fightMode` is sent but ignored. `lobbyMatchRequest` takes `map->fightMode` (`lobby_session.cpp:268`).

Fix:
1. Append `std::uint32_t mapHash` and `std::uint32_t owner` to `MatchStart` (encode/decode at `message.cpp:209-223`,
   `:274-284`) and bump `kProtocolVersion` to 3.
2. Fill them in `LobbyRoom::start` (`lobby_room.cpp:438-442`) from `m_state.mapHash` and `m_state.owner`.
3. In `lobbyMatchRequest`, return none when `cachedMapHash(*map) != start.mapHash` (the function needs the
   hash lookup passed in). Update the caller at `lobby_session.cpp:356-357`.
4. Either use `start.fightMode` or drop the field.
5. Extend the round-trip tests at `tests/net/message_test.cpp:248-292`.

The build and rules check in `LobbyJoin` can be a separate phase 8 slice. Record it in `multiplayer.md` as open.

**[minor] src/game/src/game_session.cpp:198-200; src/host/src/turn_scheduler.cpp:18-28.** A second
`sealForSave()` in the same tick seals nothing: `firstOpenKey` is already `tickCount()+1`. Intents sent
between the two saves stay in the scheduler and are not in the second save. Failure scenario: paused, click
A, save 1, click B, save 2 (or an autosave followed by a quicksave in the same tick). Loading save 2 loses B,
while continuing the match runs B at T+1. This contradicts the contract at `game_session.hpp:103-107`
("only an unconditional seal makes the loaded run equal the continued one"). Fix: in
`GameSession::sealForSave`, when `m_host.scheduler().firstOpenKey() > m_world.tickCount()` and
`waiting() > 0`, log a warning naming the lost intents, and state in the header comment that only the first
save of a tick carries intents in flight. A full fix needs the save to carry sealed-ahead turns, which is the
phase 8 drained-save design (`multiplayer.md:216-220`). Add a host-level test next to
`tests/host/host_clock_test.cpp:105`.

**[minor] src/game/src/match_screen.cpp:564-567.** The terrain editor's command goes straight into the
world and bypasses the host (the host drops terrain edits on purpose). Nothing turns the editor off for lobby
matches. Failure scenario: with `--terrain-editor` in a phase 8 match, only the local world changes, so the
peers desync. Fix: in `Shell::startMatch`, set the match's `terrainEditor` input option (`shell.cpp:925`)
to false when the request came from the lobby (`!request.slots.empty()`), and log a note.

**[minor] src/game/src/shell.cpp:740-745.** The results screen's Restart for a lobby match sets
`again.seed = 0`, so each machine draws its own seed (`drawMatchSeed`). In phase 8 a per-peer restart would
diverge. The design's rematch goes back to the lobby (`multiplayer.md:262-263`). Fix: create no `restart`
transition when `!request.slots.empty()`. The lobby-reopen branch now in progress should own that route.

**[minor] src/host/src/host.cpp:109-115; src/game/src/shell.cpp:597-602.** `humanCount` counts registered
peers, but a lobby match registers only the local peer. The dev guest's location is a human hand in the
world (`lobby_session.cpp:281-284`), yet `multiplayer()` is false, so pause, speed and the hold are allowed
in a two-human world. This is harmless in phase 7, but the gate's input is not the authoritative slot list.
Fix (phase 8): `LobbyRoom::handOver` registers every human slot of `MatchStart`, and peers not connected
count as connected until they drop.

**[minor] src/server/src/soak.cpp:173-176.** The hash label is `tickCount()` after the tick, which is key k+1
for bundle k. The design's host ring is "key → hash" (`multiplayer.md:196-198`), which leaves an off-by-one
open between the peer that reports and the host that compares. Fix: in `multiplayer.md` "Hash and desync",
define the label as `tickCount()` after the tick (the soak's convention). The phase 8 hash message must use
the same label.

**[minor] src/net/src/message.cpp:131-141.** `MatchStartSlot.hand` and `.location` are not checked against
each other or against `kMaxPlayers`. A bad `MatchStart` reaches `assembleMatch`, which refuses a bad location
(`match_assembly.cpp:47-58`) but takes `hand` only as a local-hand hint. That causes no desync, only a wrong
viewpoint. Fix: in `readMatchSlot`, fail the reader when `hand != location` or `location >= sim::kMaxPlayers`,
and add a case to `tests/net/message_test.cpp:317`.

## Missing critical tests

- **T1** (for the first major finding): no test feeds bundles to a client end out of order or ahead of time.
  `scheduler_test.cpp` covers only the scheduler. Add `tests/host/turn_inbox_test.cpp`: bundles for k+1 and
  k arrive in that order; the commands are applied only at their keys; a duplicate key is refused. Add one
  run through `Host` at D = 2 whose state hash equals a run that enqueues each command at its key.
- **T2**: no test of `lobbyMatchRequest`. Add `tests/game/lobby_session_test.cpp` (or move the function to
  `content` to keep the test GL-free): one `MatchStart` turned into requests for the owner and for a guest
  gives requests equal except `hand` and `color`. Assembling both on a test MP map gives the same
  `hashState`.
- **T3** (for the first minor finding): two seals for a save in one paused tick, with an intent between
  them, at the `Host` level.

Not audited here: whether `hashState` covers every sim field (risk 1), the command codec, the menu and UI
drawing code, and the lobby-reopen branch in progress.
