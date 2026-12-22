# B2b handover (editor Units page)

State: code and tests done on `feat/editor-b2b-units-page`, formatted; `^game\.` 326, `^ui\.` 96, `^render\.` 85 pass.
Not merged, not pushed. Main was not merged in (no message that the flat-field helper is on main).

## Left to do

1. `docs/design/editor-panel.md`, "Units": the differences are that the title is "Jednostki" with nothing chosen and
   "Usuwanie" while erasing; a blocked group member shows its ghost on the tile it would move to and a red mark on
   its formation tile; a single unit that cannot stand shows the mark only; no keys on this page; the number field
   repeats after 200 ms, every 100 ms.
2. Same file, "Known weaknesses": the Units page has been seen (drop it from the "not yet seen" line); the number
   labels sit tight over their fields and the foot; the red mark hides a small animal under it.
3. `CHANGELOG.md`, `[Unreleased]`: the editor places and erases citizens, warrior groups and animals.
4. Pictures in `.claude/heliotrop/returns/b2b/`: `fish.png` shows the page on a lake but no fish ghost, although the
   pointer is pinned on water at tile 12:150 (`--editor <MapsMP/Across the Desert/*.map> --editor-show
   tab=units,unit=29,fish=10,at=12:150`). Check whether the shoal's standing picture is empty or the tile refuses a
   fish without a mark; `UnitTool::cursorSprites` and `addStandingUnit` (`unit_sprites.cpp`, fish action and
   `stillFrames` step) are where to look. A shoal is drawn by the world with its own animation step, so the still
   step of its walk loop is the first suspect.
5. Not pictured: erase marks over a group.
6. Flat fields are built in `addField` in `town_page.cpp`; switch it to the shared helper once that is on main.
