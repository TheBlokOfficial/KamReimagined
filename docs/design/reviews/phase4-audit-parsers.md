# Phase 4 risk audit: data parsers and formats

**Scope.** `git diff c667e43..main`, parsers only: goal sets, `ADD_GOAL`/`ADD_LOST_GOAL`, house locks (mission, lock-set
data, TSK20 importer), sound data files, ware colours, own texts, settings, save container, `SaveCatalog`, sound
bank and WAV loader. The audit is partial: the reviewer's budget ran out before `voices.json` consumers
(`playVoice`), `settings.cpp` string fields and the TSK20 importer's rule-block walk were read in full.

**Verdict.** Approve with fixes. One major defect (an unchecked hand ordinal read from a save file), the rest minor.
The rules fingerprint covers every data file that `loadSimData` turns into sim rules (`save_file.cpp:28-46`); the
lock sets in `assets_src/unlocks` are not in it, but they reach the sim only as world state (`setUnlockRule`,
`original_map.cpp:312`), which the save carries, so that is correct.

## Findings

**1. [major] `src/content/src/save_file.cpp:170` (also `:106`): the local hand is not range-checked.**
`decodeSession` and `decodeHeader` read `localHand` with a plain `readU8`, while every other bounded field uses
`readBounded`/`readMode`. Shell passes it straight into `GameInput::Options::localHand` (`shell.cpp:615,638`), and
`World::handStats` indexes `m_handStats[hand]` with no check (`sim/include/kr/sim/world.hpp:199-201`), called from
`game_input.cpp:649,716`. Failure: a damaged or hand-edited `.krsave` with a valid magic and fingerprint and a
session byte of 200 loads as `Ok`, and the first panel refresh reads past `m_handStats`, so the game shows garbage
or crashes. Fix: in `decodeSession` replace `session.localHand = reader.readU8();` with
`session.localHand = readBounded(reader, static_cast<std::uint8_t>(kMaxPlayers - 1));`, and do the same for
`header.localHand` in `decodeHeader`. Test needed: yes. Add a case to `tests/content/save_file_test.cpp` that writes
a save with `localHand = kMaxPlayers` and expects `readSave(...).status == SaveStatus::Corrupt`.

**2. [minor] `src/data/src/sound_bank.cpp:49`: the WAV header sample rate is not validated.** `sampleRate` is
`static_cast<int>(le32(...))`, so it can be 0 or negative, and `audio.cpp:337` hands it to miniaudio as
`ma_uint32`. The props override at `:137` checks `rate > 0`; the header path does not, and a loose WAV via
`readWavFile` has no override at all. Failure: a corrupt clip plays at a huge or zero rate (uncertain whether
miniaudio rejects a rate of 0 or misbehaves). Fix: in `parseWav`, add `clip.sampleRate > 0 && clip.sampleRate <=
384000` to the `haveFormat` condition at `:51-52`. Test needed: yes, one `sound_bank_test.cpp` case with a rate of
0 that expects a parse error.

**3. [minor] `src/data/src/own_texts.cpp:30-53`: duplicate text ids and languages win silently.** Other data
readers reject repeated keys (`json_fields::checkKeySpan`); this one keeps the last value for a repeated id or
language. Failure: a copy-paste duplicate in `ui_texts.json` silently replaces a text. Fix: before the loop, call
`json_fields::checkKeySpan` with no allowed list, or keep a `std::set<std::uint32_t>` of seen ids and fail on a
repeat. Do the same for the language keys inside each entry. Test needed: one `own_texts_test.cpp` case.

**4. [minor] `src/data/src/house_work_sounds.cpp:36`, `src/data/src/worker_step_sounds.cpp:71`: steps have no
upper bound.** A step past the animation length never matches, so the sound never fires and nothing reports it.
These steps enter the sim (`world_assembly.cpp:229-241,339-352`) only as event triggers, so game rules stay intact.
Fix: check against the animation length (`houseDat` / `unitDat`) in `loadSimData` next to the key lookup, or cap
the steps at the longest animation. Test needed: no.

**5. [minor] `beastNoises` keys are not checked against `houses.json`** (`house_work_sounds.cpp:87-104`;
`loadSimData` checks only `houses`, `world_assembly.cpp:339-344`). Failure: a misspelt house key is silently never
heard. Fix: in `world_assembly.cpp` after `:352`, run the same `std::ranges::find` key check over
`houseSounds.table.beastNoises`. Test needed: no.

**6. [minor, uncertain] `src/menu/src/save_catalog.cpp:20`: `path.stem().string()`** converts a wide Windows name
to the narrow code page. With libstdc++ that can throw for a name it cannot represent, and the throw would escape
`scan` and the Load page. This needs confirming on MinGW. Fix: use `path.stem().u8string()` converted to
`std::string` and wrap the entry in a try/catch that skips it. Test needed: only if confirmed.

**7. [minor] `src/content/src/mission_terrain.cpp:493-494` duplicates `goal_sets.cpp:15-17`.** The list of
supported conditions (3, 4, 6, 7, 8) is written in both places. A goal whose set is missing is also dropped safely
later (`world_assembly.cpp:94-99`), so this is a drift risk, not a bug. Fix: drop the hard-coded check in `addGoal`
and rely on `setMissionGoals`, or share one constant. Test needed: no.

## Checked and sound

`goal_sets.cpp` validates version, keys, condition, house and unit keys and ordering, and drops the whole table on
error. `mission_unlocks.cpp` bounds hand (0..15), `when`/`type` (script ids without the unused one) and duplicate
starts. `unlock_script.cpp` validates every id through `validHouseId` before it indexes `hand.start`. Mission
`ADD_GOAL`, `BLOCK_HOUSE` and `RELEASE_HOUSE` bound the target hand and the script id. `settings.cpp` resets an
out-of-range `uiScale` to the default and clamps the other integers. Ware `color` is strict `#RRGGBB`. The save
container bounds the header (64 KiB), the tile-look and log counts by the remaining bytes, the mode, the floats
(finite), the strictly rising log ticks and the decodable commands, and requires an exact end. The renderer rejects
a look whose size does not fit the terrain (`terrain_renderer.cpp:381`). `readSoundBank` bounds the count, sizes,
sub-spans and props. The WAV chunk walk stays inside the buffer.

## Existing parser tests

`tests/data/goal_sets_test.cpp`, `mission_unlocks_test.cpp`, `house_work_sounds_test.cpp`,
`worker_step_sounds_test.cpp`, `unit_voices_test.cpp`, `own_texts_test.cpp`, `settings_test.cpp`,
`sound_bank_test.cpp`, `ware_types_test.cpp`, `tests/asset_import/unlock_script_test.cpp`,
`tests/content/save_file_test.cpp`, `tests/menu/save_catalog_test.cpp`. Their contents were not read.

**Gaps:** an out-of-range `localHand` in a save (finding 1), a zero WAV rate (finding 2) and duplicate own-text ids
(finding 3). Whether `save_file_test.cpp` covers a truncated session, log or world block and an over-large count
was not confirmed.
