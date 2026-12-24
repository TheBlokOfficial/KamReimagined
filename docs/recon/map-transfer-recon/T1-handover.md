# T1 handover (map download)

Design: [map-transfer.md](../../design/map-transfer.md). Done: `content/map_bundle.*`, the wire (protocol 21),
`host/map_sender.*`, `host/map_receiver.*`, the router's routing, `findLobbyMap(maps, key, hash)` and the guest
side in `game/remote_lobby.*`. The hosting shell offers its MapsMP maps. Non-ASCII map names hash and install.

## Left (T1c): no player can download yet

1. Call `RemoteLobby::enableMapDownloads({directory, rules, languageChain})` after `m_remote.emplace` in
   `shell.cpp`: `RunPaths::mapsDlDir` ("MapsDL", also set in `app/main.cpp`, made absolute in the shell), rules as
   in `mapdoc/src/map_file.cpp:20-27`. The tables behind `rules` must outlive the lobby.
2. Pass the constructor MapsMP plus a scan of MapsDL, so a map downloaded earlier is held. `startGuestMatch`
   already reads `m_remote->maps()`. `map_path` needs a `mapsdl:` prefix for such a map.
3. Menu: `DownloadMap` already reaches `RemoteLobby::send`. Hide the button when `canDownloadMap()` is false
   (`LobbyPlayers` has no field for it yet). `LobbySetupPanel::m_requested` stays set after a failed or aborted
   download: reset it from `mapDownload().status` and `.attempt`. A failed one deserves a chat line.
4. Full quick suite (wire change).

## Open

- No stall timeout: a host that never answers leaves the guest in Requested or Receiving.
- Disconnects mid-transfer have no test (loopback has no peer events).
- A refusal (`MapAbort{0}`) of an earlier request can fail a newer one; the player asks again.
