# Session 137: G6b, G8, A8b, A10, side panel, test speed

**Done.** Everything below is merged to `main` and pushed. The quick suite (`-LE "slow|gpu"`) passes on `main` at 34c35a5 (1165 of 1165); the full check was not run this session (the `chore/tests-speed` slice ran it green in its worktree, 1196 of 1196).

| Branch | What |
|---|---|
| `feat/game-charts` | G6b: four chart tabs on the results screen (Army, Citizens, Houses, Resources; last three disabled in fight missions), chart control, spoiler rule, ware colours in `wares.json` |
| `feat/audio-worker-steps` | A8b: `assets_src/sound/worker_steps.json`, `data` parser, `WorkerStepSound` event, director dispatch behind the fog gate |
| `feat/audio-attack-alerts` | A10a: `HandAttacked{owner, kind, tile}` at melee step 1, ranged launch and house damage; `game::AlertTracker`; spoken alerts |
| `feat/audio-notice-fade` | A10b: message notice (ordinal 33) on `HouseUnstaffed`, `HouseExhausted`, `WareOrderCompleted`; victory/defeat sound with music fade and unfade |
| `feat/game-goals-page` | G8: Goals button on the Menu page, `describeGoals` from public `sim` getters, progress as "N left" |
| `feat/ui-stats-layout` | Statistics page: locked houses shown again (H6 had hidden them), `World::idleWorkers`, serf and builder double tiles with `idle/total` (deviation #60) |
| `feat/ui-tab-layout`, `fix/ui-side-panel-polish`, `fix/ui-stats-tiles` | Shared side-page layout constants, label spacing, pressed tabs instead of the back arrow (deviation #61), one tile width on the Statistics page, separate serf and builder tiles |
| `chore/tests-speed` | Scenario files sharded into 6 quick cases plus one case per slow file; quick suite excludes `gpu`; README shows the game-only build (`--target kam_reimagined`) |

**Decisions (orchestrator).**
- Slow test runs came from parallel worktree builds competing for the CPU; on an idle machine the quick suite is ~13–15 s. One ctest test per scenario file was slower (game data reloaded per process), so the files are sharded instead.
- G8 progress reads "N left"; "N of M" would need new saved state.
- The Quit page keeps Remake's stacked buttons (Remake has no side-by-side pair); only the gap was closed.
- Esc on a Menu sub-page goes back to the Menu page (Remake closes the whole menu), part of deviation #61.
- Unit tiles on the Statistics page grew from 26 to 30 px to match house tiles.

**Open.**
- G6b: fight mode is detected from `world.chartPeriod()`; equal-colour AI hands are not summed; non-local hands are labelled "Player N" in English.
- A10b: the notice plays without its gain 2 (no gain parameter in `Audio::playSound`); script-message gain 4 needs that overload. The fade counts wall-clock time.
- `kSidePageLabelHeight` 16 is an estimate; Statistics and Ratios pages have no title any more.
- Full-run time is dominated by a few `[slow]` single-process cases (campaign houses 111 s, mission units 98 s); sharding them would shorten the full check.
- Carried over: A8c, school ding phase, `kMaxGain` clamp, a Load match's save path, `kLockedSprite` defined twice, scenarios without time or outcome goals.

**Next.** IG3–IG6 (save catalogue, Load and Save pages, settings in game), A8c, then the risk audit at the end of phase 4.
