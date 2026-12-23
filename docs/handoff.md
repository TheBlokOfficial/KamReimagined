# Handover: map generator, scenes

Resume phrase: "generator: sceny".

**Start with.** 11.6g. The scenes design is reviewed as "adopt with changes" but not yet rewritten, and has no ADR. First
fold in the review, the measurement and its last section (the owner's wishes), write the ADR, then build the first slice:
the coal floor at the player's ore mountain. The strongest number: coal lies 1-2 tiles from the mine sites on hand-made
maps and 8 on ours. Today `generate.cpp` rasterises rivers and ridges before `buildHomes` fits the deposits into what is
left, which is why they look like stickers; this is what the design must cure.

**Models.** Kept out of git in `screenshots/generator/`: `scene-reference.webp` (a coal ribbon above a mountain, the
owner's favourite), `causeway-reference.webp`, and the sheets `dominant.png`, `bridges.png`, `depth-compare.png`,
`coal-compare-2.png` (hand-made row at the bottom of the last three). One fault at a time, each with a sheet beside
hand-made places; the next blind test uses several fresh judges with about 8 pictures each.

**Traps.**

- The amounts for the setting start (modest, normal, rich) are measured in `recon/generator-recon/coal-scenes.md`; no
  setting exists in the code yet. It belongs to 11.6e with balance.
- A script that credits a mine site to the nearest start reports players without iron who have it. Every player had 9 to
  29 sites on the 36 maps checked.
- Generated maps are still browner than hand-made ones; the earth apron at ore mountains was narrowed from 9 to 5
  vertices after its sheet was taken, so the share of earth (59 % before, hand-made 45 %) is to be measured again.
- `paveCrossings` must run before `separateKinds`.
- `tools/slot.ps1` must not be piped into `Select-Object -First`: the pipeline stops it before it creates the branch.
- The editor's page recognises failed conditions by the generator's English strings (`generator_view.cpp`), so a changed
  string in `accept.cpp` loses its translation.
- A layer stroke that leaves the flat map unchanged is dropped; the layers panel (11.5c) must widen this, or painting
  under a covering layer does nothing.

**Open decisions** (owner). More overlays for the overlays panel, when the owner remembers them.
