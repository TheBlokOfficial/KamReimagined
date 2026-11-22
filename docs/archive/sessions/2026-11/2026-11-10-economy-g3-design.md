# 2026-11-10: session 82, economy G3 research, design and ADR

## Scope

Stage G3 (all remaining production chains) up to the ADR and the slice list. No code change.

## Done

- **Research** (`docs/research/kam-remake/economy-g3-*.md`): food and animal houses with the swine/stables beasts
  (E23), war houses with ware orders and the armor workshop (E23), quarry, mines and fisher (E16a), farm and vineyard
  fields (E16b), and a gaps note (search area metric, fish choice, beast loops in our importer). Code map pinned to
  `a8a5254` in `docs/archive/recon/economy-g3-recon/code-map.md`.
- **Design note** [economy-g3-production.md](../../../design/economy-g3-production.md), reviewed in
  [reviews/economy-g3-production.md](../../reviews/economy-g3-production.md) (approve with fixes; all applied).
- **ADR** [0019-economy-g3.md](../../../decisions/0019-economy-g3.md), Accepted, and the 14-slice queue in the roadmap.

## Decisions

- The Remake step-timing compensation (−1/−2 ticks per house action) is kept as one engine rule. Action k ≥ 1 waits
  T−1 for k ≤ N−10, else T−2. This was checked in the source (`Inc(fPhase)` at the end of the task step), and the war
  research note was corrected.
- Deposits are a u8 byte per tile replacing the placement-only `m_ores` (fulfils ADR-0004 point 4); look variants are
  chosen in render by a hash, not drawn in sim.
- Field registry: `age` plus a `stubble` bit replace `stage`; growth by a 200-bucket wheel like trees.
- The coal mine needs no ore under it; the fish catch reduces the richest shoal in the water body.
- Out of G3, listed for the owner in product directions: armor workshop accept toggles and per-house distribution
  sliders (Remake-only).
- Slices #2, #3 and #14 each touch `sim` and `ui`, kept small so each change stays visible in game.

## Next steps

1. G3 implementation from slice #1 of the roadmap queue, with a mapping slice before each `sim` slice.
2. Before slice #8, confirm the mission field age load path; before the fisher slice, one researcher question
   (in-house steps, after-work delay, walk back after a failed catch).
3. After the stone exhaustion slice, the owner compares the exhausted-stone look in game.

## State

- Branch `main`, documents only.
- Not reviewed: `c45fb84..main`, unchanged by this session.
