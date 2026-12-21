# Phase 8 risk audit, risk 1: every `sim` state field saved and hashed (round 2)

Scope: `git diff 8c044cfc main -- src/sim src/save tests/sim` (`src/save` does not exist; the save container is
`src/content/src/save_file.cpp`), plus the MP save paths that store or check sim state: `src/content/*/save_file.*`,
`src/host/src/start_snapshot_wire.cpp`, `src/host/src/turn_save.cpp`, `src/game/src/shell.cpp` (`currentSave`),
`src/server/src/server_match.cpp` (`save`). Not audited: the rest of the 15k-line diff (menu, ui, net transport,
lobby, beacon, LAN), and determinism hazards (covered by `sim-determinism.md`).

Verdict: **approve with fixes** — 0 blocker, 0 major, 2 minor. No sim state field is unsaved, unhashed or
uninitialised.

## Sim state inventory (changes since 8c044cfc)

| State | Where | Saved / loaded | Hashed | Initialised | Load validation |
|---|---|---|---|---|---|
| `World::m_absentHands` (new) | `world.hpp:1549` | `world_save.cpp:279` in `visitFields` | yes: `hashState` runs the same `visit` with `HashArchive` (`world_save.cpp:574-577`) | `= 0` in-class | bits past `kAllHands` rejected (`:280`); bit on a non-Human hand rejected (`:282-285`), controllers are read earlier (`:169`) |
| `m_outcomes` (now also set by `Surrender`) | unchanged field | `world_save.cpp:259-261` | yes | `{}` | `<= Lost` |
| Lost-hand command refusal (`world.cpp:1012-1021`) | derived from `m_outcomes` | n/a | n/a | n/a | n/a |
| `HandLeft` | no state: emits `HandDropped` only (`goal.cpp:181-185`) | n/a | n/a | n/a | n/a |
| New commands `HandLeft`, `Surrender`, `HandAbsent` in the pending queue | `command_visit.hpp:153-158` | yes (queue is part of the world save) | yes | defaults `0` | codec round-trip test covers all three |

Versions: `kWorldSaveVersion` 91 -> 94 with fingerprints 92, 93, 94 recorded in `tests/sim/world_save_test.cpp:382-384`
(the schema-fingerprint version test catches a missed bump). `loadWorld` accepts only the current version
(`world_save.cpp:35-37`, UnsupportedVersion otherwise) — intended, "older ones have no loader yet". Container
`kSaveContainerVersion` 8 -> 9 for `SaveNetMatch`; a v8 file is `Incompatible` (`save_file.cpp:418-420`) — intended.
`net::kProtocolVersion` bumped (6 -> 18), so peers of older builds cannot exchange the new commands.

State outside `sim` the lockstep relies on (checked, not sim state, correctly outside the hash):
- Departed hands: `GameSession::m_departedHands` / `ServerMatch::m_departed`, derived from the deterministic
  `HandDropped` event, so host and guest agree; stored in the save only as `SaveNetHand::inMatch`.
- Speed: host/game only; saved as `SaveNetMatch::speedTenths` (see finding 2).
- Pause, desync flag, waited hands: presentation/host state, not saved, not hashed — correct.
- Host-only commands: `HandLeft` and `HandAbsent` are in `host::isHostOnly` (`host.cpp:13-19`), so a guest cannot
  forge an absent opponent; `Surrender` carries no target and is stamped with the sender's hand.

## MP save content

Host save (`shell.cpp:1556-1583`, dedicated server `server_match.cpp:286-321`): world blob (with the pending queue
after `sealForSave`), command log, controllers, sealed-ahead and waiting turns (`SavedTurns`), and `SaveNetMatch`:
map key and hash, start speed, `stateHash` of the same world, one row per human slot (`inMatch` = Playing and not
departed) plus the template's rows of saved hands nobody took at a resume (`shell.cpp:1398,1762`,
`server_match.cpp:96`). `localHand` is `kNoHand` in header and session, checked to agree (`save_file.cpp:303-308`).

Guest save: same `currentSave`; `sealForSave` only queues the due turn if the inbox holds it; `saveGuestTurns`
(`turn_save.cpp:32-50`) keeps the contiguous turns after T with the MatchStart's D. A guest without turn T saves the
world as is and the resumed match runs T with no commands — documented in `turn_save.hpp` and tested
(`tests/game/match_pacer_test.cpp:783`); a fidelity loss of at most one turn, not a desync.

Hash on resume: `loadSavedMatchStart` passes the stored `stateHash` into `content::loadStartSnapshot`, which refuses
the save on `HashMismatch` (`start_snapshot.cpp:58`); guests check the same hash on the wire snapshot. Both writers
hash after `sealForSave`/turn take-in and after `saveWorld` of the same world, so the stored hash is that of the
stored world. `HandAbsent` for untaken saved hands is submitted after the turn restore (`start_snapshot_wire.cpp:176-179`)
so every peer runs it in the same later turn. Covered by `tests/server/lobby_server_test.cpp:890` and `:958` (both
`[kam]`, skipped without game data) and `tests/game/match_pacer_test.cpp:440,737`.

## Findings

### 1. [minor] A `HandLeft` already sealed or waiting at the save tick fires after the resume, also for a returning player

- Where: `src/host/src/host.cpp:285` submits `HandLeft{hand}` to the scheduler, so it runs D ticks later; the save
  keeps it in `SavedTurns` (sealed or waiting); `src/host/src/start_snapshot_wire.cpp:162-173` restores those turns
  unfiltered and sends them to guests as `wire.turns`; `src/game/src/shell.cpp:1577-1578` and
  `src/server/src/server_match.cpp:315-316` compute `inMatch` from the departed bit, which is not yet set.
- Scenario: D = 3; player B is finally dropped at tick T-1, the host seals `HandLeft{B}` into turn T+2; a save happens
  at T (autosave, manual save, or a return vote). The save says B `inMatch = true`. At the resume B rejoins and takes
  hand B. At T+2 every machine runs the restored `HandLeft{B}`: all players see "B left" (`match_screen.cpp:840`),
  `m_departedHands[B]` is set, and the next save marks B `inMatch = false` although B is playing. Deterministic on all
  machines, so no desync and no outcome change (`HandLeft` touches no world state), but wrong notices and save metadata.
  The window is D ticks (up to 32, about 3 s) after a final drop, so rare.
- Fix: in `loadSavedMatchStart`, after `restoreTurns`, remove `HandLeft{h}` for every `h` taken by a Human slot in
  `start` from both the restored scheduler's waiting commands and the inbox bundles before `wire.turns` is built
  (lines 162-173), so host and guests drop the same commands; alternatively at save time set `inMatch = false` for a
  hand with a pending `HandLeft` in `savedTurns()` (shell.cpp:1577, server_match.cpp:315) and accept the late notice.

### 2. [minor, uncertain: intended?] An MP save stores the lobby's start speed, not the current speed

- Where: `src/game/src/shell.cpp:1565` and `src/server/src/server_match.cpp:303` write `start->speedTenths` /
  `m_start.speedTenths`; the live speed is `GameSession::speed()` / the host's `setSpeed` (`game_session.hpp:126,131`).
- Scenario: a match starts at x1, the host raises speed to x2 via `requestSpeed`; a save and resume restarts at x1,
  and the resumed lobby shows x1 (`lobby_room.cpp:136`). Pacing only: not sim state, no hash effect.
- Fix: if the resume should keep the live speed, write `session.speed()` (shell.cpp:1565) and the host's current speed
  (server_match.cpp:303); otherwise state in the `SaveNetMatch::speedTenths` comment that it is the start speed.

## Out of scope, noted

- `World::updateGoals` (`goal.cpp:149-153`) treats a whole goal tree as satisfied when any Count/Outcome node names an
  absent other hand, so a scenario goal `All(Lost(h1), Lost(h2))` holds with only h1 absent. Mission goals built in
  `world_assembly.cpp:104-115` name a single other hand, so real missions are unaffected; only hand-written scenario
  trees could hit it. Documented in `world.hpp` `handAbsent`; a design choice, not a state-field defect.
- The new `command.hpp:265` comment cites `docs/design/multiplayer.md`, against the comment rules in CLAUDE.md
  (no document references). Minor style, not part of risk 1.

## Missing critical tests

1. MP resume with a `HandLeft` in the saved sealed or waiting turns and the departed player retaking the hand: no
   `HandDropped` for that hand after the resume (or `inMatch = false` at save, per the fix chosen), host and guest
   hashes equal. Only if finding 1 is fixed.
2. A non-`[kam]` resume of a saved match with an absent hand through `loadSavedMatchStart` on host and a guest, hashes
   compared for some ticks after `HandAbsent` runs. Today's end-to-end coverage (`lobby_server_test.cpp:890,958`) is
   `[kam][slow]` and skips without the game data, so a CI run without data proves nothing here.
3. Optional, parser bounds: a world blob with an absent bit on an AI hand or past `kMaxPlayers` fails `loadWorld`
   (`world_save.cpp:280-285`). Low value: MP loads are also hash-checked.
