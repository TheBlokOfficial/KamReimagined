# C4 panel shell: handover

State: the code is committed, formatted and warning-free; the full quick suite passes (1828 tests, 1 skipped).

Left to do:

1. Look at `panel-c4-terrain-2.png` and `panel-c4-town-9.png` (main checkout, `.claude/heliotrop/returns/`) beside
   `panel-b5-pages.png`. Neither has been viewed. Check in particular the pressed face, the icons' placement, the number
   in the player squares, the layer count with its plate (only visible with a layer on) and the foot lines.
2. Capture the Players tab with 2 and 9 players, and Terrain and Town with the other player count.
3. Fix differences, then tick the build table rows against the captures.

Capturing: a script at `%TEMP%\claude\s\046582598578\scratchpad\cap.ps1` runs `--editor` with `--frames` and
`--screenshot` and posts mouse clicks to the window (`-Map new -Out <png> -Clicks "x,y;x,y"`). The plus of square k is
at (8+23*(k%8)+10, 192+23*(k/8)+10); the tabs' centres are at x 30+46i, y T+18 with T = 221, 244, 267 for 1, 2, 3 rows.

Not in the code: a test of the icon loader (a missing file shows as a blank button and a warning in the log).
