# 2026-11-20: session 116, code quality and modularity audit

## Done

Read-only audit in two rounds; no code changed. Eleven notes in
[code-quality-recon/](../archive/recon/code-quality-recon/), pinned to `main` at 170244f:

- Round 1, by area: [modules-and-layout](../archive/recon/code-quality-recon/modules-and-layout.md),
  [game-shell](../archive/recon/code-quality-recon/game-shell.md),
  [scenarios-and-missions](../archive/recon/code-quality-recon/scenarios-and-missions.md),
  [sim-world](../archive/recon/code-quality-recon/sim-world.md), [sim-entities](../archive/recon/code-quality-recon/sim-entities.md),
  [ui-render-data](../archive/recon/code-quality-recon/ui-render-data.md).
- Round 2, the economy as a case study: [houses-special-cases](../archive/recon/code-quality-recon/houses-special-cases.md),
  [houses-logistics](../archive/recon/code-quality-recon/houses-logistics.md),
  [houses-history](../archive/recon/code-quality-recon/houses-history.md),
  [houses-sessions](../archive/recon/code-quality-recon/houses-sessions.md),
  [inn-footprint](../archive/recon/code-quality-recon/inn-footprint.md).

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
2. A plain game description, `docs/design/game.md`: 1–2 pages, no technology. It covers the gameplay loop from the
   starting storehouse, the building tree and production chains, food and the inn, school and recruits, unit types and
   counters, terrain, fog of war and victory conditions. A `doc-writer` drafts it from `docs/research/kam-remake/` and
   the owner's outline of session 116. The outline: a main menu leads into a match on a map, and the game is an RTS that
   joins a city builder with squad combat. Each player starts from a small base, usually a storehouse, and grows it
   through a building tree. A sawmill and a quarry come first for construction materials. Citizens need food, which
   brings in the inn. The school trains recruits. Food and weapons sectors feed an army that attacks the enemies. The
   game has fog of war and several unit kinds (archers as ranged, foot soldiers, pikemen, cavalry), as well as victory
   conditions and terrain with mountains. The owner approves it, and CLAUDE.md then gets a one-line pointer to it, so every agent knows what a mechanic is for.
3. The holistic architecture:
   - `docs/architecture/sim.md`: tick order, state ownership and the system pattern, built from the recon notes plus one
     mapping slice;
   - a game-wide map placing the missing features (minimap, fog of war, menus, AI, multiplayer, mission events, map
     editor, sound), scouted from `docs/research/kam-remake/` (including `remake-inventory.md`) and Remake.
4. Then the cuts and refactor steps 4–6 of the roadmap. The `sim` refactor waits until the parallel fix session has
   merged, because `world.cpp` was changing during this audit.
