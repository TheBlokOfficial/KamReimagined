# Session 136: owner's fixes, G5, G6a, G7, A7, A8a, A9

**Done.** Everything below is merged to `main` and pushed. The quick suite passes on `main` at abe41af (1179 of 1179); the full check (with `[slow]`) was not run this session.

| Branch | What |
|---|---|
| `fix/game-remove-order-ghosts` | IG1d order ghosts removed (owner's request) |
| `fix/game-button-style` | `UiTree::addGameButton`: in-game Menu, Quit page and hold popup buttons draw rxGui 402 (Remake bsGame); SP results buttons stay metal rxGuiMain 9 |
| `fix/game-plan-placement` | The build cursor switches to road in the click's frame (no X flash); plan tablets and `cycleHouse` read the pending view, so a plan placed in pause shows its sign at once. Cause was IG1c (2f37f47) on top of 07bf6d3's deferred road switch |
| `feat/game-result-rows` | G5 rows: ten rows on the results screen, layout from Remake |
| `feat/game-midgame-stats` | G7: Statistics-tab button opens results mid-game ("Mission time", "Back to game", no Restart); autosave when Won/Lost results open |
| `feat/audio-combat-sounds` | A7: `ProjectileFired`, `ProjectileNear`; bow/crossbow/sling sounds, battle cry, death voices; variant pick uses each event's own tick (`GameSession::frameEventTicks`) |
| `feat/sim-chart-sampling` | G6a: per-ware produced counter, chart sampling (150 ticks, 30 in fight missions), history saved, hash only of the newest sample, save version 80, one fight-mode flag in `assembleMatch`, scenario key `chartSamples` |
| `feat/audio-house-work` | A8a: `assets_src/sound/house_work.json`, `data` parser, `HouseWorkSound` event, `SoundDirector` gain overload, fog gate for economy sounds and `TreeFelled` |
| `feat/audio-playlist` | A9: `audio::Playlist`, next/previous, gap, shuffle from settings, music block on the in-game Menu page; fade is API only |

**Decisions (orchestrator).**
- All economy sounds are fog-gated as in Remake; [sound.md](../design/sound.md) line 20 updated.
- House work sound steps use the step Remake's `MakeSound` sees (before its increment).
- `assembleMatch` reads the `.dat` of every map so SET_TACTIC sets goals, mode and chart period alike.
- The finish autosave runs whenever Won/Lost results open, so Continue then Quit saves twice; accepted.

**Open.**
- G6b: ware colours (wares.json has none), chart control, four tabs, spoiler rule; see [g6-map.md](../design/mission-goals-recon/g6-map.md).
- A8b worker steps, A8c beast noises and market trade (Trade.wav needs its own loader); see [a8-map.md](../design/sound-recon/a8-map.md).
- The school ding's phase alignment with Remake is unverified; `loadSimData` does not check sound steps against frame counts.
- A9's victory/defeat fade has no caller until A10; shuffle and fade are untested.
- Gains above `audio::kMaxGain` (death voices 4, house work 1.4–1.5) are clamped until the owner tunes it.
- Carried over: a Load match restarts from a save path autosave may have overwritten; `kLockedSprite = 41` defined twice; scenarios cannot express time goals, hand-outcome goals or events.

**Next.** G6b, A8b, A10, then G8 and IG3–IG6.
