# Handover: map generator rebuilt from scratch, ground relief first

Resume phrase: "generator: rzeźba".

**Start with.** 11.7a: propose one agent for it and wait for the owner's yes. Then the owner's word on 11.7b.

**Owner's decisions (26.12).** The generator is new except its panel. Each element is designed with the owner and tested
alone, then with its neighbours; hand-made maps are the model, and only the element in work is catalogued. No agent goes
out before the owner agrees, and research stays short. Relief comes first: calm where players start, so that they can
build, wilder further away; the game's slope limits measure whether ground can be built on or walked.

**Proposed, not confirmed.**

- Relief (heights only), cover (grass, dirt, sand, snow) and biome (the settings that join them) are separate. Order:
  settings, sketch in which elements reserve their place, relief, cover, plants and small objects, check.
- Relief is a background plus rare set pieces (hills, hollows). 11.7b is the background alone: broad swells, short lumps
  about 4-5 x 8-12 tiles, fine roughness, strength growing from the middle outwards; three strengths beside `c1.png`,
  each with its share of tiles fit for houses and for walking.
- `direction.md` still names the workflow bet and the hand-made scenes as the next decision. Ask the owner to confirm a
  new text. ADR-0061 to 0063 and the `design/generator-*` notes describe the removed generator: propose which to delete.

**11.7a, what is known.** On "Complication in Simplicity" the owner's Remake screenshots show stronger folds than our
editor. By reading the code, height import (x17/10), vertical lift, slope light (divisor 22 x 1.7), light gradient and
blending equal the reference checkout, so the cause is unknown. Not checked: Remake's brightness setting, the version and
map file behind the owner's screenshots, our capture itself. Pairs: `screenshots/generator/relief/c1..c3.png` and
`screenshots/inspiration/owner-meadow-relief-2.webp`, `owner-big-folds.webp`, `owner-hollow.webp`. Do not raise relief
heights to make up for it. The installed Python has no numpy or Pillow.

**Traps.**

- Lit pictures mislead: the light shows folds from upper left to lower right and hides the others. Judge heights too.
- Relief notes count in Remake height units; the simulation uses 17/10 of them.
- `heliotrop:researcher` has no shell, so it cannot take pictures or run scripts.
- `tools/slot.ps1` must not be piped into `Select-Object -First`.
