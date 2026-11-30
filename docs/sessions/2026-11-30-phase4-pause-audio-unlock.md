# Session 132: pause, menu music, house-unlock import

**Done.** All merged to `main` (664d3c6); full check green (1145 tests, no warnings).

| Branch / commit | What |
|---|---|
| `fix/menu-load-list-separators` 677a2d7 | Load page list without row lines; `ColumnListState::showLines` (default on), 1 px selection outline when off, as Remake |
| `feat/ingame-pause` db74814 | IG1: `PauseSource` set in `MatchScreen`, `maySimulate()` gate, `GameSession::holdFrame()`, pause overlay in `ui` |
| `feat/ingame-active-pause` 3810f95 | IG1b ([#59](../design/deviations.md#d59)): sources have `blocksInput`; the P pause keeps camera, panels and orders live, orders run at the resume tick (hash test in `save_file_test.cpp`) |
| `feat/audio-menu-music` b9fdd6b, de7c917 | A1: miniaudio 0.11.26, `kr_audio` on `core`, first track of `<kamDir>/Music` from game start; dr_mp3 decodes Remake's `.mp2` |
| `feat/house-unlock-import` 61f5299 | H1: `tools/asset_import` reads the campaign script frame and `.dat`, writes `data/unlocks/<campaign>/<mission>.unlock.json` (TSK20 only); `loadMapFile` replaces the hand's `.dat` locks with the file's start state |

**Design.** [ADR-0026](../decisions/0026-house-unlock.md) Accepted after a second review (appended to
`docs/design/reviews/house-unlock-review.md`); [campaign-house-locks.md](../research/kam-remake/campaign-house-locks.md)
complete. The roadmap holds the phase-4 slice table with line estimates.

**Decisions.** Owner: #59 active pause accepted. Orchestrator: unlock rules in a generated per-mission file keyed by
the mission's installation path, never a runtime script reader; `tools/asset_import` is a new C++ build tool; H1 folds
the start-house rules into the start state as an interim, idempotent with H4.

**Notes for later.** IG1 leaves keyboard scroll unreleased and P not guarded against a future popup or text focus
(comment in `phaseInput`); the speed-clock animation runs during pause (cosmetic). A1 plays one track once; playlist
and volume are A2/A9. Remake's plan placement checks own and allied plans only, enemy plans coexist and the loser's
plan closes when its worker finds the tile taken; ghosts in IG1c follow the same check.

**Next.** See the roadmap: G1m mapping and G1, alongside IG1c, A2–A3 and H2–H4 where files do not overlap.
