# Review: sound design note

**Target.** [sound.md](../sound.md) (phase 4, uncommitted), against
[research sound.md](../../research/kam-remake/sound.md), [audio.md](../../research/tech-stack/audio.md), the roadmap
section "Dźwięk", [ADR-0003](../../decisions/0003-asset-pipeline.md), [overview.md](../../architecture/overview.md) and
the code at `8b567b4` plus the working tree. Remake's code was not read.

**Verdict: approve with fixes.** The architecture (own `audio` module, translation in `game`, no sim coupling, audio
RNG, runtime MP2 decode proven by slice 1) is sound. Three things must change before the ADR: the asset plan assumes an
importer that does not exist, the catch-up rule drops sounds at normal fast-forward, and the listener geometry is left
unpinned although it sets every positional gain and pan. The slice list needs re-cutting in three places.

## Classification

| Element | Kind | Verdict | Pin with a test / note |
|---|---|---|---|
| Effect catalogue, gains (notice 2, death/battle 4, sow 0.6, stone 1.4...) | Observable | keep | catalogue table lives in `assets_src`, not tested (data copy) |
| 32 slots, no stealing, 3/4 and 1/2 rules, 32-tile 2D cut, 100 ms notice debounce | Observable | keep | pure admission function test: 31/32 active, 23/24 attenuated, 15.9/16 tiles at 16 active, 99/100 ms |
| Fog rule for battle sounds | Observable | keep | belongs in `SoundDirector`, not in `audio` (slice 4 lists `audio`) |
| Voices: own units only, triggers, uniform pick, citizen borrow table, backup folders | Observable | keep | borrow table and backups are game data: `assets_src` JSON (F5) |
| Attack alerts 20 ticks, reset on view | Observable | keep | with the alerts/HUD message slice |
| Music playlist, track 0 into mission, wrap, shuffle except slot 0, fade 2 s, off/on | Observable | keep | playlist order and shuffle invariant (slot 0 fixed, current kept) as a unit test |
| Options 0..20 default 10, live apply, persistence | Observable | keep | settings round-trip with the new fields (existing settings test) |
| Falloff inverse ref 4 / max 32 / rolloff 1, pan by X | Internal in Remake, audible | keep, but pin geometry (F3) | |
| OpenAL / BASS backend, file probing, `count.dat` | Internal | replace (miniaudio; index without `count.dat`) | |
| Visual RNG for picks, sim RNG for battle cry | Internal | replace by audio-side pick (note), see F8 | |
| Translation of events in `game::SoundDirector` | Internal | keep | |
| Custom active list over `ma_engine` | Internal | keep | as a pure function (F6) |

## Findings requiring note changes (ranked)

**F1 [major] Assets: there is no importer.** `tools/asset_import` does not exist (only `tools/market_ratios`); the game
reads Remake files at runtime from `kamDir` (ADR-0003 point 7, `src/game/src/game_ui.cpp:41-75`,
`startup_assets.cpp:19-20`), and maps are copied at configure time by `cmake/KrMaps.cmake`. The note's Assets
paragraph and slices 1, 2 and 5 ("importer copies `Music/`", "importer in `tools/asset_import`", "loose WAV import")
silently require building the whole importer, far over 300 lines. Fix: follow the current shortcut. A `data` parser
`data::readSoundBank(path)` turns `sounds.dat` into neutral mono PCM buffers with the props rate (no WAV writing);
voices are read from `kamDir/data/sfx/speech.<loc>/` with counts from one directory listing at load (cheap, no
`count.dat`); music is streamed from `kamDir/Music/` in name order. Semantic names, citizen table and backups come from
`assets_src/sound/*.json`. The importer, when it comes, moves these files like the others. The `sounds.dat` parser is
a critical test (real data under `KR_KAM_REMAKE_DIR`: 78 named ids load, rates from props differ from the header for at
least one id).

**F2 [major] Catch-up rule drops audible sounds.** `GameSession::advance` runs up to `5 x speed` ticks per frame
(`src/game/src/fixed_step_loop.cpp:36-37`, `fixed_step_loop.hpp:24`). At x10 and 60 fps a frame carries ~1.7 ticks,
at x6 and 30 fps 2; "events of the last tick only" loses 40-50 % of strikes, deaths and tree falls during normal
fast-forward, and every second sound at x1 below 10 fps. Remake plays every tick's sounds. Fix: route all
`frameEvents()` (already the concatenation of the frame's ticks, `game_session.cpp:45, 63-64`) through the admission
rules; the 32/24/16 limits already bound a stall burst. Pause gives zero ticks and so no events, as the note says.

**F3 [major] Listener geometry unpinned.** The note says "fixed height"; the research gives 24 tiles (S:363-370). With
reference 4 and the listener 24 above the plane, every attenuated sound is already at 3D distance >= 24, gain
<= 4/24, and the pan angle is shallow; a different height changes loudness and pan of every world sound. Fix: pin
listener at (cx, cy, 24), sources at (x, y, 0), miniaudio default orientation (forward -Z, up +Y) so stereo follows X
only; 2D distance for the 32 and 16 tile rules, 3D for falloff. Also open: OpenAL clamps the final source gain to
`AL_MAX_GAIN` 1 by default (uncertain whether Remake changes it), which decides whether the notice's gain 2 is louder
than a click; mirror with `ma_sound_set_max_gain(1)` and include it in the listening check.

**F4 [major] Slice cuts.** (a) Slice 6 spans `data`, `menu`, `audio` and `game` and needs the in-game menu
([ingame-menu.md](../ingame-menu.md)) and mission end ([mission-goals-end.md](../mission-goals-end.md)) for the next
button and victory/defeat fades: split into 6a settings + options page + live volume (menu, data, game) and 6b
playlist (shuffle, next/previous keys, fades), with the fades and the button gated on those notes' slices. (b) Slice 7
(work, worker steps, archery, battle cry, ~10 event kinds plus a per-house-type step table) is over 300 lines: split
into 7a combat (projectile launch/hit, battle cry) and 7b economy (house work, worker steps). (c) Slice 3 without any
limit can stack hundreds of strikes in a battle on its first in-game check: move the 32-slot cap and the 32-tile cut
(a few lines) into slice 3; slice 4 keeps 3/4, 1/2, fog, debounce.

**F5 [minor] Game data in code.** The house work table (house type, phase, step, sound, gain), worker step sounds, the
citizen borrow table and backup folders are game data (CLAUDE.md "Game data lives in data files"); the note puts the
citizen table in "the importer" and says nothing for the others. Name `assets_src/sound/` files for all of them.

**F6 [minor] Testability of the limits.** Name the admission rule as a pure function (active count, attenuated,
2D distance, effect id, now ms -> admit/drop) in `audio`, tested without a device; `Audio` itself should accept an
`ma_engine` with `noDevice` for tests, since CI or a test run may have no output device.

**F7 [minor] Event details the director must handle.** `RangedAim`, `UnitTrained`, `MarketTraded` carry ids, not
positions (`src/sim/include/kr/sim/world_event.hpp:56-61, 157-168`); read after up to 50 ticks, an id can be stale:
look up the position and skip on a dead handle, or carry the tile in new events (preferred for slice 7 events).
`UnitDied` includes animals (`world_event.hpp:20`): no death voice for them. `HouseStruck` (strike on a house) and
`PlanRejected` for the local hand (`sfxCantPlace`) exist but are not in any slice: add to slice 3.

**F8 [minor] Picks: stateless hash instead of an audio RNG.** Same observable distribution, but a pick from a hash of
(tick, entity id, event kind) gives identical sound in replays and on every MP peer, and deterministic cue output in
tests, with no RNG state. Keep a small audio RNG only for shuffle.

**F9 [minor] Click sound path.** Menu and panel each own and update a `UiTree` (`src/menu/src/menu.cpp:81`,
`src/game/src/panel_ui.cpp:158`); "ui click hook through game" needs both to report clicks (e.g. a `clicked` list in
`ui::UiUpdate` surfaced by `menu` as a request). Name both files in slice 2.

**F10 [minor] Workflow items for slice 1.** It changes FetchContent, so the contract wants a `verifier` run; add
`MINIAUDIO` to the `FETCHCONTENT_SOURCE_DIR_<NAME>` list in the contract's Checks and to README's dependencies. Confirm
the licence from the 0.11.26 header (audio.md marks it unverified). Update overview.md's audio row and the "Stan w górę"
rule: `game` translates sim events; `audio` links `core` (and `data` if F1's parser output is passed directly).

**F11 [minor] Small precision.** Options sliders and checkboxes are at `options_page.cpp:108-112`, not 107-111. Remake
polls track end once a second (research M:362-371), so a gap of up to 1 s between tracks is Observable; the note starts
the next track at once. Either keep the gap or list "no gap" as a trivial deviation.

## Specific judgements

**`audio` on `core` only, `SoundDirector` in `game`: keep.** `game` already has the events, camera, fog and input;
`audio` reading `WorldEvent` would need the camera and local hand anyway. Taking only `core` is fine; `data` is allowed
if the bank parser lives there (F1).

**Determinism, MP, replays: holds.** `SoundDirector` reads `frameEvents()` after the ticks; nothing writes sim state;
picks leave the sim RNG (battle cry moves from sim RNG to audio side, internal). Voices fire on local input, before
lockstep delay, as in Remake.

**Threads and voice chat: holds,** provided `Audio` owns device creation: miniaudio lets `ma_engine` run on a
caller-made device (`ma_engine_config.pDevice`, or `noDevice` + `ma_engine_read_pcm_frames` in our own duplex
callback), which is the voice-chat path. State it so slice 1 does not hard-wire the engine's internal device.

**MP2 plan: keep, with one cheaper fallback step.** Before transcoding, try forcing the MP3 backend
(`ma_decoder_config.encodingFormat = ma_encoding_format_mp3`, or the resource manager's equivalent) in case only
extension-based detection rejects `.mp2`; whether miniaudio's embedded dr_mp3 is built with `DR_MP3_ONLY_MP3` is
unverified and is exactly what slice 1 settles. Transcoding fallback needs owner consent for an encoder, as written.

## Open questions

1. *MP2 route.* Runtime decode, verified by slice 1; forced MP3 format before transcoding.
2. *Falloff and pan.* Agree, with F3's geometry and max gain pinned; listening check by the owner.
3. *Where translation lives.* `game`.
4. *Catch-up ticks.* Disagree: all events of the frame through the limits (F2); none during pause.
5. *Voice locale.* UI language code (same codes as `speech.<loc>`), then English.
6. *Message notice and alert.* Defer to the HUD message slice; slice 8 depends on it.

## Deviation proposals

| Proposal | Judgement |
|---|---|
| Mute on focus loss | reasonable, low risk; propose as an option-free default only if the owner wants it |
| Cross-fade between tracks | low value, changes the feel; rank last, and decide together with the 1 s gap (F11) |
| Separate voice volume | needs a new slider outside the original layout; drop or fold into the options grid proposal |
