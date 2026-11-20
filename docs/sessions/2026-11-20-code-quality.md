# 2026-11-20: session 116, code quality and modularity audit

## Done

Read-only audit in two rounds; no code changed. Eleven notes in
[code-quality-recon/](../design/code-quality-recon/), pinned to `main` at 170244f:

- Round 1, by area: [modules-and-layout](../design/code-quality-recon/modules-and-layout.md),
  [game-shell](../design/code-quality-recon/game-shell.md),
  [scenarios-and-missions](../design/code-quality-recon/scenarios-and-missions.md),
  [sim-world](../design/code-quality-recon/sim-world.md), [sim-entities](../design/code-quality-recon/sim-entities.md),
  [ui-render-data](../design/code-quality-recon/ui-render-data.md).
- Round 2, the economy as a case study: [houses-special-cases](../design/code-quality-recon/houses-special-cases.md),
  [houses-logistics](../design/code-quality-recon/houses-logistics.md),
  [houses-history](../design/code-quality-recon/houses-history.md),
  [houses-sessions](../design/code-quality-recon/houses-sessions.md),
  [inn-footprint](../design/code-quality-recon/inn-footprint.md).

**Findings in short.**
- Module dependencies are clean.
- The problems are local:
  - `World` is a god object (about 45 members and 340 methods over 33 files; `world.hpp` is included by 99 files).
  - `game` holds the import and scenario code, and `application.cpp` is about 75% misplaced launcher code.
  - The middle layer of the economy is copied rather than shared:
    - the door tile is computed in 22 places;
    - the "go inside" sequence is copied 5 times;
    - there are 4 ware-count representations;
    - 7 untyped delivery endpoints are tested in about 97 places;
    - the logistics dirty flag is set by hand in 38 places.
  - `House` carries every role's fields.
  - Every house with its own mechanic edited about 8 shared places by hand.
- Plain houses are already data-only.
- No sector or stage ever had a holistic design note.

## Decisions (owner)

- The refactor programme in the roadmap's "Porządek w kodzie" runs from the next session, before army fidelity. It
  consists mostly of behaviour-preserving cuts and moves, with saves and hashes byte-identical, not a rewrite.
- Heat-map tooling: `lizard` as a dev-only pip tool for function length, complexity and `-Eduplicate`, plus an own
  Python script for the state-access matrix (which `.cpp` reads and writes which `World`/`House`/`Unit` members) and
  git co-change and hotspots. Python 3.13 and pip are installed; lizard is not yet. No jscpd: lizard covers
  duplicates. The tool goes to `tools/` with its usage in `tools/README.md`, and is never part of the game build.
- New brief rule: a slice that adds a field to `World`/`House`/`Unit`, a new `isX` predicate or a copied sequence must
  justify it; by default it uses a shared mechanism.

## Next

1. Heat-map tool and report over all of `src/`. The report goes in `code-quality-recon/heat-map.md` and orders the
   refactor.
2. The holistic architecture:
   - `docs/architecture/sim.md`: tick order, state ownership and the system pattern, built from the recon notes plus one
     mapping slice;
   - a game-wide map placing the missing features (minimap, fog of war, menus, AI, multiplayer, mission events, map
     editor, sound), scouted from `docs/research/kam-remake/` (including `remake-inventory.md`) and Remake.
3. Then the cuts and refactor steps 3–5 of the roadmap. The `sim` refactor waits until the parallel fix session has
   merged, because `world.cpp` was changing during this audit.
