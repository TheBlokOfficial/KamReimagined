# T1 handover (map download)

Design: [map-transfer.md](../../design/map-transfer.md). T1 is complete: in a room hosted by a game a guest downloads
the room's map, readies and can start on it. Protocol 21.

## Where the screen half is

- `RunPaths::mapsDlDir` ("MapsDL"); `map_path` stores such a map as `mapsdl:`.
- `shell.cpp`: `m_lobbyMaps` (MapsMP and MapsDL) feeds the hosted room, the router's offer and `RemoteLobby`;
  `mapDownloadTarget()`; `remoteLobbyFrame()` lists an installed map (`takeInstalled`) and names a failed download in
  the chat.
- `LobbyPlayers::mapDownload` says button, bar or neither; `heldMapName` is the viewer's own entry for the room's map.

## Open

- No stall timeout: a host that never answers leaves the guest in Requested or Receiving until they leave.
- A download the host ends (status Aborted) brings the button back without a chat line.
- Disconnects mid-transfer have no test (loopback has no peer events).
- A refusal (`MapAbort{0}`) of an earlier request can fail a newer one; the player asks again.
- A host who picks a downloaded map announces it with its `_<HASH8>` suffix, and the picker lists it so.
- The editor's and single-player lists do not include MapsDL.
