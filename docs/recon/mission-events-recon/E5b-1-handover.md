# E5b-1 handover

Branch `feat/sim-event-on-attacked` (from main 8afd345). All production code, tests and the scenario of E5b-1 are
written and clang-formatted; nothing is built or run yet (the first `tools/check.ps1 -BuildDir build/e5b1` run was cut
off by a `Select-Object -First` pipe at ~645/1105, before compiling the changed files).

## Done

- sim `event_state.hpp/.cpp`: `EventFilterKind::Attacked`; `GroupHaltAction`, `GroupAttackUnitAction` (variant
  alternatives 3, 4); save visit; `isValidFilter` (None with hand = by = 0, or Attacked with hand, by < kMaxPlayers and
  hand != by); attackUnit only under Attacked; `updateEvents` snapshots `seen = m_events.size()`, binds the attacker of
  the first non-reciprocal matching `UnitAttacked` in `m_events[0, seen)`, else skips the event; halt via
  `orderGroupHalt`, attackUnit via `orderGroupAttackUnit(..., OrderSource::Mission)`.
- data `mission_events.hpp/.cpp`: `HaltAction`, `AttackUnitAction` (`"target": "attacker"` required), `EventAttacked`,
  `std::optional<EventAttacked> on` placed LAST in `MissionEvent` (so the positional `{when, actions}` initialisers in
  tests and the importer stay valid); `when` optional; `on` read/written; attackUnit without `on` refused.
- content `original_map.cpp`: `groupTileOf` and `toSimEvents` (empty `when` becomes one `Time >= 0` node, `on` mapped).
- Save: the schema world visits one event per action alternative (src/sim/src/world_save.cpp:85-98), so the
  fingerprint changes. Bumped `kWorldSaveVersion` to 89 (not 90: the history test requires contiguous rows,
  tests/sim/world_save_test.cpp `kSaveVersions[row].version == row + 1`, and S3f has not committed its v89 row yet).
  The new row in `kSaveVersions` holds a PLACEHOLDER fingerprint `0x0000'0000'0000'0000ULL`: replace it with the value
  the fingerprint test prints.
- Tests: tests/data/mission_events_test.cpp (round trip with `on`, no `when`, halt, attackUnit; refusals),
  tests/sim/world_save_test.cpp (new case: attacked filter save/load/hash and validity refusals),
  tests/data/scenarios/event_first_attack_response.json (new).
- docs/architecture: no file describes the events format or EventState; nothing to update.

## Remaining

1. `tools/check.ps1 -BuildDir build/e5b1` without piping it into `Select-Object -First` (that stops the script).
2. Fix compile issues if any. Watch: `-Wmissing-field-initializers` on positional `data::MissionEvent{when, actions}`
   initialisers now that `on` follows (if GCC warns, give the initialisers a third `{}` or `std::nullopt`).
3. Put the printed fingerprint into the v89 row.
4. Scenario margins: `responder` (one sword fighter of hand 1 at [4, 26]) must reach the box [20, 4, 29, 12] by tick
   800; the first strike comes after the order at tick 80. Widen the tick if the walk is slower; never loosen the
   `during [0, 85]` stand check or the bystander check.
5. Commit with `feat(sim): ...` scope.
