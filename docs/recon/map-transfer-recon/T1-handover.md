# T1 handover (map download)

Design: [map-transfer.md](../../design/map-transfer.md). Done: `content/map_bundle.*` with tests (pack, unpack,
install with staging, hash, readers, never overwrite). No wire change yet. Left: messages, host, game, menu.

## Claims of the design checked against the code

- True: the room already takes `MapMissing{total}` and `MapProgress{received}` (`lobby_room.cpp:412-429`), refuses
  ready and Start while `mapBytesTotal != 0`; `wireRequests` drops `DownloadMap` (`lobby_session.cpp:250`).
- Order holds only within a lane: `MapOffer`, `MapChunk` and the sender's `MapAbort` all go on `Lane::Bulk`.
- `map_bundle` stages under `.incoming/<folder name>`, not `<transferId>`; it clears `.incoming` at the start of
  each install, so nothing else is needed at game start.
- Unchecked: whether `path::string()` and `folder / std::string` (used by `MapCatalog` and `mapContentHash`) are
  UTF-8 on this toolchain. If not, a non-ASCII key ends in `HashMismatch` (safe, but the download fails). Test one.

## Remaining steps

1. `net`: append `MapFetch{mapHash}`, `MapOffer{transferId, mapHash, packedBytes, rawBytes}`,
   `MapChunk{transferId, offset, bytes<=16K}`, `MapAbort{transferId, reason}`; protocol 20 to 21. Add
   `LobbyState::mapsOffered` (bool): a dedicated server leaves it false and the guest offers no button.
2. `host`: `MapSender` (owned by `PeerRouter`, fed by a `MapSource(key, hash)` callback the shell sets, which
   also sets `mapsOffered`). Per peer: restart on a second fetch; ack = the peer's `MapProgress` request, accepted
   only if `<= sent`; window 64 KiB per peer, 192 KiB shared, at least one chunk; in `pump` abort when the room's
   `mapHash` differs; drop on `lose`, on the room's dropped peers and on leaving Lobby. Answer every refused fetch
   with `MapAbort{0}`. `MapReceiver`: ceilings (32 MiB packed, `kMaxMapBundleBytes` raw) before storing, append
   only (no allocation from the offer), exact offset, inflate capped at the offer's `rawBytes`.
3. `game`, `RemoteLobby`: on `DownloadMap` send `MapFetch`; on offer send `MapMissing{packedBytes}`; per chunk
   `MapProgress{received}`, the last one only after `installMapBundle` succeeded; on failure `MapAbort` and
   `MapMissing{1}` again. Drop the buffer on a state with another hash; answer an unwanted offer with `MapAbort`.
   When the map is held but the own row still has a total, send `MapProgress{total}`: a `MapMissing` for the
   previous map can land after the host changed it, which would leave the guest unable to ready.
4. Maps list: `RunPaths::mapsDlDir` ("MapsDL", also set in `app/main.cpp` and made absolute in the shell);
   `RemoteLobby` owns a copy of MapsMP plus a scan of MapsDL, appends after an install, and the shell's
   `startGuestMatch` reads that list. `findLobbyMap(maps, key, hash)`: the entry `downloadedMapName(key, hash)` if
   present, else `key` (used by `lobbyPlayers`, `reportMissingMap`, `guest_start.cpp`, `lobbyMatchRequest`).
   `KrMapRules` come from `SimData`/`ImportData` as in `mapdoc/src/map_file.cpp:20-27`.
   `map_path`: `mapsdl:` prefix.
5. `menu`: `LobbyPlayers::downloadOffered` hides the button; `LobbySetupPanel::m_requested` stays set after an
   aborted download, so add a counter in `LobbyPlayers` whose change resets it (also reset it when the missing
   map's name changes).
6. Tests: message round trip and malformed input; receiver refusals; host (`PeerRouter`) and `RemoteLobby` over
   loopback until ready. Full quick suite (wire change). `overview.md` if a module's description changes.
