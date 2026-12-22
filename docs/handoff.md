# Session 215 handover: the editor's panel works; its menu, houses and units come next

**In flight.** No branch is open and the slots are free. `main` passed the full quick suite (1832 tests) at 0f7761c6; only
documents came after it. The editor has its accepted panel with the pages Terrain kind, Height and Players; Deposit, Tree,
Object, Town and Menu still have empty or partial pages.

**Open decisions.** Ask first, both in one message:

1. A new map with light random variety (hills, grass kinds, trees): move it to the generator, so that the editor makes only
   plain grass (recommended), or keep the option. `mapdoc::newMap` can do both. Until the answer, build C1 without the
   option.
2. The owner has not yet played with the Height and Players pages; ask what felt wrong.

**What the owner decided about the editor.** It is a plain set of tools: no resource counts, no advice, no comparison of
players; that belongs to the generator. The problems button shows only faults of the map itself. A yellow title stands right
above the content it names, never between two rows of buttons. Stone buttons lead somewhere or act, dark outlined fields are
picked from a set. Controls and swatches share the left edge; nothing hangs centred between left-aligned rows. Everything
that can be shown at once is shown at once: a second step hidden behind the first was not understood. Exact values are in
[editor-panel.md](design/editor-panel.md).

**Looks before code.** The Units page (B2) has no design and does not fit at 768 px in Remake's layout, so it needs pictures
to choose from; the owner asked for turning a placed group and changing its size. The Menu page has a layout in the design
note but no picture. The owner often reads on the phone: send pictures with SendUserFile, and status in the message itself,
because documents cannot be opened there.

**Material for pictures** is untracked in `.claude/heliotrop/returns/`; never stage it, it holds game sprites. `panel-mock/`
has the scripts that compose the panel (`b5/b5.py` is the current one and reads `panel-b3-pages.png` beside it),
`panel-b5-pages.png` the accepted look (its title row is outdated), `panel-c4-town-units.png` the Units page today.

**Traps.**

- A map opened in the editor starts on its last player with the camera in the middle, probably because `chooseLocalHand` in
  `EditorScreen::open` picks a hand without a location; the fix is part of C1.
- No tool brings the editor into a chosen state for a capture. Agents used a temporary patch and removed it; a small start
  option for the tab and the player would pay off before B1.
- Not tried in the running game: hover hints, undo from the Players page, more than 12 players.
- Scripts that agents write have put files into the main checkout from a slot; check `git status` there before each commit.
- Parallel slices conflict in `CHANGELOG.md`; when both sides are kept, look for an older version of a changed line.
- The lobby has 12 places, a map may have 24 players. A player added in the editor has no computer settings, so nobody
  plays it in a test match until phase 12.
- The runs over every installed map are hidden behind `[all-maps]` (15 minutes); run them after a change of the map format.

**Start with.** The two questions, then C1 (Menu page), with B1 (houses, roads, fields) beside it in another slot; pictures
of the Units page can be made meanwhile. The phase ends with C2, the risk audit from the marker in `status.md` and 0.5.
