# ADR-0058: A map keeps the ground under every mountain

- **Status:** Accepted (2026-12-22)
- **Date:** 2026-12-22
- **Decided by:** user (owner, 2026-12-22)

## Context
- [ADR-0055](0055-own-map-format.md) gives `ground` and `target` a meaning only at vertices touching stone or coal, the
  ones mining reads. Under iron, gold and barren rock they would only repeat the visible surface.
- The generator makes the ground and the mountains as separate layers, and the editor should be able to take a mountain
  away or change its type.

## Decision
- **`ground` and `target` hold the ground kind and height under every mountain**, whatever its type. `height` stays the
  visible, final height, so the mountain's own height is `height - target`.
- **A match still reads them only where stone or coal is mined.** Iron and gold mountains stay as they are.
- **Remake maps** say nothing about the ground under other mountains, so there both repeat the visible surface.

## Alternatives considered
- Storing the mountain's height apart and adding it up at load: two numbers for the one height that the simulation and
  the renderer read, and the sum has to be clamped in every reader.
- Keeping the separation inside the generator only: it is lost once the map is saved, and the editor cannot use it.

## Consequences
- No new layer and no extra memory: both arrays already cover the whole map.
- The editor's kind and height brushes must know whether a vertex belongs to a mountain.
- Coal is not a mountain: the editor keeps the ground kind under it and `target` equal to `height`.
- The editor offers no way to take a mountain away to show the ground stored under it (owner, 2026-12-22); the stored
  ground serves mining and the generator.