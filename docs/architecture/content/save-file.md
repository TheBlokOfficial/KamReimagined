# Save file (content side)

Part of the [content architecture](README.md). [saves.md](../saves.md) is the overview of saving and hashing: the world
blob, the block order of a `.krsave`, the two version constants and the layout tests. This file describes what the
container code in `src/content/src/save_file.cpp` does with those blocks: the rules fingerprint, the checks a read
makes and what it leaves unchecked. The decisions are in [ADR-0024](../../decisions/0024-main-menu.md) (container and
compatibility) and [ADR-0030](../../decisions/0030-enemy-ai.md) (controller parts).

## Rules

**Write.** `writeSave` encodes every block into one buffer and hands it to `data::writeTextFileAtomic`, which writes
`<path>.tmp` and renames it, so a crash leaves the old file or none. It returns `false` on any failure; the caller
(`Shell::saveAs`, the autosave) only warns. Nothing is validated on write: the caller owns the contents.

**Read in three depths.**

| Call | Reads | Result |
|---|---|---|
| `readSaveHeader` | the 12-byte preamble (magic, container version, header length) and the header block, nothing else | the Load list |
| `readSave` | the whole file, all blocks decoded | `SaveFile` |
| `loadSave` | `readSave`, then `sim::loadWorld` into `makeRulesWorld(data)` | `SaveFile` and `World` |

A header longer than `kMaxHeaderBytes` is `Corrupt`, so a list read never allocates what a damaged length says. The
header of a file with the right container version is returned even when it is `Incompatible` (another world version or
rules fingerprint), so the Load list can show a red row. A wrong magic or a short preamble is `Corrupt`; another
container version is `Incompatible` and returns no header, because the header layout may differ.

**What a read checks.** Every violation is `Corrupt`, never a crash or a partial `SaveFile`:

- every block is consumed exactly: trailing bytes in a block or in the file fail;
- a count (looks, deleted messages, notices, log entries, controllers) may not exceed the bytes left divided by the
  smallest entry; the constants `kTileLookBytes`, `kSavedNoticeBytes`, `kMinLogEntryBytes`, `kMinControllerBytes` carry
  those sizes and must follow the encoders;
- the local hand (header and session) is below `kMaxPlayers`; the mission mode is a known value; the tile look's
  rotation, blending level, mask image and corner mask are in range;
- camera floats are finite (a NaN would reach the camera unchecked);
- the command log has strictly rising ticks and each entry decodes through `sim::decodeCommands` to at least one command;
- a hand has at most one controller (two would act twice a tick).

`loadSave` adds two checks on top: `loadWorld` must accept the world blob (it leaves the world unchanged on failure),
and the last log entry must lie before the world's tick, since an entry of tick T holds what was queued before T ran.

**Not checked here.** The start snapshot and the world blob are opaque to `readSave`; only `loadSave` decodes the world,
and the snapshot is only carried through (the shell keeps it as the session's start snapshot and writes it back on the
next save). Controller `kind` and `version` values are not validated: an unknown one starts that controller fresh.
`campaignId` and `campaignMission` are taken as written.

**Command log.** `appendCommandLog` is called once per tick just before `World::tick()` and stores
`world.pendingCommands()` under `tickCount()`. A tick with nothing queued adds no entry. Replay enqueues each entry at
that tick, so a replay reproduces the hand and the order of the original issue.

**Map path.** `header.mapPath` is the map file; the mission's text files lie beside it, and an empty path means no
mission texts. The shell stores it relative to the maps, multiplayer maps or campaigns folder (`maps:<rel>`, `mapsmp:<rel>`, `campaigns:<rel>`, see
`relativeToRoots` in `src/game/src/shell.cpp`), so a save survives the game folder moving; the container keeps the
string as given.

## Rules fingerprint

`rulesFingerprint(dataDir, packDir)` hashes `kWorldSaveVersion` and then, in the order of `rulesInputs`, the size
(u64) and the raw bytes of each input: the data files the rules are built from, and the raw payload of the `mapelem`,
`houses`, `units` and `tiles` entries of `packs/defines.krpk` (see [packs.md](packs.md)). It returns no value when
`defines.krpk` or any input cannot be read, and the shell then keeps no fingerprint: a match started from the menu is not saveable, and a load compares against 0.

Invariants:

- The list is `loadSimData`'s inputs plus the pack entries it reads. A file that changes a loaded world's rules must be
  in it; a file that only feeds drawing or menus must not (`build_menu.json`, `market.json`, terrain transitions and
  overlays, player colours, the `palette` entry, voices, minimap and maturity files stay out), or an unrelated edit
  would make every save incompatible.
- Pack payloads are hashed raw (before zlib), so the compression level does not move the value.
- `tiles` comes last because it joined after the container existed; reordering the list changes every fingerprint.
- Files are hashed as bytes, not as parsed values: a whitespace edit or another line-ending convention in a checkout
  changes the fingerprint and makes older saves `Incompatible`.

## Deviations from Remake

Remake's save format is not used; the container is our own (ADR-0024). None numbered in
[deviations.md](../../design/deviations.md).

## Gaps

- No test ties `rulesInputs` to what `loadSimData` reads: a new rule file loaded by `loadSimData` stays unhashed until
  someone adds it to the list. The only fingerprint test covers the pack entries.
- `readSave` reads the whole file into memory before decoding; the length prefixes are bounded only by the file size
  (the header alone has a cap).
- Sim code constants are covered only by `kWorldSaveVersion` (stated in saves.md); a tuning change there needs a bump
  by hand.

## Tests

`tests/content/save_file_test.cpp`: the container layout against its version, round trips of header, session, log,
world, controllers, campaign and message log, incompatible rules or world version, truncated and foreign files, a local
hand past the last player, pause-and-resume command order, replay from the start snapshot, and the rules fingerprint
following the raw define payloads (skips without the built packs).
`tests/content/save_file_bounds_test.cpp`: counts past the bytes left, a save cut anywhere or with trailing bytes, two
controllers for one hand, a log entry at or past the saved tick.
No dedicated test for the camera-float and tile-look range checks beyond the local hand case.
