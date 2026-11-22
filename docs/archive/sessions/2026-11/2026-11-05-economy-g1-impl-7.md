# 2026-11-05: session 63, G1 queue finished (G1-10c, G1-10d, G1-10e, G1-3b)

## Scope

- In scope: the owner's three findings from playing G1: no visible work inside houses (no work animation, no ware
  piles), no magnifier cursor over own houses, and the house panel layout. Also the open road connectivity question
  from the roadmap.
- Out of scope: panel buttons that need G2/G5 mechanics, thought render (G4), workshop shelves (G3), G2 research.

## Done

Every slice was built warning-free and passed the quick suite, and merged `main` was built and run again after each
merge: 872/872 on `f681388`, pushed. Code maps: [g1-10c-code-map.md](../../recon/economy-recon/g1-10c-code-map.md) and
[g1-10de-code-map.md](../../recon/economy-recon/g1-10de-code-map.md). The house `GUIIcon` values were added to
[economy-house-panel-layout.md](../../../research/kam-remake/economy-house-panel-layout.md) §4.

- G1-10c sim: `House::workAnimStart` (saved, v31) is reset at the start of every house step, and
  `houseAnimation(world, house)` in `house_animation.hpp` returns the state, the WorkN playing and Remake's
  WorkAnimStep. `785be1c`.
- G1-10c render: `collectHouses` draws the body, input piles, output piles, then the animations Work1..5, Smoke,
  Flagpole, Idle, Flag1..3 per `house-render.md` §8. Continuous animations use the global tick, Work and Idle use
  `max(step - 1, 0) mod count`. `houseSpriteReach` covers every new layer. `3d179a8`.
- G1-10d: own house under the cursor gives the Info cursor; a unit keeps priority, Attack comes first. `680a0e3`.
- G1-10e: store cells start at 76 + 19 instead of 19, so they no longer cover the name, flag and health bar. The
  title box is (0, 14, 180, 30) with the unit panel's long-name shift. The logo at (90, 41) is the house's own
  `guiIcon` (301..329, new field in `houses.json`), drawn under the health bar. `680a0e3`, `e9eac40`.
- G1-3b: road networks are labelled with 4 neighbours like Remake's `wcRoad` (`pathfinding.md:126`); walking along
  roads still uses 8 directions. `48d17c3`.

## Decisions

- The animation counter is saved state, so the Idle phase matches Remake across save and load; a render-side counter
  could not know it.
- Each house step start resets the counter, even when two steps in a row play the same WorkN, because Remake calls
  `SubActionWork` once per step. Repeats inside a step do not reset. The stored start is `tick - 1`, since Remake
  updates units before houses.
- During the 1-tick wait after the last step the house still reports the last WorkN, as Remake keeps it until Idle.
- Smoke is drawn for every house in Work whose `houses.dat` has smoke frames.
- `guiIcon` is optional in the parser (0 means no logo), so old test snippets stay valid; the real file has it on
  every house.
- 4-neighbour road networks restore Remake behaviour, so they are not a deviation. A road tile joined only at a
  corner is now an island without a network.

## Open

- Owner in game: house animations and piles (sawmill: Work1 → Work2 ×25 → Work5, smoke), magnifier over houses, the
  panel layout, roads touching at a corner, plus the items from sessions 60–62.
- Backlog: workshop shelves (G3), panel leftovers and the cursor in build modes (G2/G5), the carrier switching
  between two targets.
- D5 (door times pinned by a real-data test) and the §10/§11 behaviour tests wait for the review session.
- An old worktree `.claude/worktrees/agent-ace40d6ba2829864b` (detached, `5b51269`) predates session 62.

## Next sessions

1. **Owner check of G1 in game**, then the owner's decision to close G1.
2. **G2 research** (E12–E15: construction, workers, building site, roads and fields, build menu) once G2 opens.
3. **Review session** `c45fb84..main` when the owner picks it.

## State

- Branch: `main` `f681388` plus this session's documents; pushed.
- Tests: quick suite 872/872.
- Not reviewed: `c45fb84..main` +25344/−9330 lines, 334 files (this session +476/−71, 27 files).
