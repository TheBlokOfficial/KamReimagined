# Session 212 handover: the editor paints with undo, next is playing our map

**Where phase 10 stands.** 9 of 30 slices are done. The editor opens any installed map or a new one, plants trees with the
left button, removes objects with the right one, and Ctrl+Z / Ctrl+Y work. The game cannot save a map yet, but the format
stores and reads whole maps (all installed maps pass a round trip). A match started with `--gizmo` has a layer panel.

**In flight.** Nothing; everything is merged and pushed.

**The owner is away from the computer** in the next session too and reads the chat on a phone.

- They cannot open `status.md` or start the game. Say in the chat what they need, short and self-contained, and send a
  file only when asked.
- They will judge the look and the feel when they are home. Until then only the technical side counts: the build, the
  tests, and a run that ends with exit code 0, such as `kam_reimagined.exe --editor new --frames 120`,
  `--editor <file.map> --frames 120` or `--map-seed 1 --gizmo=passability.walk --frames 120`. No screenshots.
- Nothing of this session has been seen on a screen. At the end of the next session list what to try at home, this
  session included: opening maps and moving around, trees and undo, the layer tint and its panel.

**Traps.**

- A green report from an agent in a slot once came from a build of the main checkout. `check.ps1` now builds the
  checkout it lies in, so a slot's agent must call the slot's own copy.
- Merge a slice before preparing a slot for the next one that needs it, and look for conflicts first: `overview.md` and
  `src/game/CMakeLists.txt` conflict whenever two slices add a module.
- Two green branches can merge without a conflict and still not build together (it happened this session). Build every target on
  `main` after a wave of merges and before anything else starts from it.
- Notes for S2, A1 and the display world's trees are under "Slices" in [editor.md](design/editor.md#slices), for F3a in
  [map-format.md](design/map-format.md#slices), for G3, G4 and C3 at the end of [gizmo.md](design/gizmo.md).

**Decided with the owner this session.** The ground lies under every mountain (ADR-0058), mining reveals it (ADR-0059),
editor houses settle the ground as in a match, and brush work is the generator's last layer
([editor-generator.md](design/editor-generator.md#generator)). No question is open.

**Start with.** F3a in one slot and S3 in another (S3 gets a map first), then S2, which closes the loop of saving, playing
and returning. F5 can run beside S2 after F3a and needs a map too. G3, A4 and G4 depend on nothing and fill a free slot.