# Session 130: menu polish, live resize, phase 4 research

**Done.** All merged to `main`; quick suite green (1123).

| Branch / commit | What |
|---|---|
| `feat/menu-options-layout` 69e83b2 | Options page in Remake's full layout: helmet (`addHelmetDecor`), every section at Remake's position, unimplemented rows as disabled placeholders, borderless checkbox in Resolution, Back at `bottomLine`, live Autosave toggle (read at match start) |
| `feat/platform-live-resize` 66a9e99 | `Window::setModalFrameHandler`: the window proc is subclassed, a 16 ms timer runs during Windows' size/move loop, and `Shell::liveFrame` renders and advances the sim there ([#54](../design/deviations.md#d54)) |
| `fix/ui-button-texture-anchor` abe773d, 5c83db9 | button stone texture anchored to the page origin instead of the screen, so it no longer moves with the window width and still continues under neighbouring buttons ([#53](../design/deviations.md#d53)) |
| `fix/menu-ui-polish` 5bcf337 | per [ui-polish-map.md](../design/main-menu-recon/ui-polish-map.md): drop list flags at native size and a 20 px scroll bar above `kDropRows` rows; column list second line `FontId::Grey` tinted 0xFFB0B0B0; Load page rows 20 / header 24, mode icon column, header sort (first click descending, Date descending = newest, [#55](../design/deviations.md#d55)), default A–Z by name |

Phase 4 research (Remake, in `docs/research/kam-remake/`): [mission-goals.md](../research/kam-remake/mission-goals.md),
[house-unlock.md](../research/kam-remake/house-unlock.md), [gui-ingame-menu.md](../research/kam-remake/gui-ingame-menu.md),
[mission-end.md](../research/kam-remake/mission-end.md), [sound.md](../research/kam-remake/sound.md); library comparison
[audio.md](../research/tech-stack/audio.md) recommends miniaudio 0.11.26 (owner's choice pending).

**Decisions taken in the session.** Owner: button texture fixed to the button (#53); live resize without freezing
the sim (#54). Orchestrator: texture anchored to the page rather than to each button, so the look at 1024×768 is
Remake's; Options Controls at y 193 and Gameplay at 356 as Remake's code computes them (the map's 198/361 were wrong);
Videos section always shown; Load sort fixes Remake's inverted Date order (#55).

**Next.**

- Owner after the session: miniaudio 0.11.26 chosen; Options section heights must follow wrapped captions (the long Polish Gameplay rows overflow the bevel); Asian fonts still missing; grid rework proposed as [#56](../design/deviations.md#d56).
- Menu leftovers, one slice: own-text overlay `assets_src/texts/ui_texts.json` ([m10-polish-map.md](../design/main-menu-recon/m10-polish-map.md) section 3) for "Full screen (borderless)", the load error and invalid-save texts and "Reimagined"; Asian fonts checkbox (section 4); `buildId` empty; deleting the remembered last save leaves its name in settings. Load mode icon always shows build (657): saves store only `MissionMode::Single`, a fight flag in the save header would fix it. Optional cursors per [cursor-map.md](../design/main-menu-recon/cursor-map.md).
- Phase 4 design notes from the research, then review and ADRs with slice lists: goals and mission end (one note), unlock tree (`houses.json` `releasedBy` already holds Remake's table; script blocks from `.dat`), in-game menu and pause, sound. The owner picks the audio library first; open points there: Remake's music is MP2/MP3 (check the chosen decoder handles MP2, or transcode at import), effects are WAV banks in `sounds.dat`.
