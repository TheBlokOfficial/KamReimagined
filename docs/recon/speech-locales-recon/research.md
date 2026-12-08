# Speech locales: what adding the other unit-voice languages costs

Correction applied (owner): today only ENGLISH dubbing is imported and played; Polish is missing like the rest.
Limits: no shell in this session, so byte sizes were not measured (see "Sizes"); file counts come from directory
listings of `D:\Gry\KaM Remake Beta r16397\data\sfx\`.

## 1. Remake and the install

### Layout and formats (Observable)

- Nine speech folders exist, `data/sfx/speech.<loc>/`: `eng pol ger rus hun cze spa fre ita`. The nine counts below
  add up to 4478 files, which with `sounds.dat` equals the 4479 files under `data/sfx/` (`sfx\**` listing), so there
  are no other locales. Of the 28 text locales (`data/text/text.*.libx`), 19 have no speech folder.
- Format: plain `.wav`, no `.snd`/`.dat` except `count.dat` (a counts cache, present only in `speech.pol` and
  `speech.eng`; Remake writes it when it has to scan, `KM_ResSound.pas:529-577`).
- Structure per locale: `<unitfolder>/<speech><N>.wav` with speeches attack, battle, death, eat, format, halt, halve,
  join, left, right, select, send, storm; plus root files `citiz00/01`, `town00/01`, `units00/01` (under-attack
  alerts; seen in ita and cze, listing of the others was truncated).
- File counts (including `count.dat` where present):

| Locale | Files | Remark |
|---|---|---|
| eng | 455 | has `rogue`; 5 variants of select/send/attack, fewer than pol |
| pol | 614 | up to 7 variants of attack/select/send, 8 of battle, extra `eat2`/`format2-3` (richest set) |
| ger | 611 | |
| rus | 579 | folders `rogue vagabond rebel warrior` |
| hun | 583 | folders `rogue vagabond rebel warrior` |
| cze | 410 | |
| spa | 410 | |
| fre | 407 | |
| ita | 409 | |

  Unit folders are 10 in ger/pol/fre/spa/ita (axeman, barbarian, bowman, cavalry, crossbowman, knights, lanceman,
  militia, pikeman, swordman), 11 in eng (plus rogue), 14 in rus/hun (plus rogue, vagabond, rebel, warrior).
  Missing folders are covered by the `backups` of our `assets_src/sound/voices.json:9` (same as Remake's
  `fWarriorUseBackup`, `KM_ResSound.pas:551-554`).
- Total: 4478 files, about 9.8x eng. Size per language: NOT MEASURED (no shell). Inference only: eng-like 8-bit/16-bit
  mono voice clips of ~0.5-2 s are likely 20-60 KB each, so roughly 10-25 MB per locale and ~100-200 MB for all
  nine uncompressed; the owner or the next agent must measure with `Get-ChildItem -Recurse | Measure-Object Length`
  per `speech.*` folder before deciding. ZIP deflate of WAV typically saves 20-50 %, not more.

### How Remake picks the speech locale

- Internal, `src/res/KM_ResSound.pas:293-306` (`TKMResSounds.Create(aLocale, aFallback, aDefault)`): speech locale =
  user locale if the folder `data/sfx/speech.<user>/` exists; else the locale's `FallbackLocale` from `locales.txt`
  if its folder exists; else the default `eng`. Chosen once at construction; the check is on the folder only, never
  per file.
- Arguments come from `src/res/KM_Resource.pas:217`: `gResLocales.UserLocale, .FallbackLocale, .DefaultLocale`.
  `UserLocale` = the game locale (the text language), invalid code falls to default (`KM_ResLocales.pas:68-77`);
  `DEFAULT_LOCALE = 'eng'` (`src/common/KM_Defaults.pas:10`). So the voice language FOLLOWS the text language in
  Remake; there is no separate voice setting (Observable).
- Fallbacks in `data/locales.txt` that matter: `cze` falls to `svk`, which has no speech folder, so cze plays cze; the
  other eight list an empty fallback, so e.g. a `ptb`, `dut`, `swe` player hears English voices. Only `cze` has a
  non-empty fallback among the nine voiced locales (`locales.txt:7`).
- Counts: `ScanWarriorSounds` (`KM_ResSound.pas:529-577`) reads `count.dat` or probes files 0..255 per speech.

### Other locale-dependent assets

- Texts: `data/text/text.<loc>.libx` for 28 locales (`data/text/` listing). Fonts: `data/gfx/fonts/*.fntx`, one file
  per font; codepage per locale and `FullFonts` flag in `data/locales.txt` (e.g. pol 1250, rus 1251, eng 1252).
  `fntx_file.hpp:85-88` documents that atlas 0 covers the Latin locales and the extra atlases are for Asian ones.
- Our game already supports ALL text locales: the importer globs `text.*.libx` (`src/app/CMakeLists.txt:78`), the game
  loads `texts/game_texts.<code>.json` along the language chain (`src/game/src/game_ui.cpp:123-135`) and switches
  live from Options (`shell.cpp:493-497,548-562`). Fonts use the full-atlas mode per locale (`game_ui.cpp:551`).

## 2. Ours

- Import: `tools/asset_import/src/pack_import.cpp:430-437` hardcodes one entry `{"data/sfx/speech.eng/",
  "speech/eng/"}` in `kCopiedSources`; the folder is copied recursively by `copyReplacing` (`:144-154`, removes the
  target and copies everything on every run of `--packs`). Build inputs: `src/app/CMakeLists.txt:80`
  (`file(GLOB_RECURSE ... speech.eng/*)`, configure-time glob, listed as `DEPENDS` at `:94`).
- Provenance row: `assets_src/import/provenance.json:81-85` (`data/sfx/speech.eng/`, `remake`, basis "unverified");
  the manifest classification needs a row for each copied source, so each new locale needs a row (or a rule for
  `speech.*/`). Test pin: `tests/asset_import/pack_import_test.cpp:116` expects `speech/eng/militia/attack0.wav`.
- Why only English: nothing selects it. It is a hardcoded literal in two places (importer and
  `src/game/src/shell.cpp:300-303`, `setVoices(packDir / "speech" / "eng", ...)`), no config or setting. ADR-0028
  (`docs/decisions/0028-sound.md:40-44`) says "voices come from `speech.<loc>`", but the implementation picked eng as
  the first slice. (Inference: no recorded reason in the files read; `docs/decisions/0028-sound.md:55` only says one
  SFX slider covers voices.)
- Runtime selection: `SoundDirector::setVoices(speechDir, table)` (`sound_director.cpp:184-189`) takes a directory and
  clears the clip caches, so it can be called again after a language switch; clips load lazily per (folder, speech)
  (`:216-230`) as consecutive files; alerts from `<citiz|town|units>NN.wav` in the same dir (`:191-213`). Missing files
  leave units mute. `voices.json` (folders, backups, citizen borrowings) is locale-independent (variant indices
  `select`/`death` are fixed: `voices.json:10-25`; Remake uses the same fixed ids for every locale, but locales with
  fewer variants than the index, e.g. eng death variants, would give an empty list and mute; check on read.
  Unverified for each locale).
- Language setting: `data::Settings::language` (`src/data/include/kr/data/settings.hpp:90-92`, read/written
  `src/data/src/settings.cpp:92,117`), a code from `locales.json`; empty = never chosen; precedence flag
  `options.language` over the setting (`src/game/src/application.cpp:321`); an unknown code becomes `eng`
  (`game_ui.cpp:110-117`). Live change: `Shell::switchLanguage` (`shell.cpp:548-562`) reloads the UI language only;
  it does NOT touch the SoundDirector.

## 3. Cost

### Change list (files, `read/write` per the contract Mapping, lines to read beyond excerpts / lines to write)

| # | File | Change | read/write |
|---|---|---|---|
| 1 | `tools/asset_import/src/pack_import.cpp` | replace the eng entry with one copy per `data/sfx/speech.*` folder found in the install (directory scan, locales listed in `locales.json` that have a folder); the entries go into manifest rows | 60/25 |
| 2 | `src/app/CMakeLists.txt` | glob `speech.*/*` instead of `speech.eng/*` | 10/3 |
| 3 | `assets_src/import/provenance.json` | rows for `data/sfx/speech.<loc>/` (9) or a prefix rule if the table supports it | 20/20 |
| 4 | `src/game/src/shell.cpp` (+ `shell.hpp`) | function `speechLocale(language, locales, packDir)` with Remake's rule (user, its fallback, `eng`; first whose folder exists), called at `loadClickSounds` and again in `switchLanguage` | 60/30 |
| 5 | `tests/asset_import/pack_import_test.cpp` + one small test of the rule | the importer test expectation, a unit test of the fallback rule (a parser/transformation, allowed critical test) | 40/40 |
| 6 | `docs/decisions/0028-sound.md`, `docs/design/runtime-packs.md` | doc-writer: the rule and the layout | 20/20 |

Total about 210 lines read / 140 written, one subsystem pair (importer plus `game` shell): fits one sonnet slice
(~350 lines plus the fixed ~40k build cost). Optional separate slice: a data-validity pass (voices.json variants
against each locale, mute check) if the owner wants consistency; `playVoice` already falls to backups
(`sound_director.cpp:233-245`). Voice choice is audio-only, so no sim, save-format or determinism impact.

### Effects

- Package size (ZIP, phase 6, `docs/decisions/0034-roadmap-to-1-0.md:20`, `docs/decisions/0033-...md:38`): all nine
  locales add roughly 8.8 more copies of speech. Measured size is missing (see section 1); expect tens of MB to
  ~150 MB more. Remake's own install ships all nine, so shipping all matches the reference. The ZIP must not leave the
  owner's hands anyway while it holds Remake-derived packs (`0033:77`).
- Build time: `copyReplacing` removes and re-copies the whole speech tree on every `--packs` run, and any change to a
  pack input reruns the step. 4478 small files instead of 455 turns that copy from a second into likely several
  seconds to tens of seconds (disk dependent), on every pack rebuild; fix if it hurts: copy only missing or changed
  files, or add `speech/` as an incremental step. The configure-time glob also grows 10x, a CMake configure cost, not a
  build one.
- Tests that read `packs/speech` are unaffected except the one path pin.

### Owner decisions

1. Voice language follows the text language (Remake's behaviour, default by contract `User decisions`: consistent with
   Remake) or a separate "voice language" setting (a new UI element outside the original layout, needs approval per
   CLAUDE.md "Never"; recommendation: follow the text language).
2. Ship all nine locales in the ZIP (recommendation: yes, it matches Remake and avoids a download system) versus a
   smaller package with English only plus an optional download (new infrastructure, not recommended before 1.0).
3. Language switch in Options mid-session: also swap voices at once (recommended; Remake applies the locale at start
   only, because `TKMResSounds` is created once. Observable difference, deviation to record) or on next start only.
4. Is the English/Polish count asymmetry accepted (pol has more variants; behaviour per locale then differs)?

### Recommendation

Do one implementation slice (rows 1-5 above) that imports every `speech.*` folder, picks by Remake's rule, and
re-picks on language switch; measure the real sizes first (one PowerShell line) and put them into the status row
before queueing; runner-up: import all but pick at start only (drops the `switchLanguage` change). Deciding reason:
Remake follows the text language with an `eng` fallback and ships all nine, so no new setting or download is needed.

### Unverified

Byte sizes; the root alert files in locales other than ita and cze; the sizes of `count.dat` use; whether `voices.json`
variant indices exist in every locale; the speed of the copy.
