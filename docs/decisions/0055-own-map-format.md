# ADR-0055: Own map format and the terrain layers `ground` and `target`

- **Status:** Accepted (2026-12-22)
- **Changed by:** ADR-0058
- **Date:** 2026-12-22
- **Decided by:** orchestrator; storing the two layers in the simulation was decided by the user (2026-12-21)

## Context
- The editor and the generator need a format they can write and extend. Remake's `.map` and `.dat` mean two writers,
  at most 256 vertices a side and an integer-only script.
- Remake maps must keep playing, on one path with our own.
- Mining has to reveal a shape the author set: the ground under a deposit and the heights left once a mountain is gone.
- Design, format, API and tests: [map-format.md](../design/map-format.md).

## Decision
- **A map is a folder** with `<name>.krmap` (JSON: texts, flags, locations, entities) and `<name>.krlayers` (binary,
  zlib-compressed terrain layers). One `formatVersion` covers the pair. Readers accept older versions; unknown content
  is an error; input is bounded and validated, because maps come from other people.
- **One path in the game.** Both formats load into `OriginalMap`, the one input of `buildWorld`. Remake maps play as
  they are; the editor saves a copy in our format. No writer for Remake's formats.
- **`ground` and `target` are stored per vertex** in the simulation state, saved and hashed. They mean something only at
  vertices touching a stone or coal tile. Remake maps get both once, at load, from one scratch run of today's mining
  rule.
- **Mine sites come from one corner rule in `content`**, used by the importer and called by the editor and generator
  after every kind write. `sim` reads the stored byte and derives nothing.
- **A map's texts are plain, one per field.**

How mining moves heights towards `target`, and which ground mined coal leaves, are not decided here.

## Alternatives considered
- One chunked binary file: no diff, and the pack writer's versioning is for rebuilt, never migrated files.
- ZIP: our zlib has no reader, and a library would be a new dependency.
- Extending `.map` and `.dat`: keeps their limits.
- The two layers per tile or as a sparse list: kinds are per vertex, and a list saves little for more code.
- Keeping `ground = kind` and `target = height` true in every setter: a look at four deposits per height write, for
  values nobody reads.
- Deriving mine sites in `sim`: it keeps no tile id, so it cannot reproduce the tile-picture half of the rule, and every
  match with stone or coal mining would get another state hash and other mine places.

## Consequences
- One game path, maps that diff, and authored terrain under deposits.
- The new layers raise the save version: older saves and snapshots are refused and every state hash changes.
- Every load of a Remake map pays for the derivation run.
- Maps are still copied between machines by hand.
