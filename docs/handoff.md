# Handover: meadow relief and the editor's layers box in flight

Resume phrase: "generator: łąka".

**In flight.** Each branch below was with an implementer when this was written; see `git log main..<branch>` and the slot's
`git status` for how far it got.

- 11.8 stage 1, `feat/mapgen-meadow` in slot3: relief, equal calm ground, picture command, the page. Spec:
  [generator-structure.md](design/generator-structure.md). Pictures go to `screenshots/generator/meadow/`.
- 11.9 "Layers" box, in slot2 on the old branch name `feat/editor-flat-terrain` (its first part is merged; the slot was not
  switched to a new branch). Hides mountains (shows the ground kind and target height under them) and objects; ground is always shown; coal,
  houses, units, roads and fields stay; picking follows the picture; not stored; the minimap does not change. A stroke that edits a hidden part shows
  it again (the orchestrator's choice, tell the owner). Pictures: `screenshots/editor/layers-box/`.

**Start with.** Take over both branches, then show the owner the meadow beside the sample and the hand-made place. Then the
picked bushes and flowers (queue, 11.9): today a picked one is stamped under the pointer and ignores density.

**Grove.** Proposed: its own operation (shape, density falling to the rim, young trees there, clearings), usable by the editor later;
`TreeBrush` strews evenly, and can take one species. `treeFor` in `brush_objects.cpp` needs a world, so the grove places
trees itself or that function is split.

**Rock, after the grove.** Small decorative to large starting rocks are one element; no level front. Proposed: stored as height above the
ground, +0 at the rim, less of the meadow's folds towards the middle. Its places must be known before the calm ground spreads. Stone
borders exist only for grass, coast sand, dirt and snow. Iron and gold need a gentler front for a mine.

**Open for the owner.** Ore mountains as a separate element after stone? "Gotowe, gdy" in `direction.md`. Mountains, water and snow
under the corrected light. Which old generator documents to delete, now that ADR-0061 to 0063 are superseded (`design/generator-*`
except structure and idea, `design/map-generator.md`): propose a list. Start places are the same for every seed: with the plan question, after the rock.

**Traps.** `tools/slot.ps1` refuses a slot that still holds a branch, even a merged one: `-Release` first, and read its output. Matching
averages did not mean a matching look: judge lit pictures beside a hand-made map. The owner wants no height pictures or
whole-map views. `heliotrop:researcher` has no shell; the installed Python has no numpy or Pillow.
