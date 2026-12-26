# Handover: the river's code

Resume phrase: "generator: rzeka".

**Start with.** 11.14, slice 1b of `design/generator-river.md`: a working river, across the map and lake-ended, by an implementer.
The owner agreed to code (2026-12-26). The starts already leave two gaps of at least 60 tiles; the slice reads
`placeStarts(const ElementInput&)` (`src/mapgen/src/starts.hpp`: one tile per player in ring order) and `starts` and `teams` in
`ElementInput`; the river takes `Element` number 5. Then any team line-up, which the owner decided and the code lacks: the settings
and the panel give only a team count and equal teams, so 5v1 cannot be set; each player needs a team of their own there. Then 1c, the
look, and only then scarps.

If the owner comes with remarks on the groves from the game, they go into 11.10 together with what its row lists.

**In flight.** `feat/mapgen-river-samples` (local, slot 2, never to be merged): throwaway code of the river pictures; it holds a
working course, lake, fork, shores, shallows with a walkable tile base and reeds, worth reading for 1b and 1c. Its notes and the
sheets the owner saw are in `.claude/heliotrop/returns/river-samples`, `river-samples-2` and `river-shapes` (untracked); delete them and the branch
once the river's look is accepted. `grove-outline` there is the sheet the groves are judged by.

**Look of the river, from the pictures.** The worst faults were straight runs with right angles in the fork and the lake, reeds in rows and
square blocks, and too flat a bank. Bare meadow makes any river look worse; rock and woods beside it helped most.

**Rock, after the river.** Small decorative to large starting rocks are one element. Proposed: stored as height above the ground, +0 at
the rim, less of the meadow's folds towards the middle. Stone borders exist only for grass, coast sand, dirt and snow. Iron and gold
need a gentler front for a mine.

**Open for the owner.** Do the groves look right in the game? Starts always lie on a ring round the middle, only turned and unevenly
spaced: is that varied enough once a river is on the map? Resources in the middle of the map (with the mountains). Ore mountains
as a separate element after stone? "Gotowe, gdy" in `direction.md`. Mountains, water and snow under the corrected light.

**Traps.** Not tried in a match: felling a dense wood, and walking over a shallow. A slot's `build/release` may hold objects newer than its sources,
so a change seems ignored: touch the sources. `starts-and-borders.md` judges one border, never a whole map. `tools/slot.ps1` refuses a slot that still
holds a branch: `-Release` first. Slot 1 holds unmerged network work. Judge lit pictures beside a hand-made map, not averages.
`heliotrop:researcher` has no shell; the installed Python has no numpy or Pillow.
