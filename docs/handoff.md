# Session 213 handover: the editor's column, the layer box and the ground layers are being built

Written while three slices run, in case the session is cut off. If their branches are merged, that part is done.

**In flight.** Check `git -C .claude/slots/slotN status` and `git log main..<branch>` first: an interrupted agent may
have left uncommitted work in its slot, so do not release a slot before looking.

| Slot | Branch | Slice | Left |
|---|---|---|---|
| 1 | `feat/game-editor-column` | S2a | Column works and is committed. Being polished: icons from the original sprites instead of words in the strip and for tools, even margins, visible selected tab and tool, English and Polish texts, tile and height readout, `editor.md`. Its `docs/recon/map-editor-recon/s2a-handover.md` lists what each later slice fills |
| 2 | `feat/gizmo-box-look` | C3a | The layer box by "Look of the box and the layers" in [gizmo.md](design/gizmo.md), texts from id 10100 |
| 3 | `feat/sim-ground-layers` | F5 | By [f5-map.md](recon/editor-recon/f5-map.md), except that both layers are required in our format (no derivation for older files) |

**Merging.** Look at the slices' screenshots before merging S2a and C3a: margins, clutter, readable text, both
languages. `main` holds G4, A4 and F3b on top of what `origin/main` has; push only after the full quick suite on the
merged `main`.

**Traps.**

- `mapContentHash` must cover any new or renamed layer file.
- A disabled location still keeps its house locks, unlock rules, map reveals and camera tile; drop them before F8 compares
  lobby starts.
- A computer location without AI settings gets no opponent, and a new map has `playableAsSp` off, so it gets no default
  goals (S2b).
- `.claude/heliotrop/returns/implementer-f3a.md` holds the notes for S2b and F4; delete it once used.
- The orange band at the mountain foot on the map "A New Dawn" in the editor: real lava or a drawing error, being checked
  in slot 1.

**The owner** follows on a phone in this session and gets screenshots of larger pieces there; that ends with the session.

**Start with.** Finish the three branches, then S2b (save, play, return), which completes the editor's skeleton. After it
the work splits into independent tracks: A1, B3, and C1 with C3b.
