# Changelog

Player-visible changes per release, newest first. Versions follow [Semantic Versioning](https://semver.org/): `0.x`
until the first complete public release; the version lives in the top-level `project()` of `CMakeLists.txt`.

## [0.5.0] - 2026-12-23

### New

- A map editor in the main menu makes new maps and edits existing ones, including Knights and Merchants maps.
- The editor paints ground, deposits, height and objects, places houses, roads and units, and sets up players.
- The editor can resize a map, list its problems, undo, and try the map in a match without saving.
- Your own maps can be played in single player, in the multiplayer lobby and on the dedicated server.

### Changed

- Saves made by 0.4.0 no longer load; the Load list marks them as incompatible.
- The minimap shows citizens, and roads in their owner's colour.
- Mining uncovers the ground under a deposit, and a stone mountain sinks as it is mined.

### Fixed

- Remake missions now set up their houses and their training and trade blocks as their scripts say.
- A broken map file no longer stops the game or the server from starting.
- The lobby respects maps that block colour choice, and keeps the colours of a map's computer players for them.
- The dedicated server now enforces its player limit.
- A match with differing maps is called off with a message instead of leaving everyone waiting.
- Chat lines are no longer lost while a player is returning to a match.
- A player back in a resumed multiplayer save is no longer reported as having left.

## [0.4.0] - 2026-12-21

### New

- Multiplayer: play a match together over the network, joining by IP address or from the list of LAN games.
- A dedicated server, in its own ZIP, hosts lobbies and matches.
- Multiplayer matches can be saved and resumed from the lobby; players can vote to save and return to it.
- A guest who loses the connection can reconnect, and the host can drop a player the match is waiting for.
- The host controls pause and game speed for everyone.
- Lobby and match chat with notices and sounds; the match chat panel can be resized.
- Start locations can be picked on the lobby's map preview.
- Text fields support selecting text.
- The game has its own icon.

### Changed

- Saves made by 0.3.0 no longer load; the Load list marks them as incompatible.
- The game speeds are x1, x3, x6 and x10.

### Fixed

- The camera no longer starts outside the map near an edge or corner.
- A loaded save no longer shows its notices twice.

## [0.3.0] - 2026-12-14

### New

- Multiplayer menus: a server list and a lobby with map choice, player slots and chat (no network play yet).
- A match set up in the lobby starts with the chosen map, speed, locations, teams and colours.
- After a lobby match you can return to the same lobby.
- With several human players in a match, the message log reports who wins or is defeated.

### Changed

- Trees, fields and stones under grey fog look as you last saw them.
- The camera stops near the edge of the explored area, and exploring no longer moves or zooms it.
- The minimap keeps the map's proportions and shows the area the camera sees.

## [0.2.1] - 2026-12-09

- Hungry citizens without a home go to the inn to eat.
- A school's fill order takes the slot its first unit frees by starting.
- Units and field fences are lit by the fog per pixel at the fog's edge.
- Only citizens that have their own hand-layer frames draw it.
- The unit portrait in the house and unit panels lifts less on hover.
- Menu lists repeat Up, Down, Page Up and Page Down while the key is held.
- The single-map description is a scrollable memo with coloured Author and Version lines.
- The in-game load list takes the keyboard focus, and the camera ignores the keys meanwhile.
- Game time on the in-game menu page runs live.
- The location dropdown shows its caption while no map is selected.

## [0.2.0] - 2026-12-08

- Portable zip package, no console window.
- Player and developer modes (`--player`, `--dev`); the package starts in player mode, where every game entry is
  greyed out until its area is finished. Only Settings and Exit are active. A "Developer mode" checkbox in Options
  switches the mode; a launch flag only sets the mode at start and is not saved.
- The game no longer reads the KaM Remake installation at runtime; its assets are imported at build time.

## [0.1.0] - 2026-12-07

First versioned build, a snapshot of the work so far.

- World from Remake's TSK and TPR missions: terrain, objects, houses, units, camera and minimap.
- Full economy: construction, serfs and logistics, production chains, food, the marketplace and the ware distribution.
- Army: recruitment and equipment in the barracks, group orders, formations, combat, hungry groups.
- Fog of war.
- Game loop: main menu, mission start, objectives, victory and defeat screens, pause menu with save and load, building
  unlocks, sound, loading screen.
- Enemy AI of the classic missions: defence positions, response to attacks, attacks.
- Mission events: messages, unit orders, reactions to attacks.
- Message log with hungry-group alerts.
- Version label in the main menu and in `crash.log`.
