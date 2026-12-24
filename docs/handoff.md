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

**Decided, not yet in the code.** No single narrow crossing shuts everything between enemies, on small maps either
(generator-core.md, measure "Way round"). Its stage 6, the measure "Hold" and the test in section 7 or 8 still make an
exception for A / P up to 5000: bring them in line with K2b.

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

# Handover: backlog side work, map download

Resume phrase: "backlog: pobieranie mapy".

**Start with.** Finish slice T1 of [map-transfer.md](design/map-transfer.md) (B-136) on `feat/net-map-transfer`, one agent at a time:

1. T1b: messages, sender and receiver, router, guest side, protocol 21, a "host offers maps" flag in the lobby state, the
   end-to-end test.
2. T1c: the lobby's button and bar, the map list noticing the new map. Then the full quick suite, merge, push.

**In flight.** The branch holds only packing, unpacking and safe installing of a map; "Download" still does nothing. What is
done and what remains: `docs/recon/map-transfer-recon/T1-handover.md` on that branch. An agent may have been cut off
mid-task: look at `git status` and the log in `.claude/slots/slot1` before claiming the slot.

**Next, mapped.** B-124 and B-125 ([diagnosis](recon/map-list-recon/diagnosis.md)), B-020
([map](recon/panel-controls-recon/map.md)).

**Open decisions.** B-139: import the 57 script-free multiplayer maps, which then ship in the package (recommended: yes).
T4 of the map download: may a dedicated server keep a map sent by the room's owner (recommended: yes, with a quota and an off
switch).

**Not checked.** The start of the game without a black frame was not seen on screen.
