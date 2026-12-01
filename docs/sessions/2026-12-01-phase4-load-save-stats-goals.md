# Session 138: IG3, IG4, A8c, owner fixes from session 137

**Done.** Everything below is merged to `main` and pushed; the quick suite passes on `main` at 3abf656 (1173 of 1173). The full check was not run this session.

| Branch | What |
|---|---|
| `fix/ui-tabs-quit-gap` | Tabs in one strip, Quit 30 px below Goals as in Remake |
| `fix/ui-button-stone-uv` | Side-panel stone buttons sample sprite 402 from their screen position like Remake (`Control::screenStone`, `addSidePage`) |
| `fix/ui-results-layout` | Results screen: picture centred on the menu stone wall (#63), icon-only chart tabs, one margin system, per-tab titles, thinned time axis |
| `feat/ui-goals-page-layout` | Goals page per `docs/design/side-pages-layout.md`: rows, Victory/Defeat groups, All/Any, merged hands, "+N more" |
| `feat/ui-stats-sections` | Statistics page option B (#62): 26 px tiles, six-column grid, economy-chain sections |
| `feat/menu-ingame-load` | IG3: `menu::SaveCatalog`, in-game Load page, load from a match via `closeMatch` |
| `feat/menu-ingame-save` | IG4: `ui::EditBox`, character input, in-game Save page via `SaveAs`, hotkeys off while the page is open |
| `feat/audio-animals-market` | A8c: pig and horse noises (`BeastNoise`), market trade sound (#64) |

Also `tools/check.ps1`: every build and test run goes through it (machine-wide mutex, below-normal priority), recorded in the contract.

**Decisions (orchestrator).**
- Startup loading frame instead of Remake's splash goes to the backlog (owner accepted).
- Beast noises follow the global tick count (no new `House` field); the trade sound is fog-gated (#64, proposed).
- The town hall gets its own block on the Statistics page via a key lookup in `showStats` (placeholder row 100).

**Open.**
- Statistics: house logos may be larger than 26 px and spill out of tiles (Remake drew houses at 30 px); quantity label box overlaps the `+N` box; the town-hall split could move into `statsSlot` rows in the data files.
- IG4 leftovers for IG5: no overwrite check, Enter does not save, no title, `settings.menu.lastSave` not updated by in-match load or save, ASCII-only names, no save-then-load test.
- Goals page: group headings and phrases are plain English code strings; goal times as mm:ss.
- Results: sprite 7 drawn at native size, not checked to be 1024×768; the multiplayer results screen is untouched.
- Side-panel stone shade depends on the panel's y (lighter when the window is too short for the swords), as in Remake.
- Session notes older than 7 days were not archived; many stale agent worktrees under `.claude/worktrees/`.
- Carried over: school ding phase, `kMaxGain` clamp, `kLockedSprite` defined twice, scenarios without time or outcome goals, A10b notice gain.

**Next.** Same goal as this session: finish phase 4 — IG5, IG6, then the risk audit (scope in the roadmap's „Audyt ryzyk”), then clear the roadmap of the slice table and content no longer relevant after phase 4. Run at most three implementers at once.
