# Saves

How a game is saved and loaded now. Two layers: the world blob in `kr::sim`, and the save file in `kr::content` that
wraps it. The decisions behind them are [ADR-0002](../decisions/0002-simulation-core.md),
[ADR-0024](../decisions/0024-main-menu.md) and [ADR-0030](../decisions/0030-enemy-ai.md); version numbers in
ADRs are history, the constants below are the truth.

**World blob.** `saveWorld` writes `BinaryWriter`'s header (the magic `kWorldSaveMagic` and `kWorldSaveVersion`, both
in `src/sim/include/kr/sim/world_save.hpp`), then `World::visit` through a `SaveArchive`, nothing after it. The same
`visit` serves load, state hash and schema fingerprint, and the order of its blocks is in [sim.md](sim.md#save-and-hash).
It holds everything the next tick reads, the pending command queue included, so a save is valid at any frame. It does
not hold the definitions (house types, unit definitions, passability and tree rules, wares): `loadWorld` reads into a
world that already has them, built by `makeRulesWorld`. Events, caches and tick scratch are not saved.

**Save file.** One `<name>.krsave` per save (`src/content/include/kr/content/save_file.hpp`), written to `<path>.tmp`
and renamed over the target. After the magic, the container version (`kSaveContainerVersion`, same header) and the
header, it holds length-prefixed blocks in this order, so the Load list reads the header alone:

- **Header:** the world version and rules fingerprint the file was written with, build id (display only), save time,
  map name and path, mode, game ticks, local hand.
- **Session:** what the world does not hold: player colours, the terrain look, the seed, local hand and mode, the last
  save name, the camera, the ids of deleted mission messages, the campaign id and mission (empty id: not a campaign
  match), and the local hand's message log with its unseen flag.
- **Start snapshot:** `saveWorld` before the first tick, for Restart and replay.
- **Command log:** per tick that had commands, the tick and the commands as `sim::encodeCommands` bytes, in insertion
  order. Ticks rise strictly and no entry is empty.
- **World:** `saveWorld` at the saved tick, the state a load resumes from.
- **AI controllers:** per AI hand, the controller kind and its setup (versioned bytes that always restore who plays),
  and the rest of its state as opaque bytes; a kind or version the build does not know starts that controller fresh.
  They sit outside the world blob and its hash.

The shell builds a save in `Shell::currentSave` and restores it in `Shell::loadMatch`; both are in
`src/game/src/shell.cpp`.

**Versions.** There are two constants and no migration before the first release.

- `sim::kWorldSaveVersion` changes whenever what `World::visit` writes changes. `loadWorld` accepts only an exact
  match, else `ReadError::UnsupportedVersion`; bytes after the world are `InvalidValue`, and a failed load leaves the
  world unchanged.
- `content::kSaveContainerVersion` changes whenever the file layout above changes, a session field included. The
  comment next to it lists what each version added.

`loadSave` reports `SaveStatus::Incompatible` for another container version, another world version or another rules
fingerprint, `Corrupt` for a file that is not a save or has truncated or malformed blocks (a world that `loadWorld`
rejects included), and `Unreadable` when the file cannot be read. The header of a file with the right container
version is returned even when it is `Incompatible`, so the Load list can show it.

**Rules fingerprint.** `rulesFingerprint` hashes `kWorldSaveVersion` and every input the loaded rules are built
from: the data files and the raw `mapelem`, `houses`, `units` and `tiles` entries of the packs (the list is
`rulesInputs` in `save_file.cpp`), so a changed input makes older saves incompatible. UI-only data
(`build_menu.json`, `market.json`) is left out. Constants in sim code are covered only by the world version.

**Layout fingerprint test.** `worldSchemaFingerprint` runs `visit` through a `SchemaArchive` and hashes the layout
without values, plus every unit action, task and command alternative and a pool with a freed slot.
"The world save layout matches its version" in `tests/sim/world_save_test.cpp` fails when the layout changed without a
version bump: it needs one row per version in `kSaveVersions` and the newest row to equal the current fingerprint.
A layout change therefore means bumping `kWorldSaveVersion` and appending a row; never edit an old row.

"The save container layout matches its version" in `tests/content/save_file_test.cpp` does the same for the
container: it writes a fixed `SaveFile` (every list one entry, every value set) with `writeSave`, hashes the bytes with
the container version bytes zeroed, and compares with the newest row of `kContainerVersions`, whose version must equal
`kSaveContainerVersion`. A change to the header, session, log or controller blocks, or to the block order, fails it
until `kSaveContainerVersion` is bumped and a row appended. The world and snapshot blobs are opaque to it; their layout
is the world test's.
