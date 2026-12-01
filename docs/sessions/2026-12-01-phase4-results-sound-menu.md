# Session 135: G2–G5, IG1d, IG2, A4–A6, H6

**Done.** Everything below is merged to `main` and pushed. The full check passes on `main` at da05cef: a warning-free build and 1180 of 1180 tests.

| Branch | What |
|---|---|
| `feat/ui-house-lock-look` | H6: a Blocked house with none built shows the lock sprite 41 on the ratios page; the stats page lists a house only when built or unlocked |
| `feat/audio-positional-sfx` | A4: `audio::setListener`/`playSoundAt`, 32 slots, 32-tile cut; `game::SoundDirector` plays `MeleeStrike`, `HouseStruck`, `HouseDestroyed`, `TreeFelled` |
| `feat/game-order-ghosts` | IG1d: queued walk orders draw the march sprite (GUI 511+dir, 519 without), attacks the attack cursor (GUI 457), anchored like the rally flag |
| `feat/game-hold-popup` | G2: `PauseSource::Hold` popup (GUI 556, TX 328–333), Continue releases it for good |
| `feat/audio-sound-rules` | A5: 3/4 and 1/2 rules in `admit`, strike fog gate through `sim::fullyRevealed`, `admitNotice` debounce (not wired yet) |
| `feat/content-default-goals` | G3: default goals for PlayableAsSP maps that are neither special nor coop (`SetCoop`), build or fight mode |
| `feat/scenario-default-goals` | Scenario key `defaultGoals` and two default-goal scenarios |
| `feat/game-ingame-menu` | IG2: Menu tab page, Quit page, Esc rules; Load, Save and Settings shown disabled |
| `feat/audio-unit-voices` | A6: `assets_src/sound/voices.json`, `data::UnitVoiceTable`, select and order speech from `speech.eng` |
| `feat/game-results-screen` | G4: results screen (`PauseSource::Results`, rxGuiMain 7), `Transition::restart`, Quit Yes opens it |
| `feat/sim-result-counters` | G5 (`sim` half): ten per-hand counters in `HandStats`, save version 79, scenario expect keys, three counter scenarios |

**Decisions (orchestrator).**
- Warfare produced follows Remake and counts horses (the `arms` ware group), no deviation.
- Quit Yes after a decided match shows Victory or Defeat, not "Mission canceled", as Remake does.
- `handStatsHold` compares only recountable stats; event counters are not recounted.
- Voices are loose WAVs read at run time like the sound bank; the locale is fixed to `eng` until a setting exists.

**Open.**
- G5's result rows in `game` are not drawn; the results screen's row area is empty.
- The A4 variant pick uses the frame-end tick, so it is not replay-stable; [a7-map.md](../design/sound-recon/a7-map.md) proposes a per-event tick vector in `GameSession` as part of A7.
- A Load match restarts from its save path, which autosave may have overwritten during the match.
- `kLockedSprite = 41` is defined in both `build_panel.cpp` and `ratios_panel.cpp`.
- Scenarios still cannot express time goals or goals on a hand outcome.

**Next.** First the owner's fixes listed at the top of the roadmap (in-game menu buttons drawn with the main-menu background instead of the gameplay one, removing the IG1d order ghosts, the X flash and late road mode after placing a house plan, the missing house sign on a plan placed in pause). Then G5 rows in the results screen, A7 from [a7-map.md](../design/sound-recon/a7-map.md) (`sim` events `ProjectileFired`, `ProjectileNear`; mapping is done), G6, G7, A8m.
