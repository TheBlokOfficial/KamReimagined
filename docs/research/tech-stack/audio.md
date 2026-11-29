# Audio library for KaM Reimagined

**Date:** 2026-11-29. **Kind:** technology comparison, the choice is the owner's (recommendation only). **Unverified** marks anything not confirmed in a source I read.

## Needs

Fit for a sprite 2D RTS: dozens of short WAV PCM effects with volume and pan by camera distance, streamed OGG music, separate sound and music volumes, Windows first (WASAPI), later other platforms; audio never feeds back into the deterministic sim. Build: C++20, CMake >= 3.28, MinGW GCC, warnings are errors, library built via FetchContent and shipped, nothing installed by the player ([CLAUDE.md](../../../CLAUDE.md)). Future voice chat ([roadmap.md](../../roadmap.md), "Dzwiek"): microphone capture in the same backend as playback, a mixer of PCM streams, an audio thread outside the sim, later Opus and echo/noise reduction, voice on a separate unreliable channel.

## Versions and maintenance (checked 2026-11-29)

| Library | Latest release | Date | Activity | Source |
|---|---|---|---|---|
| miniaudio | 0.11.26 | 2026-10-31 | active, 3 releases in 2026 (0.11.24 2026-01-16, 0.11.25 2026-03-03) | [releases API](https://api.github.com/repos/mackron/miniaudio/releases/latest), [CHANGES.md](https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/CHANGES.md), [releasealert](https://releasealert.dev/github/mackron/miniaudio) |
| OpenAL Soft | 1.25.2 | 2026-05-12 | active, about 3 releases a year; openal-soft.org still lists 1.24.3 | [releases API](https://api.github.com/repos/kcat/openal-soft/releases/latest), [site](https://openal-soft.org/) |
| SDL3 | release-3.4.20 | 2026-11-03 | very active | [releases API](https://api.github.com/repos/libsdl-org/SDL/releases/latest) |
| SDL3_mixer | release-3.2.4 | 2026-06-03 | active, 3.0 was a rewrite, needs SDL >= 3.4.0 | [releases API](https://api.github.com/repos/libsdl-org/SDL_mixer/releases/latest), [repo](https://github.com/libsdl-org/SDL_mixer) |
| SoLoud | RELEASE_20200207 | 2020-02-07 | last commit 2024-08-13: effectively dormant | [releases API](https://api.github.com/repos/jarikomppa/soloud/releases), [commits](https://api.github.com/repos/jarikomppa/soloud/commits?per_page=1) |
| PortAudio | v19.7.0 | 2021-04-06 | last release 5 years old, master commits continue (latest 2026-11-20) | [releases API](https://api.github.com/repos/PortAudio/portaudio/releases/latest), [commits](https://api.github.com/repos/PortAudio/portaudio/commits?per_page=1) |

## Comparison

| | miniaudio | OpenAL Soft | SDL3 audio + SDL3_mixer | SoLoud | PortAudio + own mixer |
|---|---|---|---|---|---|
| Licence | public domain / MIT-0 (`unverified`, from memory; confirm in the repo header) | LGPL ([README](https://raw.githubusercontent.com/kcat/openal-soft/1.25.2/README.md)); static link forces relinkability, so ship as a DLL | zlib ([SDL_mixer](https://github.com/libsdl-org/SDL_mixer)) | zlib-like (`unverified`) | MIT-like (`unverified`) |
| Form | one header, split into `.c/.h` planned for 0.12; `miniaudio.c` wrapper exists since 0.11.22 ([CHANGES](https://raw.githubusercontent.com/mackron/miniaudio/0.11.26/CHANGES.md)) | CMake library, DLL or static | CMake libraries; SDL3 is a large dependency next to GLFW (audio subsystem can be used alone, `unverified`) | C++ sources, own build | C library, CMake |
| FetchContent with MinGW | trivial: header from a tag, own static target like `kr_zlib`; warnings handled by SYSTEM include; no known MinGW problem found | CMake native, MinGW supported (`unverified`: no build tried); detects WASAPI at configure ([README](https://raw.githubusercontent.com/kcat/openal-soft/1.25.2/README.md)) | CMake native; SDL_mixer may pull decoder libraries from `external/` (`unverified`) | custom CMake needed, stale | CMake native, MinGW OK (`unverified`) |
| API quality | C, low-level `ma_device` plus high-level `ma_engine`, can be split (`MA_NO_ENGINE`) | C, classic 3D source/listener model, cumbersome for 2D | C, simple streams; mixer is new | C++, simple | minimal: callback only, no decoding, no mixing |
| Mixing, pan, attenuation | engine: `ma_sound` with pan, volume, 3D position, attenuation models, sound groups (sound/music volume); node graph with splitter, filters, delay ([manual](https://miniaud.io/docs/manual/index.html)) | 3D sources, gain, pan by position; no sound groups, handled by gain | mixer has tracks, groups, spatial audio, DSP ([SDL_mixer](https://github.com/libsdl-org/SDL_mixer)) | buses, 3D, filters | none, write it (about 300 lines) |
| Decoders | WAV, FLAC, MP3 built in; Vorbis via `stb_vorbis` or the libvorbis/libopus custom backends in `extras/decoders/` ([custom decoder](https://miniaud.io/docs/examples/custom_decoder.html), [#776](https://github.com/mackron/miniaudio/discussions/776)) | none: decode ourselves, queue buffers | many formats via SDL_mixer | WAV, OGG, MP3, FLAC | none |
| Streaming | `MA_SOUND_FLAG_STREAM`, about 2 s buffered | buffer queue by hand | yes | yes | callback |
| Capture and duplex | yes, playback/capture/duplex/loopback in one device API ([manual](https://miniaud.io/docs/manual/index.html)) | yes, `alcCapture*`, polling, separate device from playback | capture in SDL3 audio streams; SDL_mixer not for capture (`unverified`) | no capture | yes, duplex streams |
| Audio thread | own callback thread; custom PCM source via `ma_data_source` or node; no device calls inside callback | internal mixer thread, no access to it | own thread; stream callbacks | internal | callback |
| Voice readiness | highest: capture and playback in one backend, nodes accept PCM, Opus decoder backend exists, echo cancellation must come from a separate library (SpeexDSP or WebRTC APM) with the duplex callback as hook | works, but one-sample-accurate duplex for echo cancellation is awkward (separate capture polling) | possible, mixer and capture separate | no | possible, DIY |
| Size | adds roughly a few hundred KB (`unverified`) | about 1-2 MB DLL (`unverified`) | SDL3 about 2 MB plus mixer (`unverified`) | small | small |
| Ships without installer | yes, links WASAPI by dynamic load, no extra DLL | needs `OpenAL32.dll` beside exe, fine | SDL3.dll beside exe | yes | yes |

## Notes

- **Exclusions.** FMOD and Wwise are proprietary with licence fees and royalty tiers and do not build from source with the project, so they are out on the "built with the project" rule (licence terms not read).
- **Vorbis.** The project already fetches STB (`FETCHCONTENT_SOURCE_DIR_STB` in the contract), and `stb_vorbis.c` lives in the same repo (inference, not checked in the pinned tag). A 2023 commit removed the stb_vorbis docs to push new users to libvorbis ([search result, dated](https://github.com/mackron/miniaudio/discussions/776)). Decide when music lands: stb_vorbis is a small decoder with no extra dependency, libvorbis adds a library to build.
- **Determinism.** Every candidate runs on its own thread and only receives commands from the game layer, so the sim stays unaware. One rule for any choice: the audio layer reads state events, never writes sim state, and uses no sim RNG.
- **0.12 risk.** miniaudio 0.12 changes file layout; pin the tag and include `miniaudio.c` already now so the move is mechanical.
- **Not measured.** Binary sizes, MinGW build of each candidate and licence texts for SoLoud and PortAudio were not verified; the first spike will answer them.

## Ranking

| Rank | Candidate | Deciding reason |
|---|---|---|
| 1 | miniaudio | One small dependency that gives playback, groups, pan and attenuation, streaming and capture/duplex in one backend with a user-visible audio callback: the whole voice path fits without a second library |
| 2 | SDL3 audio (+ SDL3_mixer optional) | Zlib, very active, capture available, but a heavy dependency beside GLFW and the mixer is new; voice-friendly duplex is less direct |
| 3 | OpenAL Soft | Good 3D audio, LGPL and capture polling make it poor for a PCM-stream voice mixer |
| 4 | PortAudio + own mixer | Clean backend but we write mixer, decoding, groups; release age 5 years |
| 5 | SoLoud | Dormant since 2024, no capture |
| out | FMOD, Wwise | Proprietary, not built with the project |

**Recommendation.** miniaudio, pin **tag `0.11.26`** (2026-10-31, [mackron/miniaudio](https://github.com/mackron/miniaudio)), FetchContent with `URL_HASH`, own static target in the `kr_zlib` style with SYSTEM includes, compiled as `miniaudio.c`. Use `ma_engine` for effects and music at first, keep `ma_device` plus a node graph as the path to voice (capture + Opus + echo cancellation library added later, each needing owner consent as a new dependency). **Runner-up:** SDL3 audio (pin `release-3.4.20`), chosen only if SDL is adopted for platform work anyway. Next step: a build-only spike (configure, build on MinGW with warnings as errors, play a WAV and an OGG).
