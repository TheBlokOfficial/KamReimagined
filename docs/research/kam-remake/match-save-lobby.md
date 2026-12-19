# Remake: multiplayer save and the vote to return to the lobby (stage 8.9)

Reference r16397 (`D:\Projekty\kam_remake_ref`, `c24539f`). Paths are relative to it. Tags: **O** Observable, **I** Internal. Not repeated: lobby slots and start rules ([match-lobby.md](match-lobby.md)), vote and timeout summary ([match-network.md](match-network.md) section 3), lobby-return command ([match-end.md](match-end.md) section 4), wait overlay and drop ([match-reconnect.md](match-reconnect.md)), save screens ([menu-load-save.md](menu-load-save.md)).

**Changelog check (2026-12-19).** The entries after r16397 (`Changelog.txt` lines 17-21: terrain connectivity after script brushes, replays without AI, animals blocking units) touch none of MP save, autosave, return to lobby or the vote: no finding below is changed by a later entry. Earlier entries on these topics (back to lobby waits for the async save thread, line 403; identical saves across locales, 397; `paused` not recycled, 350; autosave ranges, 362) are already in the r16397 code described here.

## 1. MP save

- **O Who and when.** "Save game" in the in-game menu works for MP players and spectators (`src/gui/KM_InterfaceGamePlay.pas:2454`). The tick does not stop. The click calls `gGame.Save(name, UTCNow)` (`:491-502`): a manual save is local, at the clicking peer's own tick, and sends nothing. Every saving peer gets his own file; the files differ.
- **O File.** Free name, default the map name or last name (`:667-670`); overwrite needs a confirm (`:442-450`). Stored in `SavesMP` (`src/common/KM_Defaults.pas:551`; `.sav`, `.bas`, `.rpl`, local-data file `EXT_SAVE_MP_LOCAL`, `src/game/KM_Game.pas:2383`). A player-named overwrite recycles the old folder (`KM_Game.pas:2232-2237`).
- **I Contents.** Header: map title and CRCs, tick, timestamp, mode, difficulty, map size, per hand enabled, human/AI, owner nickname, hand type, colour, team (`KM_Game.pas:2070-2119`), game options, `isMulti` (`:2127-2132`). Body: UID tracker, RNG seed, terrain, hands, AI, pathfinding, projectiles, scripts, speed (`:2150-2188`). Left out in MP so that peers write identical bytes: minimap, UI state, messages, view position, game result (`:2136-2198`); minimap and own start location go to a local file (`:2274-2283`). No room object, ports or player IDs, only nicknames. The command history is the `.rpl` beside it (`:2397-2426`).
- **I Autosave.** Default every 600 ticks, range 300..6000 (`KM_Defaults.pas:322-327`), skipped for a just started game (`KM_Game.pas:3040`, `:3060`), plus one at the end of peacetime (`:3052-3058`). In MP only the host issues `gicGameAutoSave` / `gicGameAutoSaveAfterPT` with a timestamp, so all peers save at one tick (`:2945-2948`); a peer executes it only if his own Autosave setting is on (`src/game/gip/KM_GameInputProcess.pas:1077-1080`). Rotation `autosave` to `autosave01`..., default 5, 1..50 (`KM_Game.pas:1375-1412`); the peacetime one is `autosave_after_pt_end`, one slot (`:1369-1372`). Never recycled (`:2385-2387`).
- **I Identical saves.** Command-driven saves (autosave, return to lobby) are written "identically on all player's computers" so CRCs compare (`:2193-2196`); manual ones are not.

## 2. Loading an MP save from the lobby

- **O Host picks.** Map type "Saved" (list from `SavesMP`); an invalid header (version, format) clears the selection with an error (`src/net/KM_Networking.pas:662-678`). Peacetime and speeds come from the save (`:682-685`); locations reset, random team locations off (`:680`, `:697`).
- **O File check.** Host sends the file name and CRC of the whole `.sav` (`:530-533`); a joiner without the same file downloads it (`:2040-2082`). Start needs an equal game revision (`src/game/KM_GameInfo.pas:161-165`); a data-file CRC mismatch gives a start with a warning (`KM_Networking.pas:899-919`, `KM_GameInfo.pas:225-228`).
- **O Slot matching.** The host matches each human by nickname to the hand with the same saved `OwnerNickname` (`:546-580`); a later joiner likewise (`:1273-1274`). Unused slots close to fit the hand count (`:560-564`). The unmatched stay on "Select". The drop-down lists human-capable hands by saved owner name (`src/gui/pages_menu/KM_GUIMenuLobby.pas:1788-1795`).
- **O Free slots.** Anyone may take any free human-capable hand; the name match is only the default (`KM_Networking.pas:1485-1506`, `:2085-2102`). The host can set a slot to AI (`:983-989`). Spectators as in a map game.
- **O Start rules.** All have chosen a location (closed slots excepted) and are ready (`:925-931`). A saved human need not be present: his hand stays as saved without a controller and its goals are off for the others (`KM_Game.pas:942-952`).
- **I Game start.** The host sends a player-changed command per hand (nickname, human or AI) so the replay records it (`KM_Game.pas:905-920`) and alone sends `gicGameLoadSave` with the tick (`:2845-2846`). Team and colour from the lobby (`:898-903`); the RNG seed from the save (`:2159`).

## 3. Return to lobby vote

- **O Start.** Any non-spectator presses "Vote Go to Lobby" in the game menu (MP and spectate, `KM_InterfaceGamePlay.pas:1384-1387`; hint text 797, button 798, `data/text/text.eng.libx`). No drop event or host button starts it. The button is disabled after the own vote, and for spectators unless only spectators remain (`:3065-3067`).
- **I Count.** Votes go to the host, even his own (`KM_Networking.pas:1121-1125`). Needed: `total div 2 + 1` over human, not dropped slots, spectators excluded unless only they remain (`src/net/KM_NetRoom.pas:962-980`). Disconnected but undropped players count in `total`, so with 2 of 4 present the vote needs 3.
- **O Messages.** System chat only: "%s voted to return to the lobby (need %s more votes)" (796), "(vote passed)" (799), "The vote to return to the lobby failed" (800) (`KM_Networking.pas:2246`, `:2251`, `:2662`). No panel or counter.
- **O Timeout.** 60 s (`src/net/KM_NetConsts.pas:38`), restarted by every new vote (`KM_Networking.pas:2241`, `:2658-2665`); on expiry votes reset.
- **I Passing.** The host announces `gicGameSaveReturnLobby` with a timestamp in the command stream (`KM_GameApp.pas:683-687`); each peer at the same tick saves `paused` (`RETURN_TO_LOBBY_SAVE`, `KM_Defaults.pas:407`), freezes and reports ready (`KM_GameApp.pas:690-697`); when all are ready the host calls `StopGameReturnToLobby` (`KM_Networking.pas:2163-2169`). A lagging peer saves when the command reaches his tick.
- **O Result.** All peers land in the lobby, not on the results page (`KM_GameApp.pas:700-723`). The host's lobby has "Saved" with `paused`, players re-matched by nickname (`KM_GUIMenuLobby.pas:2988-3005`); AI slots are removed (the save re-adds them), disconnected players leave the list (`KM_Networking.pas:2821-2826`). The host can start the save (same seed and tick) or pick another map. A joiner whose `paused` differs from the host's CRC sees message 828 ("Host's paused file does not match local paused file ... might be attempting to cheat") and the selection clears (`:2047-2061`); one without the file downloads it (`:2062-2082`).
- **I Not an end of match.** No result, defeat or stats; the old game object is freed.

## 4. Wait overlay, reconnect, host

- **O No vote from the overlay.** `VoteReturnToLobby` has one caller, the menu button (`KM_InterfaceGamePlay.pas:2035-2037`); the overlay offers only the host's drop ([match-reconnect.md](match-reconnect.md)). The vote is host-evaluated and needs no game tick, but the save command runs at a tick, so a peer that never comes blocks the return until dropped (inference from `KM_Networking.pas:2163-2169`, not run).
- **I Reconnect route.** Reconnect needs the live process; after the return, a player who lost his process joins the lobby as a new joiner and takes his hand by name (section 2): the only way back for a crashed client.
- **I Host.** The vote is counted by whoever is host (`IsHost`, `KM_Networking.pas:2659`), also after migration; the server only relays.

## Gaps

Whether a vote started before a host migration survives; whether a dedicated server can hold `paused` and how its players get the file; behaviour on a failed `paused` download (only the mismatch message was found).
