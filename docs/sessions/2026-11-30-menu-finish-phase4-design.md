# Session 131: main menu finished, phase 4 design

**Done.** All merged to `main` (aa74362); quick suite green (1129).

| Branch / commit | What |
|---|---|
| `feat/menu-own-texts` 031f6f6 | own localisable texts `assets_src/texts/ui_texts.json` (ids from 10000, `kr/data/own_texts.hpp`) appended behind Remake's libx chain; "Full screen (borderless)", "Reimagined", the two Load page errors; the remembered last save is cleared when no listed save matches it |
| `feat/menu-asian-fonts` e5163e2 | Asian fonts checkbox: `display.loadFullFonts`, live upgrade through the language switch, downgrade only at restart |
| `feat/save-header-mode` 8599deb | `buildId` filled on autosave; `MissionMode {Build, Fight}` from the map's `fightMode`, Load page icon 658 for fight saves; container version unchanged (old byte 0 = Build) |
| `feat/menu-options-grid` 69eb8f3 | Options page on a reusable `Section` helper (20 px grid, heights from wrapped rows, [#56](../design/deviations.md#d56)); checkboxes wrap via `Control::wrap`; `kPanelY` 54 → 34 |

**Phase 4 design.** Notes, reviews (`docs/design/reviews/`) and ADRs: [ADR-0025](../decisions/0025-mission-goals.md)
mission goals and end ([note](../design/mission-goals-end.md)), [ADR-0027](../decisions/0027-ingame-menu.md) in-game
menu and pause ([note](../design/ingame-menu.md)), [ADR-0028](../decisions/0028-sound.md) sound
([note](../design/sound.md)). House unlock: [note](../design/house-unlock.md) with review "request changes" and
[campaign-house-locks.md](../research/kam-remake/campaign-house-locks.md) (partial: Q2, Q3 open); ADR-0026 is next.

**Decisions.** Owner: #56 accepted; goals as general AND/OR conditions in mission data, visible in game (#57) and
evaluated every tick (#58). Orchestrator: one condition language shared by goals and later mission events; pause has
reasons with one gate, outside the command log (a lockstep message in multiplayer later); Quit opens the results
screen "Mission canceled"; unlock rules per map and hand as "completion of X → lock of Y Granted or Default" (the
reviewer rejected reusing the goal conditions there); audio on `core` only with `game::SoundDirector`, Remake sound
files read at runtime, all frame events through the slot limits; Remake's 1 s gap between tracks kept.

**Next.** See the roadmap: IG1 pause, then goals G1–G2, then the rest; ADR-0026 after the `.dat` lock mapping. Sound
slice A1 updates README, overview and the contract checks for miniaudio.
