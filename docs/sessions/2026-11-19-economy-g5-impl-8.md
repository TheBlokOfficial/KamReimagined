# 2026-11-19: session 111, economy G5 implementation 8

## Scope

Eighth and last G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8). The rest of the slice queue (8b-4b, 21b, 25, 20) is merged to
`main` (bcd6722). Code maps are in `docs/archive/recon/economy-g5-recon/slice{8b4b,20,21b,25}-map.md`. The full check on the
combined `main` before the last merge passed with 1071 tests, and the quick suite after it passed with 1065.

## Done

- **8b-4b.** Nine scenarios pin TakeOut evacuation of a store and a barracks, the no-take-out flag in both, and
  `storeBarred`. A complete Delivery barracks takes the arms. A barracks site, a Closed or TakeOut barracks, or one with
  the ware refused does not block the store. The site case needs a sawmill, because the barracks unlocks with it, and
  a builder to fence the site. No bug was found.
- **21b.** On the woodcutter page a 32×32 mode button cycles the mode (LMB forward, RMB back). Three flat mode entries
  of 142×16 at x 38, y 64/80/96 use `.down` for the current mode, and the Delivers lines move down by 34 px. Remake gives
  no spacing for the entries.
- **21c.** The scenario order `setWoodcutterMode` and the house read `woodcutterMode` are added. Scenarios: Fell only
  never plants, Plant only never cuts, and Plant only with no spot reports `noTrees` and then returns to plant and
  fell.
- **25.** The armor workshop refuses timber or leather through the existing `SetHouseAccept`, with no save bump. A new
  data flag `inputToggle` in `houses.json` marks it. Queued demand stays, no new pairing happens and a serf in flight
  turns away. Shift (`all`) is ignored there, as in Remake. In the panel, a left click on an input row toggles the ware
  and a red triangle marks a refused one. Two scenarios cover it.
- **20.** A hungry worker (condition below `hungryBelow`) gets the inn icon on a disabled worker button. The
  closed-for-worker button shows the same icon but stays clickable. Damaged complete houses draw Fire1..FireN
  cumulatively, at a level of `MaxHealth / 8`, after the other house layers. The research is in
  [g5-barracks-armor-panel.md](../research/kam-remake/g5-barracks-armor-panel.md) under "House fire in the world".
  The repair, demolish and site pages already matched P7 and P8.

## Decisions taken without the owner

- The repair button stays owner-only. The design note's "every complete house" is read as every own house.
- The hungry test applies to a worker inside or away. Remake research does not settle it.
- Markets show no fire, because they have no fire loops in `houses.dat`.

## Open

- Woodcutter scenario "Fell only with a full trunk output gets no plan" is not written.
- No hint for the armor workshop rows. The Remake hint was not looked up.
- Older open points of [session 110](2026-11-18-economy-g5-impl-7.md) still stand: hint 1260, the `populate()` helper
  without field stages, the OER07 animals.
- The agent worktrees under `.claude/worktrees/` from this session are merged and can be removed.

## Next steps

1. The owner checks G5 in the game (the roadmap list) and closes the stage.
2. The code review session, whose unreviewed scope keeps growing, or the next stage.
