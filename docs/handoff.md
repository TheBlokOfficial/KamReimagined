# Session 193 handover: stage 8.2 after 8.2a

**Traps.** After merging a branch into `main` inside a slot (`git -C .claude/slots/slotN checkout main`), detach the
slot (`checkout --detach`), or the main checkout cannot check out `main`. When the owner's game is running,
`build/debug` is locked: agents build in another build dir (`tools/check.ps1 -BuildDir build/<name>`). Slots 1 and 3
are detached at old `main` commits; reassign them with `tools/slot.ps1` (`-Force` for slot2). Tests that need the game
data skip unless `KR_KAM_REMAKE_DIR` is set (`D:\Gry\KaM Remake Beta r16397`).

**Open decisions.** Two look questions for 8.2c (detail in `recon/phase8-recon/8.2c-map.md`), ask before its brief:
(1) the overlay's dim: Remake dims the whole window at 0.4; recommended the P pause's dim (0.27, game view only,
deviation #59) with Remake's banner 160 px above centre; (2) message icons stay usable under the overlay in Remake, but
ours sit under it: recommended blocking them in 8.2c and recording it in `design/deviations.md`. Decided without the
owner (Remake-consistent): 8.2b refuses a Lost hand's commands in solo too, so a defeated solo player after Continue
can no longer give orders; 8.2c's Quit reuses `MenuChoice::Quit`, and the line without names is TX 577 alone.

**Start with.** 8.2b and 8.2c in parallel (disjoint: sim + `GameSession::enqueue` vs match screen UI), each from its
map; 8.2b on opus.

Resume phrase: `ruszaj z 8.2b i 8.2c`
