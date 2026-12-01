# Owner audit: quiet and missing sounds

Pinned to commit `c09d620` (main). Read-only diagnosis. Remake = `D:\Projekty\kam_remake_ref` (untrusted, not run).

## 1. Volume

**Gain chain (ours, Internal).** `Settings.audio.sfxVolume` 0..20 (`src/data/include/kr/data/settings.hpp:54,57`, default 10) -> `applyAudioSettings` = value/20 (`src/game/src/shell.cpp:113`) -> `sfxGroup` volume (`src/audio/src/audio.cpp:384`) -> per voice `ma_sound_set_volume(gain)` (`audio.cpp:358`) -> miniaudio inverse-distance spatializer for world sounds (`audio.cpp:350-356`).

**Remake (Internal).** Default SFX 0.5 (`KM_GameSettings.pas:411`), slider linear position/max (`KM_GUICommonOptions.pas:665`). Source `AL_GAIN = aVolume * fVolume` (`KM_Sound.pas:656`); ref 4, max 32, rolloff 1 (`:670-672`); listener height 24 (`:368`). Same default, same linear mapping, same geometry as ours: these are not the cause. Remake lets AL_GAIN exceed 1 (OpenAL clamps only the final product to AL_MAX_GAIN 1).

**Cause 1, Observable: gains above 1 are thrown away.**
- `Audio::playSoundAt` clamps gain to `kMaxGain` = 1 (`audio.cpp:377`, `spatial.hpp:16`). Unit voices (battle cry, death) ask for 4 (`sound_director.cpp:31,250`): Remake 4 x 0.5 x atten, ours 1 x 0.5 x atten. Four times quieter. House work and worker steps with `gainPercent` > 100 (`sound_director.cpp:143,171`) are clipped the same way.
- `Audio::playSound` hard-codes gain 1.0 (`audio.cpp:367`; no gain parameter, `audio.hpp:81`). Message notice should be 2 (`KM_Game.pas:1706`, also 4 at `KM_InterfaceGamePlay.pas:2054`); the director's own comment admits the clamp (`sound_director.hpp:83`). Remake at 0.5 SFX: 2 x 0.5 = 1.0 (full); ours 0.5. UI cantPlace is gain 4 in Remake.

**Cause 2, Observable: world sounds at gain 1 are inherently about 0.08 at the default.** Listener height 24, ref 4: attenuation 4/(4+20) = 0.167 at the centre of the view; x 0.5 setting = 0.083. Remake has the same formula (assumed OpenAL default model, `sound.md:43`), so this equals Remake on paper. Inference: Remake's loudness comes from gain 2-4 on the important sounds (Cause 1) and from the 8-bit samples being loud. Not verified by ear.

**Not the cause.** WAV import keeps full scale: 8-bit `(v-128)*256`, 16-bit raw (`src/data/src/sound_bank.cpp:62-65`); no normalisation, no gain on import. Rates come from the props table (`sound_bank.cpp:127-141`). Music group is separate (`audio.cpp:81-82`).

**Unverified (Internal).** miniaudio's mono-to-stereo spatializer pan law may reduce level more than OpenAL's for off-centre sources (`ma_spatializer_process_pcm_frames`, `build/debug/_deps/miniaudio-src/miniaudio.h:52534`, not read).

## 2. Coverage of player UI and world actions

Remake IDs: sfxPlaceMarker = 8, sfxClick = 9, sfxCantPlace = 30, sfxMessageOpen = 31, sfxMessageClose = 32, sfxMessageNotice = 33 (counted from `KM_ResSound.pas:14-43`; 9 and 33 match ours at `shell.cpp:40`, `sound_director.cpp:19`).

| Action | Remake | Ours |
|---|---|---|
| Road/field/wine plan placed | PlaceMarker 8, on click (`KM_Hand.pas:1214,1259`) | MISSING: `game_input.cpp:782-787` (`visitDragTile` enqueues, no sound) |
| Plan removed by drag/click, erase of own plan | Click 9 (`KM_Hand.pas:1252,1372,1397`) | MISSING: `game_input.cpp:784,842-843` |
| Plan rejected (cannot place, drag over blocked tile) | CantPlace gain 4 (`KM_Hand.pas:1228,1263`) | MISSING: `visitDragTile` rejects silently (`game_input.cpp:778`) |
| House plan placed | PlaceMarker (`KM_Hand.pas:1306`) | MISSING: hook comment `game_input.cpp:825` |
| House plan invalid | CantPlace 4 (`KM_InterfaceGamePlay.pas:4013`) | MISSING: `game_input.cpp:830` |
| House plan removed | Click (`KM_Hand.pas:1349`) | MISSING |
| Erase on nothing / fogged tile | CantPlace 4 (`:4045,3951`) | MISSING: `game_input.cpp:845` |
| Erase on own house, opens demolish confirm | Click (`:4033`) | MISSING: `game_input.cpp:838-840` |
| Rally point unreachable | CantPlace 4 (`:4085`) | MISSING: `game_input.cpp:995` |
| Panel and menu buttons | Click | Played: `panel_ui.cpp:609` -> `shell.cpp:275-288` |
| Message log open/close | MessageOpen/Close (`:2076,2063,2085`) | Not found in src (no call site) |
| Message notice | gain 2 and 4 | Played for 3 sim events at gain 1 (`sound_director.cpp:493-499,350`); troop hungry, scripts not wired (`sound_director.hpp:83-86`) |
| House destroyed | HouseDestroy, fog gate (`KM_Houses.pas:745-748`) | Played (`sound_director.cpp:461`) |
| Beacon, chat open/close/arrive, error | sfxnBeacon, sfxnMPChat*, sfxnError | Not wired (MP and chat: out of scope without them) |
| Victory, defeat, peace | Misc wavs + fade | Victory/defeat played (`:500-503`); peacetime: no call site found |

Placement plans are issued by the shell input layer, which has no handle to `Audio` or `SoundDirector`; the only UI sound route is `ui::ClickSound` taken in `Shell::playClicks`. A new route is needed (see fix list).

## 3. Silent drops of wired sounds

- `fullyRevealed` is a stub returning true (`src/sim/src/combat_policy.cpp:21`): no drops, no fog yet. Not a cause.
- 32-slot and 3/4, 1/2 rules (`spatial.hpp:38-49`) are applied at start in `startVoice` (`audio.cpp:330`); `activeSounds()` reaps ended voices first (`audio.cpp:317`). Logic matches the research; not observed to misfire (no device test run).
- Events: `m_frameEvents` is cleared per frame and filled per tick (`src/game/src/game_session.cpp:46-47,78-79`); a paused frame is held, not replayed (`match_screen.cpp:280-282`). Events reach `onFrame` (`match_screen.cpp:332`). No loss found.
- Missing file in bank: `loadEffect` skips silently (`sound_director.cpp:89-95`); clips are loaded only for the ordinals listed in the constructor and the JSON tables. Not verified that every ordinal in the JSON tables exists in `sounds.dat` (binary, not read). Loading failures print to stderr only for tables, not for clips.
- `playSound` for UI returns void and ignores `admit` failure (`audio.cpp:366-368`): a click is dropped silently at 32 active voices.

## Fix list

1. `src/audio/include/kr/audio/audio.hpp:81` and `audio.cpp:366-378`: give `playSound` a gain parameter (default 1); in `playSoundAt` clamp to a large cap (e.g. 8) instead of `kMaxGain` and apply OpenAL's final clamp (volume x attenuation <= 1), e.g. set the voice `max_gain` accordingly or compute the attenuation at start. `spatial.hpp:16` constant changes meaning. ~25 lines.
2. `src/game/src/sound_director.cpp:350`: `playSound(id, 2.0F)` for the notice. ~3 lines.
3. New UI-sound route for plans: either a `SoundDirector::onPlanAction(Kind)` called from `GameInput` through a small callback or event list (`takePlanSound()` like `takeClickSound`) polled in `Shell::playClicks` (`shell.cpp:275`). Load ordinals 8 and 30 (add to the constructor list at `sound_director.cpp:70-72`). ~60 lines.
4. `src/game/src/game_input.cpp:782-787, 822-846, 995, 838`: raise PlaceMarker (placed), Click (removed, open demolish confirm), CantPlace gain 4 (rejected, fog, nothing to erase, rally). Drags should play once per placed tile as Remake does per tile. ~30 lines.
5. Message log open/close (31, 32) in the panel when the log exists. ~15 lines, after the HUD message slice.

Owner decision candidates: none (Remake parity, no visible deviation).
