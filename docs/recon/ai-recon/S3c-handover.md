# S3c handover: remaining S3b scenarios and docs

S3b (`d7971eb`, merged in `a79f032`) shipped the classic AI attack code, controller state v4 (reads v3), the critical
unit tests and two scenarios: `ai_attack_house_from_group_by_position.json` (per-hand house metric, firing on cycle
tick 26) and `ai_attack_once_does_not_repeat.json` (once vs repeat). Spec: [s3-mapping.md](s3-mapping.md) `## 6` and
`## Addendum`.

**Facts settled in S3b.** The per-hand house metric uses `House::x/y`, which is Remake's `fPosition`, not the entrance
tile (Remake `KM_HouseCollection.pas:314`, `KM_Houses.pas:59,67`); they differ for houses with a non-zero entrance
offset (sawmill, store and others). Across hands units are compared by integer tile, not Remake's `PositionF`. Targets
go through `forEachKnownEnemy*` with the S3f knowledge flag, so the AI ignores fog.

**Left to do.**
- Scenarios from mapping `## 6`: 1 `ai_attack_fires_at_counter` (counter N, back line marches, front line holds),
  2 `ai_attack_takeall_whole_groups`, 3 the remaining target kinds (unit, house from start position, custom position:
  house, unit, empty tile walk), 5 a once-attack with no target is consumed.
- `tests/data/scenarios/README.md`: rows for `players[].ai.attacks` (key added in S3a, undocumented).
- ADR-0030: `:75` "setup and state versions" and the State section must say controller state v4 (fired flags). Only
  a brief may change an ADR's status; this is a factual line under `docs/documents.md` ADR rules (frozen ADR: a
  "Changed by" line or the architecture doc, whichever the rules require).
