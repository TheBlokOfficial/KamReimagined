# Map and save transfer in the lobby

Reference checkout `c24539f`, read only. Paths are relative to `src/`; `N` = `net/KM_Networking.pas`, `FT` =
`net/KM_NetFileTransfer.pas`, `L` = `gui/pages_menu/KM_GUIMenuLobby.pas`, `R` = `net/KM_NetRoom.pas`. Extends
[match-lobby.md](match-lobby.md) and [match-save-lobby.md](match-save-lobby.md). No post-r16397 change was looked for
beyond a keyword search of `Changelog.txt`; the matching entries (`:190-191`, `:824`, `:1366-1457`) were not dated.

## Who sends what

- **Observable.** The lobby host (the player who picked the map) sends; a joiner asks for it (`N:1105-1117`,
  `N:2753-2790`). The dedicated server only relays and holds no map (inference from the host-side handling).
- **Observable.** Nothing downloads by itself: a missing map shows the map name and a "Download" button (`L:2682-2708`,
  `L:1175-1180`). The auto-start argument is always `False` (`N:1310`, `:2028`, `:2081`).
- **Observable.** "Missing" means: no valid map of that name with the host's CRC among multiplayer maps, and none named
  `<name>_<CRC>` among downloaded ones (`N:1996-2030`).
- **Internal.** Identity is one CRC: `.dat` xor `.map`, `.txt`, `.libx`, the main script and included scripts
  (`mission/KM_Maps.pas:392-421`, `:437`). The host re-checks it at Start and refuses on a change (`N:971-981`).
- **Observable.** Sent: `.map`, `.dat`, `.script` with includes, `.txt`, `.pdf`, and `<name>.*` files of `libx`, `wav`,
  `ogg`, `pdf`, `tiles` (`FT:79-81`, `:133-188`). A save transfers its three files the same way (`FT:82`, `:190-195`).

## Protocol

- **Internal.** All files go into one zlib-compressed stream in memory (`FT:118-207`), cut into 1024-byte chunks, each
  carrying the total size (`FT:243-252`; `net/KM_NetTypes.pas:35`).
- **Internal.** Flow control: at most 80 unacknowledged chunks, divided between the active transfers, and only while the
  socket's send buffer is empty (`FT:501-524`; `net/KM_NetTypes.pas:38`). Up to one transfer per other lobby slot
  (`FT:10`). A new request from the same player restarts theirs (`FT:469-476`).
- **Internal.** The receiver keeps everything in memory, acknowledges each chunk and unpacks at the end (`N:1805-1832`).
  No size ceiling on the total or on a file was found. It checks the transfer type, the bundle name and each extension
  (`FT:375-392`); the postfix and the script file name from the sender are put into the path unchecked (`FT:403-406`).

## What players see

- **Observable.** The downloading player: a progress bar in the setup panel with `<n>kb / <total>kb` (`L:2850-2862`).
- **Observable.** Everyone else: a bar captioned "Downloading" in that player's row of the player table, with the same
  numbers, hidden when complete (`N:1813-1816`, `:1834-1850`, `L:2865-2881`).
- **Observable.** A player without the map shows "not ready" even after pressing Ready; a spectator has a third icon,
  "ready but needs the map" (`L:1631-1647`).
- **Observable.** Start needs every connected human ready **and** holding the map (`R:813-821`, `N:925-926`).

## Where it lands

- **Observable.** `MapsDL/<name>_<CRC 8 hex>/<name>_<CRC 8 hex>.<ext>` (`N:2007-2009`, `FT:94-103`, `:300-309`), always
  with the suffix, so the player's `MapsMP` map of the same name is untouched. Saves go to one fixed `downloaded` slot
  that is emptied first (`FT:321-325`).
- **Observable.** In that folder, existing files starting with the bundle name are deleted before writing (`FT:310-318`).
  Files are written directly to their final place (`FT:408-413`); there is no temporary folder or rename.
- **Observable.** Downloaded maps are listed with multiplayer maps in the lobby (`L:257`), in the single-player list and
  in the editor ([menu-single-map.md](menu-single-map.md), [editor-navigation.md](editor-navigation.md)).
- **Observable.** A host can pick a downloaded map. It is announced without the suffix (`N:535-537`,
  `mission/KM_Maps.pas:898-904`); a downloaded map edited so the suffix no longer matches is refused (`N:633-638`).
- **Internal.** After the last chunk the host sends "file end", then the map selection again; the joiner looks the map up
  and checks the CRC as usual, so a bad transfer shows "missing" again (`N:2631-2636`, `N:1996-2030`).

## Interruptions

| Event | Behaviour | Source |
|---|---|---|
| Host changes or clears the map | All sends abort, the joiner drops its partial data, bars disappear (Observable) | `N:585-587`, `:601`, `:647`, `:1989`, `:1999`, `L:2891-2897` |
| Downloader disconnects | The host drops that sender (Observable) | `N:1435`, `:1928`, `FT:440-447` |
| Host leaves, host role moves | The joiner drops the download and sees the map as missing again, with an empty message (Observable) | `N:1306-1311` |
| Request for a map that is no longer chosen, or packing fails | The host answers "file end" with no data (Observable: nothing arrives) | `N:2755-2787`, `FT:362` |
| Cancel | No cancel button was found; leaving the lobby or a map change ends a transfer (Observable, by absence) | `L:593-601` |
| Resume | None: a new request starts from the first byte (Internal) | `FT:469-476` |

Not verified: what the map list shows for a suffixed name; whether the reference reloads its lists at once after a
download.
