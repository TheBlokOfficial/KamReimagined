# Saves

How a game is saved and loaded now. Two layers: the world blob in `kr::sim`, and the save file in `kr::content` that
wraps it. The decisions behind them are [ADR-0002](../decisions/0002-simulation-core.md),
[ADR-0024](../decisions/0024-main-menu.md), [ADR-0030](../decisions/0030-enemy-ai.md) and
[ADR-0048](../decisions/0048-mp-save-and-lobby-return.md).

**World blob.** `saveWorld` writes `BinaryWriter`'s header (the magic `kWorldSaveMagic` and `kWorldSaveVersion`, both
in `src/sim/include/kr/sim/world_save.hpp`), then `World::visit` through a `SaveArchive`, nothing after it. The same
`visit` serves load, state hash and schema fingerprint, and the order of its blocks is in [sim.md](sim.md#save-and-hash).
It holds everything the next tick reads, the pending command queue included, so a save is valid at any frame. It does
not hold the definitions (house types, unit definitions, passability and tree rules, wares): `loadWorld` reads into a
world that already has them, built by `makeRulesWorld`. Events, caches and tick scratch are not saved.

**Save file.** One `<name>.krsave` per save (`src/content/include/kr/content/save_file.hpp`), written to `<path>.tmp`
and renamed over the target. After the magic and the container version (`kSaveContainerVersion`, currently 11),
the file holds length-prefixed blocks in this order:

- **Header:** the world version and rules fingerprint the file was written with, build id (display only), save time,
  map name and path, mode, game ticks and the writer's local hand.
- **Session:** what the world does not hold: player colours, the terrain look with its tile styles, the seed, local hand and mode, the last
  save name, the camera, the ids of deleted mission messages, the campaign id and mission (empty id: not a campaign
  match), the local hand's message log with its unseen flag, and the network match block. A solo save writes a
  zero hand count for that block. With saved hands, the block holds the multiplayer map key and content hash, speed
  in tenths of normal, the state hash of the saved world including its pending command queue, and one row per human
  hand: the hands played in the match, and the saved hands a resumed match started without (never in the match).
  Each row records a hand, map location, team, colour index, player name, kind (Human), and whether the player was
  still in the match. The row count is at most `sim::kMaxPlayers`, and the hands must be unique and below that limit.
  The local hand in either the header or session may be `sim::kNoHand` only with a non-empty network block.
- **Start snapshot:** `saveWorld` before the first tick, for Restart and replay.
- **Command log:** per tick that had commands, the tick and the commands as `sim::encodeCommands` bytes, in insertion
  order. Ticks rise strictly and no entry is empty.
- **World:** `saveWorld` at the saved tick, the state a load resumes from.
- **AI controllers:** per AI hand, the controller kind and its setup (versioned bytes that always restore who plays),
  and the rest of its state as opaque bytes; a kind or version the build does not know starts that controller fresh.
  They sit outside the world blob and its hash.
- **Turns:** input delay D in ticks (1 to 32), the number of turns sealed beyond the saved tick T (0 to 63), the
  sealed turns with commands in the same format as the command log, and the encoded waiting intents in arrival order.
  Only non-empty turns have an entry. Each turn keeps its original tick between T + 1 and T + sealedAhead. The
  world's pending queue carries any commands from turn T. The turns block sits outside the world blob and its hash.

The shell builds a solo save in `Shell::currentSave` and restores it in `Shell::loadMatch`; both are in
`src/game/src/shell.cpp`. Solo saves live in `Saves` beside the executable. Network saves use the separate
`SavesMP` option so the solo Load list scans only `Saves`. The dedicated server writes `paused` in the `SavesMP`
beside its own executable when a return vote passes (`ServerMatch::save`), with `localHand = sim::kNoHand` in header and
session, as it plays no hand. `readSaveHeader` reads the session as well when the
header has `sim::kNoHand`, to verify the network block. `readSaveSession` reads and validates the header and
session for lobby metadata without reading the later blocks.

**Versions.** There are two constants and no migration before the first release.

- `sim::kWorldSaveVersion` changes whenever what `World::visit` writes changes. `loadWorld` accepts only an exact
  match, else `ReadError::UnsupportedVersion`; bytes after the world are `InvalidValue`, and a failed load leaves the
  world unchanged.
- `content::kSaveContainerVersion` changes whenever the file layout above changes, a session field included. The
  comment next to it lists what each version added.

A change of the meaning of a stored field raises the version just as a change of layout does, for the world and for the
container alike: an older save would load without error and be read wrongly. The layout tests below cannot see such a
change and reject two version rows with the same fingerprint, so a bump with an unchanged layout also has to adjust that
check.

`loadSave` reports `SaveStatus::Incompatible` for another container version, another world version or another rules
fingerprint, `Corrupt` for a file that is not a save or has truncated or malformed blocks (a world that `loadWorld`
rejects included), and `Unreadable` when the file cannot be read. `readSaveHeader` returns a valid header of the
current container version even when the rules fingerprint or world version differs, so the Load list can show it.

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
`kSaveContainerVersion`. A change to the header, session, log, controller or turns blocks, or to the block order, fails it
until `kSaveContainerVersion` is bumped and a row appended. The world and snapshot blobs are opaque to it; their layout
is the world test's.
