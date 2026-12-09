# Sound (effects and music)

Design note for phase 4: sound effects, unit voices and music. Behaviour comes from the Remake research
([sound.md](../research/kam-remake/sound.md), Observable rows are the spec); the library is chosen in
[audio.md](../research/tech-stack/audio.md) (miniaudio 0.11.26, owner's choice, session 130). Review:
reviews/sound-review.md. Technical decision: [ADR-0028](../decisions/0028-sound.md).
Section numbers below refer to the research note. Option layout and defaults are in
[menu-options.md](../research/kam-remake/menu-options.md).

## Behaviour to keep

**Effects.** Everything but music goes through one player with a world position, an "attenuated" flag and a gain.
The catalogue (research section 2) is kept: UI clicks, invalid placement, message notice (gain 2), house work, worker
steps, tree fall, melee hit and miss (uniform pick of 15 or 9 sounds), battle cry (1 in 20 strikes), archery (draw,
shoot, hit), unit death voice (gain 4), house destroyed, market trade, school ding. The catalogue, gains, house work
table and worker step sounds are game data in `assets_src/sound/*.json`, not in code.

**Positional rules.** The listener is the viewport centre. An attenuated sound 32 tiles or more away (2D) is never
started. Falloff is inverse distance; pan follows the horizontal offset from the listener. Non-attenuated sounds (menu,
alerts, own-unit orders) have no falloff and no pan. Battle and economy sounds (house work, tree fall) start only on a
fully revealed tile (rule lives in `SoundDirector`). Falloff and pan are assumed from OpenAL defaults, not observed (research Attention), so the geometry
below is pinned as named constants for the owner to tune by ear.

**Listener geometry.** Constants in one header of `audio`, nothing else holds these numbers:
`kListenerHeight` 24 (tiles), `kReferenceDistance` 4, `kMaxDistance` 32, `kRolloff` 1, `kMaxGain` 1, `kCutDistance` 32
(2D), `kFarDistance` 16 (2D). Axes: tile x maps to X, tile y to Y, height to Z; listener at (cx, cy, `kListenerHeight`),
sources at (x, y, 0), miniaudio default orientation (forward -Z, up +Y), so stereo follows X only. The 2D distance
drives the cut and the 16-tile rule, the 3D distance drives the falloff. With the listener 24 up, every positional
sound is already at 3D distance 24 or more: loudness and pan depend on these numbers, so a listening check against
Remake is part of the slice that plays the first world sound. `kMaxGain` mirrors OpenAL's default clamp (whether
Remake changes it is unknown); it decides whether the notice's gain 2 is louder than a click.

**Limits.** 32 slots, no stealing. A new sound is dropped when no slot is free; an attenuated one when 24 or more are
active; an attenuated one 16 or more tiles away when 16 or more are active. Menu and own-unit sounds are not
attenuated, so they keep the last slots. `sfxMessageNotice` repeated within 100 ms is dropped. The rule is a pure
function `admit(activeCount, attenuated, distance2d, effectId, nowMs)` returning admit or drop, in `audio`, tested
without a device (31/32 active, 23/24 attenuated, 15.9/16 tiles at 16 active, 99/100 ms). Script-sound limits (12, of
which 6 looped) wait for mission scripting.

**Voices.** Own units only (an ally's selection is silent), non-attenuated, gain 1, on: select, move, attack, join,
split, halt, left and right turn, formation, storm, feed. File number is a uniform pick from the unit's variants.
Unit death and battle cry are positional with gain 4; animals have no death voice. Citizens have no files: each type
borrows a warrior voice and fixed file numbers, `select` and `death` only (research R:195-213); that table and the
backup folders for missing units (rebel to bowman, rogue to lanceman, warrior to barbarian, vagabond to cavalry) are
data in `assets_src/sound/voices.json`. Attack alerts: owner only, kind `citiz`, `town` or `units`, when the alert
tile is out of view, first at the next tick multiple of 10 and every 200 ticks (20 s) after while attacks within 12
tiles keep it alive (50 ticks after the last); looking at it restarts the 200-tick wait.

**Music.** One playlist of every track in `Music\` in name order; track 0 (`01 - Spirit`) starts with the game, keeps
playing into a mission until it ends, and there is no separate in-game list. When a track ends the next one starts
(wrapping), after a gap of up to 1 s because Remake polls the track end once a second (research M:362-371); the gap is
kept. Shuffle permutes everything except slot 0 and keeps the current track. Next and previous keys and a "next
track" button in the game menu (ignored during a fade). Turning music off stops it; turning it on starts track 0.
Victory, defeat and peace-time sounds fade the music out over 2 s and restore it when they end, unless SFX volume is 0.

**Pause.** Nothing plays while the game is paused: the pause gate from [ingame-menu.md](ingame-menu.md) (`m_paused`)
stops the director from emitting cues, and menu clicks and music are the only sounds left. A paused frame has no ticks
and so no events; the gate also covers the pause menu's own world.

**Options.** SFX volume and music volume sliders 0..20, default 10 (0.5); 0 is mute, and a mute hotkey restores the
previous volume. Changes apply live to sounds already playing. "Disable music" and "Shuffle tracks" checkboxes. All
four values persist in the settings file. The sliders and checkboxes already exist on the options page, wired to
nothing (`src/menu/src/options_page.cpp:108-112`). There is one SFX slider: voices share it.

## Design

**Module.** New `audio` module in the graph's existing slot ([overview.md](../architecture/overview.md)). It uses
only `core`, plus miniaudio as a private static target in the `kr_zlib` style (FetchContent, `URL_HASH`, SYSTEM
include, `miniaudio.c`, tag `0.11.26`). It does not link `sim` or `data`: it takes neutral PCM buffers and speaks its
own small vocabulary (`Cue`: effect or voice id, position, attenuated flag, gain; `Music` commands), so it is
testable with no world. No singleton; `game::Application` owns an `audio::Audio` and passes it down. `Audio` owns the
device: the engine can run on a caller-made device or with `noDevice` and `ma_engine_read_pcm_frames` from our own
duplex callback, which is the later voice-chat path, so the engine's internal device is not hard-wired. Tests create
`Audio` with `noDevice`.

**Triggering.** `game` translates. A `SoundDirector` in `game` reads `GameSession::frameEvents()` (the `WorldEvent`
variant, `src/game/src/game_session.hpp:112`, already the concatenation of the frame's ticks) and the input layer's
actions, builds `Cue`s and hands them to `Audio`. All frame events go through the slot limits: a frame carries up to
`5 x speed` ticks, and dropping all but the last tick would lose 40 to 50 percent of sounds at normal fast-forward,
while the limits already bound any burst. The sim emits events and never learns who listens; nothing audible enters
the state or the hash. Picks (melee variant, voice number, battle cry roll) are a stateless hash of (tick, entity id,
event kind): identical in replays and on every peer, deterministic in tests, no RNG state. A small audio RNG remains
for shuffle only.

**Events.** Present today: melee strike, ranged aim, unit death, house destroyed, house struck, tree felled, market
trade, school training and the local hand's plan rejection (`src/sim/include/kr/sim/world_event.hpp`). Ranged aim,
unit trained and market trade carry ids, not positions; the director looks up the position and skips a dead handle.
New events (house work steps, worker steps, projectile launch and hit, message notice, attack alert) carry the tile
and are appended to the variant in the slice that plays them, after a mapping slice that fixes the list.

**Playback.** miniaudio `ma_engine`. Effects are decoded once into memory at load and played as `ma_sound` instances
with 3D spatialisation using the constants above. `Audio` keeps its own active list (polled each frame with
`ma_sound_at_end`) and calls `admit` before starting, since the cut says "never started"; miniaudio has no slot limit
or priority rule. Music is one streamed `ma_sound` in a sound group, effects in another, so each volume is one call and
applies live. Fade is a group-volume ramp.

**Threads.** miniaudio runs its own device thread; `Audio` is called from the main (frame) thread only, and the engine
API used is thread-safe for that. Nothing in the sim thread contract changes.

**Settings.** `data::Settings` gains `AudioSettings` (`sfxVolume`, `musicVolume` as slider positions 0..20, default 10;
`musicEnabled`; `shuffle`), clamped on read like the other fields (`src/data/include/kr/data/settings.hpp`). The
options page returns changes as requests (ADR-0024 style); `game` applies them to `Audio` and saves. Hotkeys for
volume, mute and next track join the existing key mapping later.

**UI clicks.** The menu and the panel each own and update a `UiTree` (`src/menu/src/menu.cpp:81`,
`src/game/src/panel_ui.cpp:158`). `ui::UiUpdate` gains a `clicked` list; `menu` surfaces it as a request and `game`
reads it for the panel, so both feed the director's click cue.

**Assets.** The importer (build time, `KR_KAM_REMAKE_DIR`) reads `sounds.dat` with `data::readSoundBank(path)` (layout
in research section 1) into mono PCM buffers with the playback rate from the props entry `Id = S - 1`, not from the
header; the `Volume` field is unused, as in Remake. It writes them to `packs/sounds.krpk` and copies the speech, loose
WAVs and music byte for byte ([runtime-packs.md](runtime-packs.md), [ADR-0035](../decisions/0035-runtime-packs-and-provenance-manifest.md));
the game reads only `packDir` (`dataDir/packs`) and never the install. Voices are read from `packs/speech/<loc>/`,
chosen by the text language ([ADR-0028](../decisions/0028-sound.md)), file counts from one directory listing at load (no `count.dat`). Music is streamed from `packs/music/`
in name order. Semantic names (78 ids), the house work table, worker steps, citizen table and backups are
`assets_src/sound/*.json`. The `sounds.dat` parser is a critical test: on real data (`KR_KAM_REMAKE_DIR`) all 78 named
ids load and the props rate differs from the header for at least one.

**MP2.** 22 of the 24 tracks are `.mp2` (`D:\Gry\KaM Remake Beta r16397\Music`, checked by file list), 2 are `.mp3`.
miniaudio's MP3 decoder is `dr_mp3`, based on minimp3, whose source contains Layer I and II routines compiled unless
`DR_MP3_ONLY_MP3` is defined ([dr_mp3.h](https://github.com/mackron/dr_libs/blob/master/dr_mp3.h), master; the 0.11.26
copy was not fetched). So MP2 should decode at run time with no extra code. **Not verified by a run:** whether
autodetection or seeking accepts a raw `.mp2`. The first slice plays `01 - Spirit.mp2` and that is the test. If
detection fails, force the MP3 decoder (`ma_encoding_format_mp3` in the decoder config). Transcoding at import is the
last resort and needs owner consent for an encoder dependency (Ogg Vorbis or FLAC; PCM is too large for 24 tracks).

## Open

**To settle by running.** MP2 decode (first slice); the owner's listening check of falloff, pan and max gain against
Remake, tuning only the named constants; the miniaudio licence text, confirmed from the 0.11.26 header.

**Proposals for deviations.md (player-visible, not implemented until accepted).**

- Mute sound when the window loses focus (Remake plays on). Low risk.
- Cross-fade between tracks instead of a hard cut at track end and on skip. Lowest value, changes the feel; decide it
  last, together with the kept 1 s gap.

A separate volume for unit voices is dropped: it needs a slider outside the original layout.

## Slices

Ordered so the first is audible in game; each is at most about 300 production lines. A7 and A8 each start with a
mapping slice (research, no code) that lists the events, their tiles and the data tables. The fades and the next
button wait for the in-game menu ([ingame-menu.md](ingame-menu.md)) and mission end
([mission-goals-end.md](mission-goals-end.md)).

| # | Goal | Files, modules | Lines | Depends on |
|---|---|---|---|---|
| A1 | Menu music: `01 - Spirit.mp2` plays in the menu and into a mission; settles MP2 | `cmake/Dependencies.cmake`, `src/audio` (`Audio`, `Music`), `game::Application` | 250 | adds miniaudio |
| A2 | Settings and options: volume sliders, disable music, shuffle flag, persistence, live apply | `data::Settings`, `menu::OptionsPage`, `audio` groups, `game` | 250 | A1 |
| A3 | Effects bank and clicks: `readSoundBank`, `effects.json`, cache, click hook for menu and panel | `data`, `audio`, `ui` (`clicked`), `menu`, `game` (`panel_ui`) | 300 | A1 |
| A4 | Positional world sounds with 32 slots and the 32-tile cut: strike, death, house destroyed and struck, tree, market, school, plan rejected | `game::SoundDirector`, `audio` spatial play and `admit`, camera listener | 300 | A3 |
| A5 | Limits: 3/4 and 1/2 rules, fog of war, notice debounce | `audio` `admit`, `SoundDirector`, tests | 200 | A4 |
| A6 | Unit voices: speech listing, citizen table, backups, select and order voices | `data`, `audio`, `game` input actions, `voices.json` | 300 | A4 |
| A7 | Combat: projectile launch and hit, battle cry | `sim` events, `SoundDirector` | 250 | mapping, A5 |
| A8 | Economy: house work and worker steps | `sim` events, `SoundDirector`, `house_work.json` | 300 | mapping, A5 |
| A9 | Playlist: shuffle, next and previous, track gap, fades for victory, defeat and peace | `audio` playlist, `game` | 250 | A2, in-game menu G1, mission end G1 and G2 |
| A10 | Attack alerts and message notice | `game` alerts, `sim` events, `audio` | 150 | A5, HUD message slice |

A2 may move earlier if the owner wants volume control sooner; until it lands, volume is a fixed 0.5 per group. The
dependency slice A1 also updates: `README.md` (dependencies list), `docs/architecture/overview.md` (audio row, and the
upward rule: `game` translates sim events, `audio` links `core`), and the contract Checks
(`FETCHCONTENT_SOURCE_DIR_MINIAUDIO` joins the FetchContent list); it needs a `verifier` run because FetchContent
changes.
