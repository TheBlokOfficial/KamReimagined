# Session 214 handover: the editor paints and maps are safe; its panel waits for the owner's choice

**In flight.** No branch is open and the slots are free. `main` passed the full quick suite before its last code push; only
documents came after it. Brushes for height and the edits of players are finished in `mapdoc`, without pages (A2, B3).

**Open decisions.** The owner saw the pictures of variant B4 at the end of the session and has not answered yet. Ask first,
all four in one message; recommendation yes for each:

1. B4 as the panel's look (the structure of B3 in the match panel's own parts; B3 itself was refused as too dark and not
   like the original).
2. B4b, the monochrome icon set, over B4a, the original sprites. It is new graphics, so it needs a clear yes.
3. Ground swatches in two steps, family then kind.
4. Removing a player also removes their houses and units, as one undo step.

Do not code the panel before the answer.

**Already decided against the B4 pictures.** The white frame on chosen tabs and sub-tabs goes: a chosen button is the game's
own pressed stone button (bevel turned inwards, icon moved by a pixel), with nothing drawn over it. Today's editor draws that
frame too (`side_column.cpp`). The white outline stays only on flat picture fields (houses, swatches), as on the match's
build page. So sub-tabs become small stone buttons that can be pressed; show this on a corrected picture (B5) with the four
questions, and check that pressed is seen at a glance.

**The panel's material** is untracked, in `.claude/heliotrop/returns/`; never stage it, it holds game sprites:
`implementer-panel-b4.md` (the build table, more exact than [editor-panel.md](design/editor-panel.md); its section on
differences says where they part), `panel-b4-*.png`, `panel-icons.png`, and `panel-mock/` with the scripts and icons (their
paths point to the old scratch folder). After a yes, move the B4 table into editor-panel.md, record the panel and the icons
in `deviations.md`, and add the icon licence (Phosphor, MIT) to the third-party notices.

**How the owner judges looks.** Vanilla first: the game's own buttons, sizes and brightness. A strict order from top to
bottom: players, tabs, smaller sub-tabs, content. Few things at once, air, colour only where it means something, and a
picture that tells what a button does. Overlays show only what the map cannot show.

**Traps.**

- The build takes far longer than the tests (about 115 s against 19 s), and the owner finds the runs long: settle looks on
  pictures, build only what a slice needs, one check at its end.
- The lobby has 12 places, a map may have 24 players; the rest can only be computer players. A player added in the editor has
  no computer settings, so nobody plays it in a test match until phase 12.
- Pass a frame's `elapsedMs` to the height brush once, not once per point of the pointer's path as the kind tool does.
- The runs over every installed map are hidden behind `[all-maps]` (15 minutes); run them after a change of the map format.

**Start with.** The B5 picture and the four questions, then C4 in small slices: icons, head, tabs and foot first, the Terrain page second. C1's
document part (a new map with light variety) can run beside it.
