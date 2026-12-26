# Handover: the meadow's first stage waits for the owner

Resume phrase: "generator: łąka".

**Start with.** The owner's word on the meadow, asked on 26.12 and not answered: is stage 1 a good base, and may stage 2 go the proposed
way? Pictures: `screenshots/generator/meadow/` (`sheet.png`, `calm-8-players.png`). With a yes, 11.8 stage 2; 11.9 is agreed
and can run at the same time.

**11.8 stage 2, proposed.** Steps 5-7 of [generator-structure.md](design/generator-structure.md), and what the pictures showed:
everything runs along one diagonal (part is the light, part the share of folds laid that way), calm and lively patches differ too
little, and the brown tufts lie in the same places on every map, because the picture variants depend on the tile and not on
the seed. After it, the test of the structure: a fresh agent writes a throwaway grove from `src/mapgen/CLAUDE.md` and `meadow.cpp` alone.

**11.9.** Today a picked bush or flower is stamped under the pointer and ignores density. The smallest brush always places one, for
picked tree species too (the orchestrator's proposal).

**Open for the owner.** With mountains hidden, the height brush and grass painted over a hidden mountain change it unseen: should it
show again, as it does when rock is painted (recommended)? Ore mountains as a separate element after stone? "Gotowe, gdy" in
`direction.md`. Mountains, water and snow under the corrected light. Which old generator documents to delete, now that
ADR-0061 to 0063 are superseded (`design/generator-*` except structure and idea, `design/map-generator.md`): propose a list. Start places
are the same for every seed: with the plan question, after the rock.

**Grove.** Proposed: its own operation (shape, density falling to the rim, young trees there, clearings), usable by the editor later;
`TreeBrush` strews evenly, and can take one species. `treeFor` in `brush_objects.cpp` needs a world, so the grove places
trees itself or that function is split.

**Rock, after the grove.** Small decorative to large starting rocks are one element; no level front. Proposed: stored as height above the
ground, +0 at the rim, less of the meadow's folds towards the middle. Its places must be known before the calm ground spreads. Stone
borders exist only for grass, coast sand, dirt and snow. Iron and gold need a gentler front for a mine.

**Traps.** `tools/slot.ps1` refuses a slot that still holds a branch, even a merged one: `-Release` first, and read its output. The
editor's side panel is exactly four buttons wide. Matching averages did not mean a matching look: judge lit pictures beside a
hand-made map. The owner wants no height pictures or whole-map views. `heliotrop:researcher` has no shell; the installed Python has no
numpy or Pillow.
