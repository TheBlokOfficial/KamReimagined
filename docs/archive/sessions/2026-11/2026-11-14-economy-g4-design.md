# 2026-11-14: session 91, economy G4 research, design and ADR

## Scope

Stage G4 (people: school, barracks and recruits, condition and hunger, inn, thoughts, warrior feeding) up to the ADR
and the slice queue. No code change.

## Done

- **Research** (`docs/research/kam-remake/economy-g4-*.md`): school, barracks, condition and thoughts, inn, warrior
  feeding, and the school/inn/thought UI. Code map pinned to `313b57b` in `docs/archive/recon/economy-g4-recon/code-map.md`.
- **Design note** [economy-g4-people.md](../../../design/economy-g4-people.md), reviewed in
  [reviews/economy-g4-people.md](../../reviews/economy-g4-people.md) (approve with fixes; all applied).
- **ADR** [0020-economy-g4.md](../../../decisions/0020-economy-g4.md), Accepted, and the 30-slice queue in the roadmap.
- Backlog: the recruits/barracks item moved into G4, troop hunger message added; Remake's dismiss listed in
  product directions.

## Decisions

- Owner: barracks and recruits belong to G4; warrior feeding too.
- Owner: deviation #37 accepted (a full inn sends the unit away instead of Remake's slotless fish meal). Principle:
  mechanics stay consistent even when they depart from Remake's bugs.
- Owner: deviation #38 accepted (no empty tick per task step: inn visit, graduate, hungry walk-out loop). These ticks
  come from Remake's one-phase-per-tick task machines, not from design.
- Owner: the chosen unit in the school and barracks panels is saved. Our save has no client part, so it is per-hand
  sim state set by `SetUnitChoice`.
- Owner: the barracks ware grid is built (slice 14).
- Owner: slices that unlock checking earlier unchecked work go first; recorded in the workflow rules. The school opens
  G4 and slice 4 (school page) is the first point to train workers for G3's houses.
- Orchestrator: dismiss, peacetime blocking and AI auto-feeding are out of G4; Remake numbers are the spec even where
  Remake comments doubt them; warriors decay together with everyone only after feeding works (slice 28 after 24–27).

## Next steps

1. G4 implementation from slice 1 of the roadmap queue, with a mapping slice before each `sim` slice; the note §12 and
   the ADR's Open list name the lookups each mapping slice returns.
2. Slices 1 and 2 can run in parallel; vocabulary slices follow their sim slice, in parallel with that feature's UI.
3. After slice 4 the owner trains workers and checks the G3 houses listed in the roadmap.

## State

- Branch `main`, documents only.
- Not reviewed: `c45fb84..main` (about 19.6k added lines in `src`), unchanged by this session.
