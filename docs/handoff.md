# Handover: map generator, the pencil plan

Resume phrase: "generator: ołówek".

**Start with.** 11.6m: rework [generator-core.md](design/generator-core.md) by the scope in
[generator-slices.md](design/generator-slices.md#pencil-plan), have it reviewed, then labelled sketches for the owner.
The owner judges ideas on the sketches before any terrain is drawn, and asked for this as the first work of the session.

**In flight.** Branch `feat/mapgen-core-prototype` (pushed, not merged, slot1): the layout prototype after three rounds, its
own version of generator-core.md included. Not to be tuned further; state and weak points in
[core-prototype.md](recon/generator-recon/core-prototype.md).

**Traps.**

- Pictures without content cannot be judged: bare strokes on an empty plain told the owner nothing. A sketch needs labels
  that say what each thing is for; a layout needs the look of a minimap.
- A better figure is not a better map: the share of dead ground halved because it was plugged with rock.
- Agents overran their budget when requirements were added while they worked; new wishes go to the next round's brief.
- Acceptance figures compare only with the same teams and size: 8 players in 2 teams and free for all differ a lot.
- `paveCrossings` must run before `separateKinds`.
- `tools/slot.ps1` must not be piped into `Select-Object -First`: the pipeline stops it before it creates the branch.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.

**Models.** Kept out of git in `screenshots/generator/`: the owner's screenshots `owner-*`, `pencil-plan-example.png`,
`earth-handmade.png`, `character-handmade.png`, and the prototype's `layout-*`.
