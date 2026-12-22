# ADR-0059: Mining reveals the ground under a deposit

- **Status:** Accepted (2026-12-22)
- **Date:** 2026-12-22
- **Decided by:** user (owner, 2026-12-22)

## Context
- A map keeps the ground kind and height under every mountain ([ADR-0058](0058-ground-under-every-mountain.md)), but how
  mining gets there was open ([ADR-0055](0055-own-map-format.md)).
- Flattening as in Remake ends in a shape that depends on the hit order, so a map cannot author it.

## Decision
- **A mined stone mountain sinks hit by hit to the height of the ground under it** (`target`), by the "Mining shape"
  rule of [map-format.md](../design/map-format.md#sim-layers).
- **Mined coal shows the ground under it** (`ground`). Remake maps store dirt there, so they look as before.
- **Mining coal keeps a mine place beside it,** as in the original.

## Alternatives considered
- Keeping today's flattening: its end shape depends on the hit order.
- Setting the target height only at the last unit: a full cliff that drops at once.
- Flattening and then snapping to the target: two rules and a jump.

## Consequences
- The map author sets the terrain a mined deposit leaves behind.
- A stone mountain's shape during and after mining differs somewhat from Remake, also on Remake maps
  ([deviations](../design/deviations.md#d114)).
- Built by slice F6 of [map-format.md](../design/map-format.md#slices).
