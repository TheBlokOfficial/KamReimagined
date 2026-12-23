# ADR-0063: Starting deposits are planned as scenes with the landscape

- **Status:** Proposed
- **Date:** 2026-12-23
- **Decided by:** awaiting the owner's word; drawn up from the owner's wishes for a scene

## Context

The generator fits each player's deposits into finished terrain, so they look like stickers: coal lies 8 walking tiles
from the mine sites against 1-2 on hand-made maps ([measurement](../recon/generator-recon/coal-scenes.md)). Detail:
[generator-scenes.md](../design/generator-scenes.md).

## Decision

**A home's deposits and the landscape round them are one scene**, planned before terrain. The mines come first, in a
range that runs there anyway or in a mountain made for the player; the coal follows its host, first of all that
mountain, as a ribbon on earth within walking reach of the mines; rivers and ridges keep off the ground the scene claims.

**Every home gets the same coal** whatever its form; the number and size of fields follow from the ground.

**The conditions of play win over the look:** a scene gives up accent, added rock and shape before it gives up quota,
distance to the mines, mine sites or openings.

## Alternatives considered

- Dress the deposits with rock, earth and trees after laying them → the rock looks pasted on, with no tie to the large
  forms.
- Draw many scenes and keep the best by a score → no measure matches the eye.
- Fixed scene types, or a fixed split of the coal into fields → a template on every home, against the
  [guiding idea](../design/generator-idea.md).

## Consequences

- Coal and relief read as one; a mountain's shape becomes part of its scene.
- [ADR-0061](0061-map-generator.md): barriers are no longer settled before the deposits, which now constrain their
  course.
- [ADR-0062](0062-generator-composition-sketch.md): the sketch stays; scenes replace the coal scenes its design note
  planned.
- Acceptance counts coal per home on foot and checks that every opening is reached.
- Every map changes for a given seed. The work is sliced in the design note.
