# Fields

Part of the [economy architecture](../README.md). Code: `field_growth.cpp`, `world_fields.cpp`. Rules: `FieldStage` table
of `map_objects.json`. The construction side is [roads-and-fields.md](../construction/roads-and-fields.md).

## State

`m_fields` is a sorted registry of `FieldEntry` (tile, kind corn or wine, `age` 0..255, `stubble`); `m_fieldWheel` buckets
growing entries by `tile % kFieldGrowthPeriod`, derived on load (`rebuildFieldWheel`). Ground tile and crop object derive
from age through `fieldStageIndex`; the registry is the single source and the crop object is output. The `TerrainDirty`
mask `Field` tells render and fog.

## Mechanisms

- `growFields` (phase 5, right after trees, before units) visits the current bucket, adds 1 to age, jumps to 255 at the
  kind's `ripenAt`, swaps the crop object at a stage change and drops a ripe entry (or one the registry no longer holds as
  growing). Age 0 and stubble do not grow.
- `placeField` is the one writer: validates stage and object rules, writes object and registry, enqueues growth; writes are
  journalled in `m_fieldWrites` for fog memory. Writers: farm and vineyard effects ([work-cycle.md](work-cycle.md); cut
  leaves age 0 with stubble, sow sets 1, grapes reset to 1) and construction (age 0 corn, 1 wine).
- `insertMissionField` imports a mission stage as the stage's first age plus a stateless draw (domain Terrain, subject the
  tile), so one stage ripens scattered; a ripe stage imports as 255.

## Inputs and outputs

In: farm and vineyard effects, construction, mission import. Out: crop objects, `TerrainDirty` field mask, fog journal.

## Invariants

`fieldAllowed` per registry entry on load; ascending tile order; the wheel is derived, not saved. No terrain write follows
the passability update of the tick ([sim.md](../../sim.md) "Terrain after step 13").

## Deviations from Remake

#36 (a ripe mission field is ripe at once, age 255). Internal: the field wheel; sow re-checks the registry before writing.

## Gaps

`kFieldGrowthPeriod` is a code constant. `TileSurroundings::cropField` is not fed from the registry (wolves cross fields);
registry and crop objects stay a double source until the G3 unification (ADR-0018 point 10). No `world_check` function
covers fields.

## Tests

`field_task_test`; scenarios `field_corn_growth`, `field_wine_growth`. Not covered: ripening of imported mission fields,
farm and vineyard trips.
