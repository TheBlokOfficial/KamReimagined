# Jam meter

Part of the movement architecture (see `docs/architecture/movement/`). Code: `jam_meter.hpp`, `jam_meter.cpp`;
`World::jamAt`, `World::addJam`, `World::walkAside`, `World::getOutOfTheWay` in `unit_interaction.cpp`; saved in
`world_save.cpp`. Values are in the `jam` and `outOfTheWay` sections of `assets_src/units/movement.json`
([data-files.md](../data-files.md)).

## What it does

`JamMeter` keeps one byte per terrain tile: the recent pushes on it. `getOutOfTheWay`
([push-exchange-dodge.md](push-exchange-dodge.md)) subtracts it from a candidate tile's weight, so pushed units avoid
crowded tiles instead of ping-ponging in a narrow spot. It is the only memory the interaction rows keep between ticks
other than the walks themselves.

## Mechanism

- **Writes.** `walkAside` adds `perPush` to the tile the pushed unit leaves and the tile it goes to. `tryPush` adds
  `badExchangeJam` to the pushed unit's tile when the only option was an exchange with a pusher that had itself
  been pushed, before the walk's own `perPush`. Values clamp to `max`. A push that finds nowhere to go writes
  nothing, and animals are never pushed, so they leave no jam.
- **Reads.** `jamAt(tile)` is 0 for a tile outside the map, else the decayed value for the current tick.
- **Decay.** Remake's terrain scan removes `decay` from the tile with index `idx` in every tick `t` with
  `t mod period == idx mod period`, before that tick's units. Here the decay is lazy: a tile keeps its value and the
  number of scan passes it had seen at its last write (`m_marks`, modulo 2^16, two bytes per tile). A read subtracts
  `decay * (passes since)`, clamped at 0, which equals the eager scan's clamped subtractions, at no cost per tick.
  `passesUntil` counts passes in ticks 1..t, so a tile of phase 0 first decays in tick `period`. A write first applies
  the decay due, so its clamp sees the eager value.
- **Zero period.** A zero `period` never decays.

## Inputs and outputs

In: pushes (`addJam`) and the world tick. Out: `jamAt` in `getOutOfTheWay`'s weight. Nothing else reads it; no route
cost uses it.

## Invariants

- The meter's size equals the terrain's tile count (checked on load, `ar.check`).
- The mark wraps after 65536 periods (over 360 hours of play at 200 ticks of 100 ms per period), and reads take the
  difference modulo 2^16, so no game sees a wrong value.
- Jam is saved and hashed (`JamMeter::visit`); it is state, not a cache.

## Deviations from Remake

None numbered. Internal difference: the eager scan is replaced by value plus mark per tile (ADR-0009 point 3); the
observable values are the same.

## Gaps

- Not exposed to the UI or to an AI.
- The `JamMeter` is not recounted by `world_check`; only its size is verified on load.

## Tests

`jam_meter_test.cpp`: "The lazy JamMeter matches the eager terrain scan". `push_test.cpp` (tag `[jam]`): "A push
jams the pushed unit's tiles and the jam decays by tile phase", "The JamMeter saturates at the maximum and at zero",
"Jam lowers the chance that getOutOfTheWay picks a tile", "getOutOfTheWay reports a bad exchange only for a pusher
that was pushed", "Pushes are deterministic and survive a save and load". `interaction_test.cpp`: "A side-step jam
is deterministic and survives a save and load".
