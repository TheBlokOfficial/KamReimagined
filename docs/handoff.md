# Handover: from the meadow to the grove and the rock

Resume phrase: "generator: lasek".

**Start with.** 11.10, the grove: agree its look with the owner, then a design section, then code after their yes. 11.9 is agreed and can go
to one implementer at the same time. The meadow is done for now; its polish is in the backlog, do not propose it again.

**How an element is added.** `src/mapgen/CLAUDE.md`; the design is [generator-structure.md](design/generator-structure.md). The
grove also tests the structure: an agent that has to open more than three files besides the page and `meadow.cpp` shows that
the page or the structure has failed. With the grove come the table of elements and `mapgen --without <name>`.

**Grove.** Proposed: its own operation (shape, density falling to the rim, young trees there, clearings), usable by the editor later;
`TreeBrush` strews evenly, and can take one species. `treeFor` in `brush_objects.cpp` needs a world, so the grove places
trees itself or that function is split.

**Rock, after the grove.** Small decorative to large starting rocks are one element; no level front. Proposed: stored as height above the
ground, +0 at the rim, less of the meadow's folds towards the middle. Its places must be known before the calm ground spreads, so
that every player keeps an equal share. Stone borders exist only for grass, coast sand, dirt and snow. Iron and gold need a
gentler front for a mine.

**11.9.** Today a picked bush or flower is stamped under the pointer and ignores density. The smallest brush always places one, for
picked tree species too (the orchestrator's proposal). A hidden mountain shows again when the height brush or a painted ground reaches
it; painting rock and placing objects do this already.

**Open for the owner.** Ore mountains as a separate element after stone? "Gotowe, gdy" in `direction.md`. Mountains, water and snow
under the corrected light. Which old generator documents to delete, now that ADR-0061 to 0063 are superseded (`design/generator-*`
except structure and idea, `design/map-generator.md`): propose a list. Start places are the same for every seed: with the plan
question, after the rock.

**Traps.** `tools/slot.ps1` refuses a slot that still holds a branch, even a merged one: `-Release` first, and read its output. The
editor's side panel is exactly four buttons wide. Matching averages did not mean a matching look: judge lit pictures beside a
hand-made map. The owner wants no height pictures or whole-map views. `heliotrop:researcher` has no shell; the installed Python has no
numpy or Pillow.
