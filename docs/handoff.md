# Handover: map generator, after the first version that plays

Resume phrase: "generator: elementy".

**Start with.** The owner's word on the new maps, which they had not seen in the game when the session closed; their
remarks go first. Then the queue from 11.6s. 11.6r starts with a design note and its review, not with code.

**Open.**

- A team may still hold the middle: at 6 players (2 teams, seed 1) one player of a team stands there although the spreads
  are within 5/4. Tighten the rule on sheets if the owner sees it in the game.
- With 8 and 12 players the maps are crowded: every player has a mountain of their own over the town.
- [ADR-0061](decisions/0061-map-generator.md) describes the generator that was replaced. The new core needs an ADR of its
  own, best written with the design of 11.6r.

**Branches.** `feat/mapgen-pencil-plan`, `feat/mapgen-pencil-starts` and `feat/mapgen-plan-to-terrain` are merged.
`feat/mapgen-core-prototype` (pushed) is kept only for the parts named in generator-slices.md, "Plan into terrain".

**Traps.**

- Parallel agents share one scratchpad: give each brief its own folder there.
- A slice that rewrites calls over many files of `mapgen` fills an agent's context with reading alone. Let one agent write
  the edit plan with line numbers and another carry it out.
- The recorded plan digests change with every change of the planner: renewing them is part of it.
- The generator counts heights in Remake units; the editor shows 17/10 of them.
- Measures of height miss what only looks raised (coal behind a one-sided rock). Compare pictures too.
- `tools/slot.ps1` only creates new branches (use `git switch` in the slot for an existing one) and must not be piped into
  `Select-Object -First`.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.

**Models.** Kept out of git in `screenshots/generator/`: `owner-*` (`owner-baseline-present-generator.webp` is the replaced
generator at its best; `owner-huge-massif-*`, `owner-teams-middle-*` and `owner-sea-too-deep-*` its faults), `first-playable-*`
sheets of the new one, `pencil-*`, `bridge-*`, `ford-*`.
