# Handover: map generator, the pencil plan

Resume phrase: "generator: ołówek".

**Start with.** 11.6m, in this order. The design is [generator-core.md](design/generator-core.md).

1. Merge `feat/mapgen-pencil-starts` into `feat/mapgen-pencil-plan` and `main` into both. The recorded plan digests have to
   be renewed, and `layQuarters` takes the ways as its `keepFree` mask.
2. Finish K3a: too many plans fail on room for a town. Count no town above 2000 tiles in the comparison between players
   (accepted; the agent estimates that failures fall from 21/46/63 to 4/14/45 of 100). Starts still look alike: a long
   mountain on top and one big coal patch.
3. K2b: bodies, narrows, measures, retry. It also cures what the sheets show: a team's players with an enemy between them
   (4 players, seed 1), a start right at a pass (seed 3), "no flank" failures, too many paths with 8 players.
4. K3b, then the labelled sheets beside `main`'s minimaps for the owner, who has seen only working sheets so far.

**In flight.** Both branches are pushed and not merged. What the code does and where it departs from the design, not yet
folded into generator-core.md: [K2a](recon/generator-recon/pencil-k2a.md),
[K3a](recon/generator-recon/pencil-k3a-handover.md). `feat/mapgen-core-prototype` (pushed) is kept only for the parts named in
generator-slices.md, "Plan into terrain".

**Open decisions.**

- May a small map have one crossing that shuts everything between two enemies? Recommended: no. Where a second one does not
  fit, the line ends inside the map or the only crossing is wide, a marsh or a broad pass. This turns round the
  recommendation in generator-core.md, section 9, and its measure.

**Traps.**

- Parallel agents share one scratchpad: one overwrote the other's script and re-rendered its `pencil-k2a-*` sheets from an
  unfinished build. Give each brief its own folder there, and render the K2a sheets again before judging them.
- The generator counts heights in Remake units; the editor shows 17/10 of them.
- Measures of height miss what only looks raised (coal behind a one-sided rock). Compare pictures too.
- `tools/slot.ps1` must not be piped into `Select-Object -First`: the pipeline stops it before it creates the branch.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.

**Models.** Kept out of git in `screenshots/generator/`: `owner-*` (`owner-baseline-present-generator.webp` is the present
generator at its best, `owner-huge-massif-*` its fault), `pencil-*` sheets, `bridge-*`, `ford-*`.
