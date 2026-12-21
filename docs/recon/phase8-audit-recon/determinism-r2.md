# Risk audit phase 8, risk 2: determinism hazards in the lockstep path

Scope: `git diff 8c044cfc..main -- src`, only code that decides which commands run on which tick and what state
peers compute: `sim` (HandLeft, Surrender, HandAbsent, Lost-hand refusal), `Host` (gate, seal, ring, rebind,
adaptive D, pause, speed, hash compare, vote), `TurnScheduler`/`TurnInbox`, `MatchPacer`, `GameSession`,
`PeerRouter` (match phase, rejoin), `ServerMatch`/`LobbyServer` (match step, save on vote), `turn_save`,
`start_snapshot_wire` (MP resume) and `guest_start`. Prior reports (turn-gate.md, sim-determinism.md,
ext-tool-review-8.8-8.9a.md) were not redone. Read-only; no build or test run.

Verdict: **approve with fixes**: 0 blocker, 0 major, 2 minor. Plus 2 notes and 3 missing tests.

## What holds (verified, no finding)

- Sim additions are deterministic. `HandLeft`, `Surrender` and `HandAbsent` go through the command codec
  (`command_visit.hpp`), are applied inside `World::tick` in queue order, and touch only `m_outcomes`,
  `m_events` and the new `m_absentHands` bitmask, which `visitFields` saves, loads, checks and hashes
  (`world_save.cpp:279-285`, `hashState` uses the same visit). `namesHand` shifts by `node.hand`, which
  `isValidCondition` bounds to `< kMaxPlayers` (`goal.cpp:54`), so no UB shift. The Lost-hand refusal
  (`world.cpp:1012-1021`) runs at execution, so every peer drops the same commands whatever its UI let through.
- No `float`/`double`, hashed-container iteration, address ordering or wall-clock value reaches the world or a
  turn key in `src/host` or `src/server/src/server_match.cpp`. Wall clock and RTT choose only D (`Host::adjustDelay`),
  the pacing rate (`TickClock`, `FixedLoop`), vote expiry and drop timers; none of these is seen by the world.
- Speed and pause cannot desync: speed only converts real time to ticks; a pause holds the scheduler, so the host
  seals nothing and guests stall on the missing turn (`host.cpp:393-409`, `turn_scheduler.cpp:16-30`).
  `sealNow` for a save seals the same turns `seal` would, and every peer receives them.
- Adaptive D needs no agreement: only the host seals and every bundle carries its key; when D grows the waiting
  intents go into the last new key, when it shrinks nothing is sealed until the tick catches up
  (`turn_scheduler.cpp:16-30`). Ring cap `2*kMaxInputDelay+1` covers the largest legitimate gap (2D).
- Reconnect: Away slots stay in the gate and keep the ring at their `ticksDone`; `rebind` accepts only
  `[ringLowKey, firstOpenKey]`; resent turns already held are refused by `TurnInbox::push`; resent intents are
  only those above `lastIntentSeq`, and intents still arriving on a retired old link are dropped by
  `findPeer(old) == nullptr` after the rebind (`host.cpp:71`), so no intent is sealed twice.
- Lost/absent hands: `HandLeft` (from `peerLost`) and `HandAbsent` (from `loadSavedMatchStart`) are submitted
  with `kNoHand` to the scheduler and reach every peer in one sealed turn; peers cannot forge them
  (`isHostOnly`, `host.cpp:13-19, 100`).
- MP resume: host (`shell.cpp:1696-1723`), dedicated server (`server_match.cpp:73-109`) and guests
  (`guest_start.cpp:53-73`) all build the world with `loadStartSnapshot`, which checks the saved state hash; the
  restored host inbox and the snapshot's turns are the same bundles; neither host nor server reruns the
  controllers' start pass on a resume. Host and dedicated-server match loops are equivalent (seal, receive,
  gate, tick, controllers, adjustDelay at `tick % 40`).
- Stale turns across matches: `RemoteLobby` clears buffered bundles on `MatchStart` and `ReturnToLobby`
  (`remote_lobby.cpp:220, 247`), closing the trap noted in turn-gate.md.

## Findings

**[minor] src/game/src/guest_start.cpp:63-64 with src/host/src/start_snapshot_wire.cpp:162-173 and
src/host/src/turn_save.cpp:32-49: a guest save at tick 0 without a turn ahead resumes into a permanent stall.**
Defect: the guest decides whether the snapshot is a resumed one from `tick != 0 || !turns.empty() || D == 1`.
The host side (`restoreTurns`) always starts a resumed match's inbox at `tick + 1` and its scheduler at
`tick + 1 + sealedAhead`. A guest save written by `saveGuestTurns` at tick 0 when the guest held no turn for
key 1 (for example the link-lost autosave, `shell.cpp:1229-1234`, firing before the first bundles arrived) has
`sealedAhead = 0`, no sealed turns and the MatchStart D (>= 2).
Failure: a player hosts the match on from that file. The host's inbox starts at 1 and its scheduler never seals
key 0; each guest builds `TurnInbox(0)` and waits for key 0 forever. The host runs D ticks, then the gate holds it
on the guests; nobody desyncs, but the match never moves and the guests are eventually dropped. If the guest had
taken turn 0 into its world before saving, the same mismatch would also make a guest run key 0 twice if it ever
arrived. Existing test `match_pacer_test.cpp:782-799` covers this save only at tick 5.
Fix: make the start key explicit instead of inferring it: add the first inbox key (or a `resumed` flag) to
`net::MatchSnapshot` (protocol bump, in `message.hpp/.cpp`), set it in `loadSavedMatchStart` to `tick + 1`, and
use it in `guest_start.cpp:63-64`. Without a protocol bump: in `loadSavedMatchStart`, when `tick == 0 &&
turns.sealedAhead == 0 && turns.delay > 1`, return `corrupt` (refuse the save).

**[minor] src/game/src/player_intents.hpp:42 with src/host/src/host.cpp:251: after a guest saved and then lost
its link, its rejoin reports one tick more than it ran.**
Defect: `sealForSave` on a guest (`game_session.cpp:265-271`) takes turn T into the world early, so
`inbox.nextKey()` is T + 1 while `tickCount()` is T. The link-lost autosave runs exactly before a reconnect, and
the Rejoin's `nextKey` and the `TickDone{nextKey}` that `resume` sends are both taken from `nextKey()`. `rebind`
then raises the slot's `ticksDone` to T + 1.
Failure: the host may run D + 1 ticks ahead of that guest instead of D. No desync and no lost turn (the ring
bound 2D + 1 still holds, and the guest already holds turn T), but the gate invariant that
`match_pacer_test.cpp:126` asserts ("the host never outruns") is broken on this path, and any later code that
trusts `ticksDone` as "ticks run" inherits the off-by-one.
Fix: report the world's tick, not the inbox key: pass `m_world.tickCount()` to `PlayerIntents::resume` for the
`TickDone` (`game_session.cpp:242-245`), keep `nextKey()` only for the Rejoin request, and fix the comment at
`player_intents.hpp:41`.

## Notes (not determinism, verify intent)

- `src/host/src/host.cpp:399-400`: the Results pause gate counts the host's own peer. With the host defeated and
  one guest still Playing, `humanCount(&world) == 1`, so the host opening statistics holds the scheduler and
  freezes that guest's live match. No desync; uncertain whether intended (the header says "reading statistics
  never freezes a live match").
- `src/game/src/game_session.cpp:275-276`: a guest's save records the MatchStart D, not the adaptive D the host
  uses at that moment. No state effect (the resumed match re-adjusts D after 40 ticks), only a stale value in the
  file.

## Missing critical tests (determinism)

1. Guest save at tick 0 resumed with one more guest: host and guest reach tick 50 with equal state hashes
   (would fail today, finding 1). Place: extend `tests/game/match_pacer_test.cpp:737` with a tick-0 save whose
   guest holds no turn.
2. Resumed save with an absent hand on the dedicated server: after the `HandAbsent` tick, server and guest hashes
   stay equal for 100 ticks (`rig.matchingHashes`), and `handAbsent(hand)` is true on both. Place: extend
   `tests/server/lobby_server_test.cpp:890`, which today checks only the next save's rows.
3. Rejoin right after a guest autosave (link-lost path): host and guest equal hashes for 100 ticks after the
   rejoin, and the host never more than D ticks ahead of the guest. Place: `tests/content/host_rejoin_run_test.cpp`
   beside the case at :257.

## Not checked

Render, menu and UI code; ENet internals; lobby setup and save-list validation (covered by
ext-tool-review-8.8-8.9a.md); build and test suites were not run.
