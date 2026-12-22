# Session 213 handover: the editor saves, plays and returns; its look comes next

**In flight.** No branch is open and the slots are free. `main` is pushed as a backup at the owner's request, but was never tested
as a whole after F5 and S2b came together: each passed its own checks before merging. Start with the full quick suite on
`main` and fix what it shows.

**What S2c finishes.** [s2b-handover.md](recon/editor-recon/s2b-handover.md) lists the steps and the notes to move into the
designs. Two more files under `.claude/heliotrop/returns/` hold notes no design has yet; move them too, then delete them:
`implementer-f3a.md` (section F4) and `implementer-f5-ground.md` (for A1, F6 and F8).

**Traps.**

- Saving over an existing map writes two files one after the other. A failure between them leaves a map that no longer
  opens, so the player loses the earlier save; S2c fixes it in `kr_map.cpp`.
- A1 writes `ground` with every kind write, in the stroke, the history and the display world's mirror, or saved maps carry
  stale ground under their mountains.
- A disabled location still keeps its house locks, unlock rules, map reveals and camera tile; drop them before F8 compares
  lobby starts.
- A UI agent fills its context at about one slice with screenshots; both S2 slices came back partial. Cut UI work smaller.
- Two slots that both add texts conflict in `ui_texts.json`: give each its own id range (texts exist from 10016 on and at
  10100 to 10145), and check for conflicts before committing a merge.

**The owner's view of the look.** They find the editor's left panel weak: an empty minimap, a strip without a frame of its
own where the swords were, an almost empty page, greyed buttons. The plan they were told: C3b and A1 first, so there is
something real to judge, then C4 with two or three variants in the game, from original sprites, for them to choose from.
Good margins, no clutter, icons rather than words where an original icon is clear, English and Polish.

**The owner is away from the computer** and reads the chat on a phone. They want screenshots in the next session too, after
each larger visible piece, looked at critically before sending; `--screenshot`, `--camera` and `--window-size` (`tools/README.md`) work on the locked computer. Nothing
of phase 10 has been tried by hand yet.

**Start with.** S2c, with C3b and A1 beside it in other slots once the suite is green.
