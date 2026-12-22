# B1d edit values: handover

Code for houses, units, groups and shoals is in (`game/src/editor/selection.cpp`, switches in `ui/house_panel`
and `ui/army_panel`, `mapdoc::reshapeGroup`, `game/src/rally_mark.hpp`). Builds; `^game.`, `^mapdoc.`, `^ui.`
pass. Nothing has been seen on screen or clicked.

Left to do:

1. Pictures with `--editor-show select,at=X:Y` (the map behind the pictures in the earlier slice's `returns/b1d/`):
   storehouse, barracks, workshop, town hall, citizen, group, fish, to `.claude/heliotrop/returns/b1d2/`; fix what
   overlaps. To look at: health buttons over the bar (house panel y 31) against the name; the number between the
   row's minus and plus at 3 to 5 digits; a ware name under five icons in the narrow row; the barracks' amount row
   and flag point button; "Default" caption width.
2. `tests/mapdoc`: changing a group's member count with `reshapeGroup` (grow, shrink, leader stays, undo).
3. `tests/game/editor_layout_kam_remake_test.cpp`: the existing selection loop already covers the house controls'
   bounds; add a citizen, a group and a shoal, and caption widths of the visible buttons and labels in every language.
4. `CHANGELOG.md` `[Unreleased]`: a line for editing placed things; check the Units page line; the Players page line
   says a flag shows the start, while it is a small grey house.
5. `docs/design/editor-panel.md` "A selected house, unit or group" (says the controls do not edit and there is no
   flag point control) and `editor.md`.
6. Check that the delivery button shows the new mode at once (`applyHouseStart` uses `setHouseTerms`).

Decisions taken: a whole held button is one undo step; turning, columns and member count put the group into
formation again around its leader, and turn or columns are refused if a member would find no place; turn and column
buttons keep the match's multipliers (45, 90 with right, 180 with Shift; columns 1, 5, 25, 125); an open house shows
its worker button lit; a value the map holds above the limit is kept by plus and lowered by minus.
