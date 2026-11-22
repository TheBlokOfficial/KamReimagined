# 2026-11-05: session 65, G2 design notes, reviews and ADR-0018

## Scope

- In scope: the two G2 design notes, their design reviews, ADR-0018 and the G2 slice list in the roadmap; four
  narrow research gaps found while writing.
- Out of scope: any code (the ADR splits the work over two sessions), crop growth (G3).

## Done

- Research gaps closed, each as a new §4 in the existing report: ware delivery to sites and builders
  ([road-field](../../../research/kam-remake/economy-construction-road-field.md)), hit spots, units on the site and walk
  targets ([house](../../../research/kam-remake/economy-construction-house.md)), removable and blocking map objects
  ([placement](../../../research/kam-remake/economy-construction-placement.md)), house icons and the house panel for G2
  ([build menu](../../../research/kam-remake/gui-build-menu.md)).
- Design notes: [economy-g2-construction.md](../../../design/economy-g2-construction.md) (sim) and
  [economy-g2-build-ui.md](../../../design/economy-g2-build-ui.md) (Build tab, cursor, plans, construction render, house
  panel).
- Design reviews: [sim](../../reviews/economy-g2-construction.md) (70 keep, 2 replace, 6 open) and
  [UI](../../reviews/economy-g2-build-ui.md) (38 keep, 1 replace, 7 open); all applied to the notes.
- [ADR-0018](../../../decisions/0018-economy-g2.md), Accepted.
- Roadmap: G2 slice queue G2-1..G2-19.

## Decisions

- A site is a `House` in a build state; delivered build wares live in `wareIn[0..1]` and the build demand reuses
  the demand-slot counters, so delivery arrival stays on the G1 path (sim review S1).
- The site turns Wood and opens its wood and stone demands when the walk-out ends, not when it starts (review S9,
  research `economy-construction-house.md` 1.12).
- Faithful road and wine hand-over quirk (a serf may hand over once dig2 has started); the session 64 note had
  recommended a clean wait, but the faithful rule is just as simple.
- Ties in builder assignment go to the lower pool slot; Remake gives sites to the higher index. Accepted as
  internal: it differs only after slot reuse. This closes the ADR-0015 TODO on slot ties.
- Explicit add/remove plan commands instead of Remake's toggle, and a per-drag set of sent tiles instead of fake
  plans (single player; fake plans are a multiplayer hook).
- A wine tile becomes a field only on completion, so a half-dug wine tile can be planned again.
- Bystanders on the site step off by the walk-out rule; a unit still on the footprint at the switch to House lock
  moves to the tile below the entrance.
- Fog of war is one hook inside the sim placement query, true until phase 4; the UI has no fog check.
- The design notes were written by `doc-writer` from orchestrator briefs (main context had reached the notice
  point); the design decisions are the orchestrator's.

## Owner decisions

- Finish the session's work in this run even past the context notice point (session 65).

## Open

Each note keeps an open section; the main ones: original `maxBuilders` values, per-id dump of `canBeRemoved` and
`allBlocked` from `mapelem.dat`, mask reveal direction and body ids over 400 sharing the team-colour mask, whether
mission houses flatten their area at start (X7, checked in G2-13 mapping), measured ticks per hammer hit (G2-14).
Owner checks in game later: reveal look, fences, site shadows, builder animations.

## Next sessions

1. **G2 implementation**, from G2-1 in the roadmap queue, mechanics pipeline with a mapping slice before each `sim`
   slice. Read: [ADR-0018](../../../decisions/0018-economy-g2.md), the two notes, the slice table.
2. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, documents only; pushed.
- Tests: no code change; last quick suite 872/872 (session 63).
- Not reviewed: `c45fb84..main` +25344/−9330 lines, 334 files (unchanged by this session).
