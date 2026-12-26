# Handover: thin generator structure with the meadow, layer view in the editor

Resume phrase: "generator: konstrukcja".

**Start with.** 11.8: a short design note, `reviewer` in direction mode, half a page for the owner; code only after their yes.
11.9 has its scope agreed and can go to one implementer at the same time. The owner's decisions: [direction.md](direction.md).

**11.8, proposed in outline, to be challenged by the review.** Ordered steps, each with its own randomness (adding one leaves the
others unchanged) and an off switch; numbers in a data file; one command that pictures an element beside a hand-made map. Five
cores were designed and thrown away before, so build only what the meadow needs. The guide is `src/mapgen/CLAUDE.md`, about 60
lines at most: how to add an element, what a step may change, how to check it, traps met; no ideas or history. It is written
with the code and needs a row in `documents.md`.
Meadow recipe: `screenshots/generator/relief-background-3/` (`README.md`, `relief3.py`; git-ignored). Wanted on entry: stronger
contrast between calm and lively patches. Small oddities (2-4 vertices, houses still fit) everywhere, aggressive ones never near
starts. Lay grass in patches: tiles drawn one by one show as a lattice.

**11.9, agreed.** Editor only, a view that changes no map data. Box "Layers" beside the overlays box: ground always shown,
mountains and objects can be hidden; a hidden mountain shows the ground kind and height that mining would uncover. Overlays gain
"flat terrain": lift zero and no slope light, for ground, objects, houses, units, overlays and picking alike. This is not the
layer stack of ADR-0060 (backlog B-140), where a hidden layer is also not played; that comes later, and the box must not
confuse the two.

**Grove.** Proposed: its own operation (shape, density falling to the rim, young trees there, clearings), usable by the editor
later; `TreeBrush` strews evenly. The owner misses density and tree age in the editor's brush, though `terrain_page.cpp` has
five of each: check whether the panel shows them.

**Rock, after the grove.** Small decorative to large starting rocks are one element; no level front. Proposed: stored as height
above the ground (as the map does already), +0 at the rim, less of the meadow's folds towards the middle. Stone borders exist
only for grass, coast sand, dirt and snow. Iron and gold need a gentler front for a mine.

**Open for the owner.** Ore mountains as a separate element after stone? "Gotowe, gdy" in `direction.md`. Mountains, water and
snow under the corrected light, not yet looked at. Which old generator documents to delete (ADR-0061 to 0063,
`design/generator-*`, `design/map-generator.md`): propose a list.

**Traps.** Matching averages did not mean a matching look: judge lit pictures beside a hand-made map. The owner wants no height
pictures or whole-map views. `heliotrop:researcher` has no shell; the installed Python has no numpy or Pillow.
