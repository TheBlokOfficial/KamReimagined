# Handover: map generator, a new core

Resume phrase: "generator: rdzeń".

**Start with.** 11.6m, the design of a new core. The owner's verdict: the generator looks after openings, balance and
distances, but nobody designs what a player meets on the way, and mending details will not cure it, so the design must
say plainly what is thrown away. The orchestrator's proposal, accepted: replace the plan, the sketch, the placing of
mountains and rivers and the painting of ground; keep tiles and transitions, bridges, relief and water, the rules of
mines and deposits, acceptance and the measurements of hand-made maps. Prove the layout of places and ways in a quick
picture without terrain before building on it. The map shown at thumbnail size should read at first sight.

**Models.** Kept out of git in `screenshots/generator/`: the owner's screenshots `owner-*`, and the sheets
`character-handmade.png`, `character-closeup.png`, `scarps-handmade.png`, `water-handmade.png`. Owner examples are
examples, never templates.

**Traps.**

- Parallel agents need a scratch folder each: samples of one were overwritten by another.
- Three agents ran past 200k tokens on tuning rounds; a brief should bound the rounds and the builds.
- The coal floor made a map about 29 % slower to build, measured on a busy machine only.
- `paveCrossings` must run before `separateKinds`.
- `tools/slot.ps1` must not be piped into `Select-Object -First`: the pipeline stops it before it creates the branch.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.
- A layer stroke that leaves the flat map unchanged is dropped; the layers panel (11.5c) must widen this, or painting
  under a covering layer does nothing.

**Open decisions** (owner).

- The owner sees only about ten maps in our game, while the installation holds 412; which screen it is was not said.
  Ask, then treat a short list as a bug.
- Shape of a map as an option (square, wide, tall, left to chance): recommended, not yet confirmed.