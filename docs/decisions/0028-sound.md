# ADR-0028: Sound and music

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions); the
  library is the owner's choice, consent given

## Context
Phase 4 adds sound effects, unit voices and music. The game has no audio today. Observable behaviour comes from the Remake
research ([sound.md](../research/kam-remake/sound.md)) and is pinned in the design note
[sound.md](../design/sound.md); its review is reviews/sound-review.md. The library
survey is [audio.md](../research/tech-stack/audio.md). This ADR fixes the technical design. The in-game menu
([ADR-0027](0027-ingame-menu.md)) and mission end ([ADR-0025](0025-mission-goals.md)) supply the pause gate, the next
track button and the outcome events for the fades.

## Decision
**Library.** miniaudio 0.11.26 through FetchContent with `URL_HASH`, as a private static target in the `kr_zlib` style.
The owner chose it and consented to the new dependency. It brings the device, mixing, 3D spatialisation, MP3 decoding
and streaming in one source file.

**Module.** New `audio` module on `core` only, namespace `kr::audio`. It takes neutral PCM buffers and its own `Cue` and
`Music` vocabulary, links neither `sim` nor `data`, and is tested with `noDevice`. `Audio` owns device creation (engine
on its own device, or `noDevice` plus our callback later for voice chat). `game::Application` owns an `Audio`; no
singleton.

**Translation.** `game::SoundDirector` reads `GameSession::frameEvents()` and the input actions each frame and builds
`Cue`s. It holds the camera (listener, "out of view"), the fog rule for battle sounds and the local hand. The sim emits
events and never learns who listens; nothing audible enters the state or the hash.

**Event flow and limits.** All frame events go through the slot limits; there is no "last tick only" rule, because a
frame carries up to `5 x speed` ticks. Nothing plays while paused (the pause gate of ADR-0027). The limit rule (32
slots, 3/4 and 1/2 thresholds, 32-tile cut, 100 ms notice debounce) is the pure function `admit` in `audio`. Picks are a
stateless hash of (tick, entity id, event kind), so replays and peers sound alike; a small audio RNG serves shuffle
only. New sim events carry the tile and are added by the slice that plays them.

**Listener geometry.** Named constants in one `audio` header, tuned by the owner by ear: listener height 24 tiles,
reference 4, max 32, rolloff 1, max gain 1, cut 32 and far 16 tiles (2D). Tile x maps to X, tile y to Y, height to Z,
default miniaudio orientation, so stereo follows X only.

**Sound files in the runtime packs.** The importer reads `sounds.dat` with `data::readSoundBank` into mono PCM at the
props rate and writes it to `packs/sounds.krpk`; it copies every `data/sfx/speech.<loc>` folder of the install (9
locales) to `packs/speech/<loc>/` and the music to `packs/music/` ([runtime-packs.md](../design/runtime-packs.md),
[ADR-0035](0035-runtime-packs-and-provenance-manifest.md)); the game reads only `packDir`. Voice counts come from one
directory listing. Unit voices follow the text language: the first of the chosen language, its fallback from the locale
table and English that has a speech folder, picked again when the language is switched live
([deviations #76](../design/deviations.md)). Music is streamed in name order. Tables (78 effect names, house work,
worker steps, citizen voices, backup folders) are `assets_src/sound/*.json`.

**MP2.** Decode at run time through miniaudio's `dr_mp3`. The first slice plays `01 - Spirit.mp2` to prove it. If
detection fails, force the MP3 decoder. Transcoding at import is the last resort and needs the owner's consent for an
encoder dependency.

**Threading.** miniaudio runs its own device thread; `Audio` is called from the frame thread only. The sim thread
contract is unchanged.

**Settings.** `data::Settings` gains `AudioSettings`: SFX and music slider positions 0..20 (default 10), music enabled,
shuffle; clamped on read. The options page returns requests and `game` applies them live and saves. One SFX slider
covers voices.

**Behaviour kept.** Playlist in name order with track 0 into the mission, shuffle except slot 0, wrap with the up-to-1 s
gap of Remake, 2 s fades for victory, defeat and peace. Deviation proposals (mute on focus loss, cross-fade) wait in
[deviations.md](../design/deviations.md) for the owner.

**Slices.** A1 to A10 below.

| # | Goal | Modules, files | Lines | Needs |
|---|---|---|---|---|
| A1 | Menu music, settles MP2 | `cmake/Dependencies.cmake`, `src/audio`, `game::Application` | 250 | adds miniaudio |
| A2 | Volume, disable music, shuffle flag, persistence | `data::Settings`, `menu::OptionsPage`, `audio`, `game` | 250 | A1 |
| A3 | Effects bank and UI clicks (menu and panel) | `data`, `audio`, `ui`, `menu`, `game` | 300 | A1 |
| A4 | Positional world sounds, 32 slots, 32-tile cut | `game::SoundDirector`, `audio` | 300 | A3 |
| A5 | 3/4 and 1/2 rules, fog, debounce | `audio`, `SoundDirector` | 200 | A4 |
| A6 | Unit voices | `data`, `audio`, `game` input | 300 | A4 |
| A7m, A7 | Combat events and sounds | `sim` events, `SoundDirector` | mapping, 250 | A5 |
| A8m, A8 | Economy events and sounds | `sim` events, `SoundDirector` | mapping, 300 | A5 |
| A9 | Playlist, next and previous, track gap, fades | `audio`, `game` | 250 | A2, ADR-0027 IG1, ADR-0025 G1 and G2 |
| A10 | Attack alerts, message notice | `game`, `sim`, `audio` | 150 | A5, HUD message slice |

A7m and A8m are research slices that list the events, tiles and data tables before code. A1 changes FetchContent and
updates `README.md`, `docs/architecture/overview.md` (audio row, upward rule) and the contract Checks
(`FETCHCONTENT_SOURCE_DIR_MINIAUDIO`), and needs a `verifier` run.

## Alternatives considered
- **OpenAL Soft** (Remake's backend) → needs separate decoders for music, more code for the same result.
- **SDL_mixer or FMOD, BASS** → a second large dependency or a licence the project cannot ship; miniaudio is one file.
- **`audio` reading `WorldEvent`** → couples it to `sim`, the camera and the local hand; the director in `game` already
  has them.
- **Playing only the last tick's events after catch-up** → loses 40 to 50 percent of sounds at normal fast-forward; the
  slot limits already bound bursts.
- **Audio RNG for picks** → replays and peers would sound different and tests could not check cues; a hash does not.
- **Import-time WAV conversion** → there is no importer, and building one is far over a slice.
- **Transcoding music to Ogg or FLAC first** → a new encoder dependency, needed only if runtime MP2 decode fails.
- **A separate voice volume** → a slider outside the original layout.

## Consequences
We gain sound with one new dependency, a testable `audio` module without a device and without `sim`, and sounds that
follow replays and peers. We lose nothing in the sim: no state or hash change. We accept that positional loudness and
pan are assumed from OpenAL defaults and need the owner's listening check, and that the game reads Remake sound files
at run time until an importer exists. Next: A1, which settles MP2, then the slices above, with the two mapping slices
before the combat and economy events.
