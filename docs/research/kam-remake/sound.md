# Sound and music in Remake (r16397)

Sources: `KM_Sound.pas` (S), `KM_Music.pas` (M), `KM_ResSound.pas` (R) in `src/media/` and `src/res/`; `Changelog.txt` (CL). Install: `D:\Gry\KaM Remake Beta r16397` (file lists only; no binary opened). No `Changelog.txt` entry above the r16397 header (CL:17-22) touches sound, so nothing below is post-r16397. The "Fixed SampleRate for original KaM sound effects" entry (CL:70) is older than r16397, so r16397 plays `sounds.dat` at the rate from the props table (Q1).

## 1. Assets and formats

| Item | Location in install | Format | Count / facts |
|---|---|---|---|
| Original effects | `data\sfx\sounds.dat` | one bank, RIFF WAV bodies, mono 8 or 16 bit | indexed 1..Count = `TKMSoundEffectOriginal` ordinal (R:12-68; 78 named ids, `sfxNone`=0). Count lives in the header; not read. |
| Unit voices | `data\sfx\speech.<loc>\<unit>\<speech><N>.wav` | loose WAV | locales seen: ger, pol, eng, cze, fre, spa, rus, ita, hun; 4519 `.wav` under `data\sfx` in total. Unit folders: militia, axeman, swordman, bowman, crossbowman, lanceman, pikeman, cavalry, knights, barbarian, rebel, rogue, warrior, vagabond (R:176-180). Speech names: select, eat, left, right, halve, join, halt, send, attack, format, death, battle, storm (R:188-191). Seen per unit: select0-4, attack0-4, death0-4, send0-4, halt0-2, join0-2, halve0-2, eat0-1, format0-1, left0-1, right0-1. |
| Attack alerts | `data\sfx\speech.<loc>\citizNN.wav`, `townNN.wav`, `unitsNN.wav` | WAV | `town00`, `town01` exist per locale; others not listed. |
| Remake additions | `Sounds\UI\{ButtonClick,Beacon,Error}.wav`, `Sounds\Buildings\MarketPlace\Trade.wav`, `Sounds\Chat\{ChatArrive,ChatTeam,ChatSystem,ChatOpen,ChatClose}.wav`, `Sounds\Misc\{Victory,Defeat,PeaceTime}.wav` | WAV | 12 files, exactly `NEW_SFX_FILE` (R:216-228). |
| Music | `Music\` | 22 x `.mp2` (`01 - Spirit` .. `22 - Journey`), 2 x `.mp3` (`23 - Market`, `24 - Household`) | 24 tracks. Remake scans any `MP3/MP2/MP1/WAV/OGG` (+ BASS `AIFF`) in the folder (M:305-318). |

Rates and bit depths of the loose WAVs are in their own headers; not read here.

**Internal.** `sounds.dat` layout (R:313-376), little-endian:

| Block | Layout |
|---|---|
| Head | `Size: u16`, `Count: u16` (4 bytes) |
| Sizes | `WAVSize[Count]: i32` (0 = empty slot) |
| Tab2 | `i16[Count]`, meaning unknown, unused |
| Per sound I = 1..Count | `flag: i32` (always 1); if `WAVSize[I] <> 0`: 44-byte WAV header (`RIFF`, size, `WAVE`, `fmt `, 16, format u16, channels u16, rate i32, bytes/s i32, block u16, bits u16, `data`, `DataSize` i32), then `DataSize` bytes PCM, then footer of `WAVSize - 44 - DataSize` bytes (LIST INFO, ignored) |
| Props | `n: i32` (400 expected), three i32 (78, 78, 77), `entrySize: i32` (26), then n entries of 26 bytes: `SampleRate i32`, `Volume i32`, 8 x u16 unknown, `Id u16` |

The props table is stored unordered. The real playback rate of sound S is the `SampleRate` of the entry whose `Id = S - 1` (R:509-519); the header rate is wrong for some sounds (CL:70, `FEAT_SFX_ADJUST_SAMPLE_RATE` branch S:632-643). Bit depth 8 or 16 from the WAV header, always mono. `Volume` in props is read but not used by Remake (R:119 comment).

**Internal.** Voice selection by file probing: Remake counts files `<speech>0..N` until the first missing one, per unit and speech type, and caches the counts in `speech.<loc>\count.dat` keyed by the game revision string (R:528-619). Locale folder fallback: locale, then fallback locale, then default (English) (R:299-306). Units whose folder is missing use a backup voice folder (rebel -> bowman, rogue -> lanceman, warrior -> barbarian, vagabond -> cavalry; R:183-186).

**Internal.** Citizens have no voice files. Each citizen type borrows a warrior voice and fixed file numbers (R:195-213), e.g. serf = militia select3 / death1, woodcutter = axeman select0 / death0, farmer = militia select1 / death2, recruit = bowman select3 / death0. Only `select` and `death` exist for citizens.

## 2. What plays when

**Mechanism (Internal).** One `TKMSoundPlayer` (OpenAL, 3D positional) plays everything but music. Each call names an effect id (or file), a world position, an "attenuated" flag and a gain multiplier (S:467-694). Music is a separate stream (BASS or libZPlay, M).

**Positional behaviour.**

| Rule | Value | Source |
|---|---|---|
| Listener | centre of the viewport in tiles, height 24 above the ground | S:363-370, `KM_InterfaceGame.pas:349` |
| Audible radius | attenuated sound with 2D distance >= 32 tiles is dropped, never started | S:139, 505 (Observable) |
| Distance falloff | OpenAL source: reference distance 4, max 32, rolloff 1 (distance model not set in the code read, so the OpenAL default, inverse distance clamped, is assumed) | S:670-672 (Internal, assumed) |
| Pan | OpenAL 3D position; listener orientation not set, so pan follows the X offset by the default orientation (not verified) | S:659-661 (Internal, assumed) |
| Non-attenuated | menu clicks, alerts, own-unit orders: source relative to the listener, no falloff, no pan | S:662-669 (Observable) |
| Loud voices | warrior and citizen voices with a position (death, battle cry) get gain 4, without position (orders, selection) gain 1 | S:719, 763 |
| Fog of war | battle sounds in `MakeSound` start only if the fighter's tile is fully revealed (`< 255` exits) | `KM_UnitActionFight.pas:172` (Observable) |
| Allies | selecting an ally's unit plays no voice | S:701, 742 |

**Concurrency limits (Observable).** 32 sound slots in total (S:12), no slot stealing:

| Condition | Result |
|---|---|
| No slot free | the new sound is not played (S:533) |
| Attenuated and active >= 24 (3/4) | dropped, so slots stay free for menus and troops (S:134, 510) |
| Attenuated, distance >= 16 (half radius) and active >= 16 (1/2) | dropped, near sounds get priority (S:135, 507) |
| `sfxMessageNotice` again within 100 ms | dropped (S:411-418) |
| Script sounds | at most 12 script slots, at most 6 looped (S:13-14, 767-780) |

**Music fade by sounds (Observable).** Victory, defeat and peacetime start sounds are played with "fade music": music fades out over 2000 ms and is restored when the sound ends; no fade when SFX volume is 0 (S:535-540, `KM_Game.pas:1209, 1242, 1806`, M:110). Resume path `UpdateStateIdle` (S:877-892) not read in detail.

**Catalogue (representative; mechanism = event calls `Play(id, position)`).**

| Event | Sound | Rule | Source |
|---|---|---|---|
| Any UI button, hand clicks | `sfxClick` (original) and `sfxnButtonClick` (Remake) | non-attenuated, menu type | `KM_ControlsBase.pas:775`, `KM_Hand.pas:1252` |
| Invalid placement | `sfxCantPlace`, `sfxnError` | non-attenuated | `KM_GameInputProcess_Multi.pas:222` |
| Message notice | `sfxMessageNotice` gain 2 | 100 ms debounce | `KM_Game.pas:1706` |
| House work | per house type, on one animation step of a work phase, e.g. mill `haWork2` step 0 `sfxMill`; sawmill `haWork2` step 1 `sfxSaw`; mines step 5-7 `sfxMine`; smithies `sfxBlacksmithBang/Fire` on 2 steps per phase | attenuated at house position, gain 0.8-1.5 for a few | `KM_Houses.pas:2077-2115` |
| Swine/stable | random of Horse1-4 / Pig1-4 | random | `KM_HouseSwineStable.pas:79` |
| Builders, farmers, wood and stone | `sfxHouseBuild` (step 3), `sfxDig`, `sfxPave`, `sfxCornCut`, `sfxCornSow` (gain 0.6), `sfxMinestone` (1.4), `sfxChopTree`, `sfxWoodcutterDig` | on a work-animation step | `KM_UnitActionStay.pas:78-91` |
| Tree falls | `sfxTreeDown` | attenuated | `KM_Terrain.pas:3245` |
| Melee strike | 15 hit sounds or 9 miss sounds (Melee34-57), uniform pick | at unit position, on fight step; picked with the visual RNG, not the sim RNG | `KM_UnitActionFight.pas:52-60, 183` |
| Battle cry | `spBattleCry`, 1 in 20 per strike (sim RNG) | at unit position | `KM_UnitActionFight.pas:168, 175` |
| Archers | draw `sfxBowDraw` / `sfxCrossbowDraw` while aiming, launch `sfxBowShoot` / `sfxCrossbowShoot`, hit `sfxArrowHit`; rogue `sfxSlingerShoot`; stone `sfxRockThrow` | projectile start and target | `KM_Projectiles.pas:68-69, 274, 300` |
| Unit death | citizen or warrior `death` voice | attenuated, gain 4 | `KM_UnitTaskDie.pas:92-94` |
| House destroyed | `sfxHouseDestroy` | attenuated | `KM_Houses.pas:748` |
| Market trade | `sfxnTrade` | attenuated | `KM_HouseMarket.pas:272` |
| School ding | `sfxSchoolDing` at step 28 | attenuated | `KM_Houses.pas:2077` |

**Unit voices on orders (Observable).** Played only for own units, non-attenuated, gain 1; the file number is `Random(count)` for warriors (S:757-761, Random = visual RNG). Triggers: select (unit or group click), move (right-click move), attack (right-click enemy), join, split, halt, left/right turn, formation change (`format`), storm attack, feed (`eat`) (`KM_InterfaceGamePlay.pas:763, 2886-3995, 4106-4120`, `KM_GUIGameUnit.pas:449-514`). Citizen selection uses the fixed file from the table in Q1.

**Attack alerts (Observable).** `PlayNotification` picks `Random(count)` from `citiz`, `town` or `units` for the alert kind. Played to the owner only, when the alert location is out of view; first after 20 ticks out of view and then repeated every 20 ticks (`INTERVAL_ATTACKED_MSG` 20, `KM_Alerts.pas:113, 236-256`). Looking at the location resets it.

**Music (Observable unless noted).**

| Rule | Behaviour | Source |
|---|---|---|
| Playlist | all files in `Music\`, directory scan order (files appear alphabetical on NTFS; inferred) | M:292-342 |
| Menu track | index 0 (`01 - Spirit`) plays when the game starts and on enabling music; the same track keeps playing into a mission until it ends | `KM_GameApp.pas:233`, M:345-359 |
| Next track | polled once a second; when the stream ended and music is enabled, play the next index, wrapping (`mod Count`) | `KM_GameApp.pas:1429-1433`, M:362-371 |
| Order | sequential by default; shuffle permutes everything except slot 0 (menu track stays first) and keeps the current track playing | M:486-503 |
| Manual | previous / next track keys and a "next track" button in the game menu | `KM_InterfaceDefaults.pas:290-300`, `KM_InterfaceGamePlay.pas:1794` |
| Switching during fade | next/previous ignored while a fade is running | M:366, 378 |
| Fade | 2000 ms out; briefing audio or video starts half way (1000 ms); unfade restores after it ends; start of play unfades in 500 ms | M:108-110, 589-620 |
| Briefing voice | campaign briefing plays on a second player while music is faded | M:641-657 |
| Music off | stops playback (index -1); on again starts the menu track | M:432-439 |
| Format | any codec of BASS/libZPlay; install uses MP2/MP3 | Internal |

## 3. Options

Control layout, defaults and the settings file are in [menu-options.md](menu-options.md) (SFX volume and music volume sliders 0..20 default 10, "Disable music", "Shuffle tracks"). Behaviour of those values:

| Item | Behaviour | Source |
|---|---|---|
| Ranges | SFX and music volume are floats clamped to 0..1, default 0.5, steps of 1/20 | `KM_GameSettings.pas:286-294, 411-417` |
| Mute | volume 0 equals muted; muting stores the previous volume and unmuting restores it (0.5 if none) | S:321-356, M:442-471 |
| Hotkeys | music volume up/down, SFX volume up/down, music prev/next/disable/shuffle/mute, SFX mute | `KM_InterfaceDefaults.pas:250-330` |
| Persistence | shuffle, music enabled and both volumes saved in the settings file; mute saves the volume as 0 | `KM_GameSettings.pas:616-622`, `KM_InterfaceDefaults.pas:319, 326` |
| SFX volume applies | live: all playing sounds get gain `sound gain x global volume` | S:374-400 |

## Attention

- Count and sample rates inside `sounds.dat` and the loose WAV headers need an importer-side check (binaries not read).
- Falloff curve and pan are assumed from OpenAL defaults; the exact curve would need a listening comparison or the OpenAL distance model setting, not found in the files read.
- Remake picks voices and strike sounds with the visual RNG, so they never affect determinism; our version needs the same separation (sim emits events, audio picks).
