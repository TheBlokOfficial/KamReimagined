# Map download in the multiplayer lobby

Design note, 2026-12-24 (backlog B-136). Reference behaviour:
[research](../research/kam-remake/map-transfer.md). Practice of other engines marked *(knowledge)* was not fetched.

## Where we start

The room already compares `LobbyState.mapHash` with the guest's copy, the guest reports `MapMissing`, the room refuses
ready and Start while `mapBytesTotal != 0`, and the lobby page draws the button and both bars
(`lobby_room.cpp:385-408`, `remote_lobby.cpp:349-368`). Missing: the bytes, a place to put them and a way to find them.
`wireRequests` drops `DownloadMap` (`lobby_session.cpp:250-251`).

**The dedicated server holds maps.** It simulates the match, so it offers only maps in its own `MapsMP` and refuses
`SetMap` for a missing or different one, with a log line only (`lobby_server.cpp:169-180`, `lobby_room.cpp:488-498`).
An owner with a map only they have cannot play it there today.

## Who sends

| Variant | What | For | Against |
|---|---|---|---|
| A. Room authority sends | The machine that owns `LobbyRoom` (host game or server) sends to guests | One direction, one trusted copy | On a server only its own maps can be chosen |
| **B. A, plus upload to the server** | As A; when the server lacks the owner's map, the owner sends it first | Any map the owner has works on both setups, as in Remake | The server accepts files from a client |
| C. Server relays the owner's file to guests | As Remake | No server storage | Impossible: our server must load the map to simulate |

**Recommended: B**, with A first and the upload as its own slice. Runner-up: A; it is enough if the dedicated server's
map set is meant to be curated by whoever runs it.

## How it travels

| Variant | For | Against |
|---|---|---|
| **1. Chunks with a small window over the game connection** | Progress, abort, bounded delay for lobby traffic; works on a LAN without internet | Own framing |
| 2. One message on the bulk lane, as `MatchSnapshot` | Least code | No progress until the end, no abort, a large packet queues ahead of chat and state |
| 3. Download from a web repository (OpenRA's resource centre, Spring's *(knowledge)*) | Host uploads nothing | A service and a new library; own maps must be published first |

**Recommended: 1.** Warcraft III likewise sends the host's map in the lobby with a per-player percentage *(knowledge)*;
Factorio sends the whole state to a joiner *(knowledge)*, which is our `MatchSnapshot` and comes too late for ready.

## Design

**What travels.** The files that decide the hash (`map_catalog.cpp:144-168`): `.krmap` and the layer file that
`krMapLayerPath` names, or `.map`, `.dat` and `.txt`, plus `<name>.<code>.libx` for a Remake map. Never `.script`,
audio, PDF or caches: we do not use them. A generated map is an ordinary saved `.krmap` pair (inference: the lobby lists
only maps on disk). Saved matches need no transfer of the save, the guest gets the snapshot at Start; a guest lacking
the save's map downloads it as any other.

**No file names on the wire.** A bundle is a list of `{kind: u8, language: 3 letters, size: u32, bytes}`, `kind` an
enum of the six file types above, deflated once with `data::deflate`. The receiver builds every name from its own
validated folder name, so a sender cannot escape the folder or add an executable. The layer file always lands under its
final name `.krlayers`.

**Identity.** The existing `mapContentHash`. The receiver computes it over the staged files and compares it with the
room's. `.libx` is outside the hash (texts only), as today. FNV folded to 32 bits detects differences, not forgery;
acceptable, since the sender is the authority anyway.

**Messages** (appended to `net::Message`, protocol 20 to 21):

| Message | Direction | Fields |
|---|---|---|
| `MapFetch` | guest to authority | `mapHash` |
| `MapOffer` | sender to receiver | `transferId`, `mapHash`, `packedBytes`, `rawBytes` |
| `MapChunk` | sender to receiver | `transferId`, `offset`, `bytes` (at most 16 KiB) |
| `MapAbort` | either | `transferId`, `reason` |

The guest answers `MapOffer` with the existing `MapMissing{packedBytes}`, which gives the row its real total, and each
chunk with `MapProgress{received}`. That one message is both the acknowledgement and what everyone's bar shows.
`received == total` means "holds the map", so it is sent only after the install has succeeded.

**Flow.** `Lane::Bulk`, 16 KiB chunks, 4 unacknowledged per guest (64 KiB), 192 KiB across all guests, shared equally.
ENet's reliable send window is per peer, not per channel (inference, not checked in the pinned fork), so this bound is
also how much lobby traffic can wait behind the file. Estimate from the poll periods (16 ms game, 5 ms server): about
2 MB/s on a LAN, about 300 KB/s at 200 ms RTT; a map of a few hundred KB takes seconds at worst. No new `Transport`
method is needed.

**Cancel, change, disconnect.** Restart from zero, no resume. A map or save change aborts every transfer (the sender
compares its hash with the room's each pump; the guest drops its buffer on a `LobbyState` with another hash). Late
chunks fail the `transferId` check. Kick, leave or a lost peer drops that transfer; a lost host drops the buffer. No
cancel button, as in the reference: leaving the lobby cancels. A second `MapFetch` restarts that guest's transfer. A
transfer with no progress for 30 s is aborted and the button returns. A failed install does the same and writes a
system line in the chat.

**Safety.** Before allocating: `packedBytes` at most 32 MB, `rawBytes` at most 96 MB (above the format's 16 + 64 MB),
at most 40 files, each within its format's own limit. Chunks must arrive at the expected offset and never exceed the
offer. Inflate with `rawBytes` as the output cap. The folder name is the lobby key, checked with `isValidSaveName` and
refused with a leading dot. Write to `MapsDL/.incoming/<transferId>/` (the catalogue does not list it), check the hash,
load with the existing readers (`readKrMap` and `validateMap`, or mission and map header), then rename the folder. An
incomplete staging folder is removed at the next start. Nothing is ever written to `Maps` or `MapsMP`. The Remake
mission readers have not been audited against hostile input: slice 1 adds malformed-bundle tests.

**Where it lands.** `MapsDL/<name>_<HASH8>/<name>_<HASH8>.*` beside the game, as the reference. If that folder exists
with the right hash, it is used. If its content no longer matches (edited by hand), it is moved aside to
`<folder>.old`, never deleted.

**Finding it.** `findLobbyMap(maps, key)` becomes a lookup by key **and** hash: `key` among multiplayer maps, else
`<key>_<HASH8>` among downloaded ones. A downloaded map picked by a later host is announced without its suffix. The
server's map list and lookups use the same function.

**Without a restart.** Today a rescan drops the lobby (`shell.cpp:1347`) and `LobbySession` and `RemoteLobby` hold a
span of the catalogue. The lobby gets a map list it can append to; after an install the entry is added, cached hashes
are dropped and the setup panel shows the preview and description. The lobby list shows multiplayer and downloaded
maps; the editor's disabled "downloaded" radio is enabled.

**Ready, start, save, replay, reconnect.** Ready stays refused until the map is held, and is not set automatically.
Start is already blocked. `map_path` gains a `mapsdl:` prefix so a save or replay of a downloaded map finds it again;
`MapsDL` is never cleaned by the game. Reconnect is unaffected: the same process keeps its world and map. No sim or
save-format change.

**Upload to the server.** When `SetMap` names a map the server lacks or holds differently, the server answers
`MapWanted{key, mapHash}` to the owner, who sends `MapOffer` and chunks; a new `MapAck` paces them. Only the room
owner, only the requested hash, one upload at a time, same checks, stored in the server's `MapsDL`; then the `SetMap` is
applied. Until then the room keeps the old map and the owner sees a chat line with progress. A quota (50 maps, 200 MB;
refuse when full) and `--no-map-upload` limit a public server.

**Modules.** `content`: bundle pack, unpack, install. `net`: messages. `host`: `MapSender` and `MapReceiver` (the
router routes the new kinds in the lobby phase; both work for server and game). `game`: the guest side and the map
list. No new module edge or dependency.

**Licensing.** No new question while the project is private
([ADR-0003](../decisions/0003-asset-pipeline.md)): the game and server packages already carry the Remake maps listed in
`assets_src` (`cmake/KrPackage.cmake:9-16`), so players have those and nothing is sent for them. Transfer matters only
for maps outside that list (community maps added by hand, or our own), copied between the players' machines as Remake
does. They cannot be assumed present. Before a public release the question is about the packaged maps, not this feature.

## Slices

Sizes are estimates in lines read/written.

| # | Goal | Module: files | R/W | Critical tests |
|---|---|---|---|---|
| T1 | Thin end to end, host from game: Download fetches the map, installs it, guest can ready. All safety checks. Closes B-136 | net: `message.*`; content: new `map_bundle.*`; host: new `map_sender.*`, `peer_router.*`, `lobby_maps.*`; game: `remote_lobby.*`, `lobby_session.cpp`, `shell.cpp`, `run_paths.hpp`, `map_path.*` | 2600/900 | message round trip and bounds; bundle round trip for both formats with equal hash; refused: oversize, bad kind or language, bad key, wrong hash, truncated; existing folder never overwritten; host and guest over loopback until ready |
| T2 | Robustness: window shared by several guests, map or save change mid-transfer, disconnect, stall timeout, chat line on failure; the server sends its maps | host: `map_sender.*`, `lobby_room.*`; game: `remote_lobby.*`; server: `lobby_server.cpp` | 1500/400 | two guests at once; change mid-transfer then a second download succeeds; stale chunk dropped |
| T3 | Downloaded maps everywhere: lobby list and picking one as host, preview after install, editor radio, single-player list, save and replay | menu: `lobby_setup_panel.*`, `map_editor_page.*`, `single_map_page.*`; game: `shell.cpp`, map list | 2200/450 | suffix stripped and found by hash; save on a downloaded map loads |
| T4 | Upload from the owner to the dedicated server, quota and switch | net: `message.*`; host: `map_receiver.*`, `lobby_room.*`; server: `lobby_server.*`, `serve_options.*`; game: `remote_lobby.*` | 2000/550 | only the owner and the wanted hash accepted; quota refuses; uploaded map starts a match |

T1 changes the wire and T4 changes it again (protocol 22); both run the full quick suite. T1 is at the upper end for one
agent: if its map shows more, cut `map_bundle` with its tests off as a first commit of its own.

## Questions for the owner

1. **May a dedicated server take a map from the room owner and keep it?** Recommended: yes, on by default, with the
   quota and the switch above. It matches what a Remake player can do (any own map on any server); "no" drops T4 and
   the server's operator copies maps by hand.

Everything else follows the reference: a click starts the download, no cancel button, the `MapsDL` folder and naming.
Deviations from it, all invisible or stricter, need no decision: no scripts, sounds or PDFs are sent, size limits, and
staging with a check before install. Deviation #87's map half (and its owner-facing text) is to be removed with T1.
