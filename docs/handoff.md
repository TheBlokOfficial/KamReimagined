# Handover: the grove's code, and the design of areas, borders and the river

Resume phrase: "generator: las i rzeka".

**Start with.** Both rows at once; their files are disjoint.

*11.10, the grove.* A doc-writer corrects `design/generator-grove.md` by its review; then an implementer builds the first slice: one
dense wood with its forest floor at every start. The owner agreed to code (2026-12-26) and to about 40 grown trees per start, 32-48. Look: the
second samples in `groves.md`, with A denser, each small clump on a floor of its own, and B's lane checked and drawn again when it fails.
The other varieties and far woods are later slices. The river will later be laid before the grove, so its sites must not be fixed in
advance.

*11.14, the river.* Two agents: a researcher reworks `design/generator-river.md` into a short design of areas, borders and
the river; an implementer makes throwaway picture samples of the river alone, beside the rivers of Across the Desert and Golden
Cliffs. Then the design review, the owner's yes, code. The owner's decisions are in `direction.md`.

**Proposals to test in the design** (the orchestrator's, the owner let them stand as such). The map is a few areas, some a player's,
some nobody's; an area holds only its place and owner, a border only its kind and crossings. The river comes first, for its own
sake; then the generator looks where wide open ground is left between enemies and adds something there, so it must know the
teams. A crossing about every 25-30 tiles of border, 6-14 wide; shallows first, stone bridges later. Buildable land may differ
by about 15 %, where the code today gives exactly equal calm ground. Hard rules: everyone can walk to everyone, nobody starts next to
an enemy, start resources lie on the player's own side.

**Reading the study.** `starts-and-borders.md` measures openness between pairs of players. The owner showed that this misjudges whole
maps: it calls Across the Desert wide open, and they like its river; it calls Border Rivers a deadlock, and they find it closer to what our fog
needs, though it has no middle. Use its numbers for one border, not to rate a map. Many large maps are free for all, not teams.

**Rock, after the grove.** Small decorative to large starting rocks are one element. Proposed: stored as height above the ground, +0 at
the rim, less of the meadow's folds towards the middle. Stone borders exist only for grass, coast sand, dirt and snow. Iron and gold
need a gentler front for a mine.

**Open for the owner.** Resources in the middle of the map (with the mountains). Ore mountains as a separate element after stone? "Gotowe,
gdy" in `direction.md`. Mountains, water and snow under the corrected light. Deleting the documents of the old generator, asked once and
not answered (recommended): `design/map-generator`, `generator-core`, `-sketch`, `-scenes`, `-slices` and the reviews of sketch and scenes.

**Traps.** `tools/slot.ps1` refuses a slot that still holds a branch: `-Release` first. Slot 1 holds unmerged network work. The editor's
side panel is exactly four buttons wide. Judge lit pictures beside a hand-made map, not averages. `heliotrop:researcher` has no shell;
the installed Python has no numpy or Pillow.
