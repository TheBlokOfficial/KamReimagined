# Changelog

Player-visible changes per release, newest first. Versions follow [Semantic Versioning](https://semver.org/): `0.x`
until the first complete public release; the version lives in the top-level `project()` of `CMakeLists.txt`.

## [Unreleased]

- A downloaded map that declares an absurd number of players, or lies in a folder with a broken name, no longer stops the game or the server from starting.
- A downloaded map with a huge unit group no longer freezes the map preview.
- Names with letters such as the Cyrillic "а" are accepted for saved games.
- On Remake maps, units that stood where the script lays a storehouse over them start beside it.
- Closing the window (or Alt+F4) while the map editor holds unsaved changes asks about them first.
- In the map editor a failed save or test is shown also when another page, view or question was open, a map opened without its mission says so, and the number keys do not switch the player while the mouse is painting.
- A map made in the editor says whether dynamic fog of war is on or off and may lock it, on the new "Map settings" page; single player, the lobby and the test match follow it.
- The map editor changes the size of a map: tiles are added or cut on each of the four sides, the minimap shows the new bounds, the page names what a cut removes, and one undo takes the change back.
- The map editor checks the map: the button at the foot shows how many problems there are and lists them, a click or F3 goes to the place; only a map without a human player cannot be tested until that is put right.
- The map editor's player settings place fog reveal markers of a chosen radius (the right button removes one) and can reveal the whole map for a player; the start marker is drawn for the chosen player, and every player's reveal markers with their areas as circles in the owner's colour.
- The map editor writes over every ore and stone vein how many wares it yields, and over every water body how many fish it holds.
- In the map editor a left click with no tool chosen selects on every page, also with no ground chosen on the Painting page; a second click on the chosen terrain sub-tab puts its tool away.
- The map editor's Objects page offers every placeable map object in ten categories, scattered with a density from 1 to 5 or placed one by one, with a choice of tree age and object replacing; ground painting can scatter fitting objects.
- In the map editor the ground brush has "Random elements" and "Random rotation" checkboxes; with random rotation off, as it is for water at first, the R key turns the tiles being laid, so a river can flow one way.
- In the map editor the ground brush has a slope slider, which sets how much the ore falls towards the rim of the brush (0: not at all), and a "Mask" checkbox, which keeps a stroke on the kind of ground it started on; the ground swatches are smaller, six to a row.
- In the map editor the right button moves the selected citizen, warrior group or animal; held and dragged, it chooses which way a citizen or group faces.
- A side panel tab is drawn pressed only while its own page is what the panel shows, in a match and in the map editor.
- In the map editor the ground brush paints everywhere, also under houses, roads and fields, which stay where they are.
- In the map editor the stone, coal, iron and gold ground buttons show the amount of ore from 1 to 5, stepped with further left and right clicks; the brush lays it in its middle and less towards its rim.
- In the map editor the selected house, unit, group or shoal can be edited: a house's health, repair, delivery, worker, wares and barracks flag point; a unit's condition; a group's direction, columns and size; a shoal's fish.
- In the map editor, a click with no tool in hand selects a house, unit, warrior group or animal and shows its values in the match's panel.
- Imported Remake missions start their houses as the script sets them: damaged, closed to the worker, not taking or giving out wares, and with the barracks' flag point.
- The map editor's Town tab places and erases citizens, warrior groups and animals.
- The map editor's Town tab places houses, roads, fields and vineyards for the active player, with a chosen growth stage, and erases them with the erase tool; a right click lets go of the tool.
- The map editor's Players tab has sub-tabs: the player's settings and their locks of houses, units and trade.
- Roads take their owner's colour on the minimap and in the menu's map preview; saved maps keep who owns a road.
- Citizens are shown on the minimap, in a match, when spectating and in the map editor.
- On the map editor's Players page the minimap shows each player's start as a numbered circle in their colour, with lines joining a team. A player without a start is marked at their storehouse, else their first house or unit, on the map lists' previews too.
- The map editor marks a player's start with a small house, which follows the pointer while the start is being set; a right click cancels the setting.
- On the map editor's Players page the minimap shows each player's start as a numbered circle in their colour, with lines joining a team.
- The map editor marks a player's start with a small grey house, which follows the pointer while the start is being set.
- A map can forbid a player to train given units and to trade given wares; Remake missions with such blocks now apply them.
- In the map editor, the height brush's speed goes up to 255, the largest height.
- In the map editor, the height brush also moves the ground under houses; a house stays in place and follows the ground.
- On Knights and Merchants maps, painting next to water and other ground the map stores no kind for draws the transitions, and that water is no longer walkable beside the new ground.
- The map editor's panel: smaller brush shape buttons, small square-like sub-tabs with pictures (Town included), no count on the Layers button and lower bottom buttons.
- The map editor's Menu tab has no title and holds "Try map", and a click on the open tab closes it.
- On the map editor's Painting page a right click on the map, or a second click on the chosen ground, lets go of it.
- In Polish the map editor calls the player's village "osada".
- The map editor's map list renames (F2) and deletes (Delete key, to the recycle bin) maps of the game's own format, after asking.
- On Knights and Merchants maps saved with an old ground numbering, painting beside a mountain keeps that mountain's own border, and the ground flattens under houses near mountains as the map's pictures show.
- The map editor's Players page offers teams 1 to 7, and its "Computer" box is called "AI".
- The map editor's tabs and pages no longer move down as players are added: the panel keeps room for three rows of player squares.
- A map in the map editor always has at least one player: a new map, or an opened one without any, starts with player 1.
- The map editor's Menu tab is laid out as the match's menu: Save map, which asks for the name, the game's settings and, set apart, closing the editor, which asks about unsaved changes. New and existing maps are opened from the main menu.
- The map editor's brush size is the side in tiles: 1 paints one tile, 2 paints 2x2, up to 32; 0 still paints a single corner. The Height page keeps a size of its own.
- In the map editor, painting ore over an existing mountain covers every tile under the brush.
- The map editor's Terrain tab has three sub-tabs, smaller than the tabs and as wide as the panel together: Painting, Height and Objects, where trees are planted.
- The map editor paints coal, iron ore and gold ore beside the ground kinds, and painted stone and ores can be mined.
- The map editor's Players page is headed "Player settings", its start and remove buttons are shorter and say the details in their hints.
- No text of the map editor's panel runs past the column's margin.
- The map layers, in the editor and in a match, no longer include mine sites, steepness and connected areas.
- In the map editor, painting terrain shows under the mouse the ground a click would lay, in the brush's shape and size, instead of an outline.
- The map editor's ground painting page is called "Painting".
- The map editor's panel looks like the match panel: the game's own pictures on its tabs and buttons, the same pressed tab, thin outlines round player squares, shorter page titles and a bevel round each ground swatch.
- The map editor shows the map's name and, under the mouse, X, Y and Z in the original's white font over the top left corner of the map, instead of at the foot of the panel; tiles count from 1.
- The map editor's panel no longer says whether the map is saved; its bottom buttons stand lower.
- The map editor's question before closing with unsaved changes is the match's page for leaving, with "Close editor" and "Go back".
- The map editor's bottom buttons are as large as the tabs, with a separate "Try map" button under them.
- The box of map layers, in the editor and in a match, darkens the map less, and its closing X looks like its other controls.
- The map editor offers the same 26 player colours as the multiplayer lobby, each named in its hint.
- On the map editor's Height page, the hint names what the mouse buttons do in the mode under the pointer.
- A map in the game's own format placed in the Maps folder appears in the single player map list and can be played.
- Maps in the game's own format show their preview picture in the menu and the multiplayer lobby, without the owners' colours on roads and fields.
- Mining uncovers the ground under a deposit: a stone mountain sinks hit by hit to the height under it, mined-out coal shows the ground beneath, and places for iron and gold mines beside them stay usable.
- A map in the game's own format placed in the MapsMP folder can be picked in the multiplayer lobby and on the dedicated server; machines with different copies of it do not start together.
- The map editor shows the opened or new map: the player can scroll, zoom and look around it.
- In the map editor, dragging with the left button plants trees that suit the ground, and dragging with the right button removes trees and other map objects. Ctrl+Z takes back the last drag and Ctrl+Y or Ctrl+Shift+Z repeats it.
- The map editor paints terrain: pick a ground from pictures, a brush size (also Ctrl+mouse wheel) and a circle or square, drag with the left button to paint; Alt+click picks the ground under the pointer.
- The map editor saves the map (Ctrl+S); a new map or a Knights and Merchants map is saved as a copy under a new name in the Maps folder; the copy of a Knights and Merchants map keeps its description and author (in English where the map has several languages), without its mission texts and scripted events.
- Try in the map editor (Ctrl+T) plays the map as it is, without saving, and returns to the edit when the match ends.
- The map editor's Close button asks before discarding unsaved changes; closing the game window does not ask.
- The map editor shows a minimap of the edited map with its roads, houses, warriors and the camera's view; clicking or dragging on it moves the camera.
- The map editor has a box of map layers (the Layers button or L; G for the grid): passability and grid, remembered between sessions.
- The map editor's left panel has a new layout: player squares with a plus, tabs and tool buttons, all ground kinds at once in rows by family, and undo, redo, layers, problems and "Try map" at the bottom.
- The map editor's Players page sets up each player: human or computer, team, colour and start (a small grey house on the map shows it), and removes a player with their houses and units; Ctrl+Z brings them back.
- In the map editor's height tool, Flatten has its opposite: the left button roughens the ground and the right button flattens it.
- The map editor's brushes show one outline of their whole circle or square, following the ground; the height brush also marks each vertex it will change with a red dot that fades where it changes less.
- A new map in the map editor starts as grass on slightly uneven ground, different each time, instead of completely flat.
- The map editor shapes the land: on the Height page the player raises and lowers, flattens, smooths or sets a fixed height while holding the mouse button, with a chosen brush size and shape, slope and speed; the right button reverses raising and lowering.
- The dedicated server refuses players over its `max-players` limit; a place freed by a leaver can be taken again.
- In the map editor group flags wave like the house flags.
- Opening a map in the editor shows the loading page.
- The map editor opens on the start of the map's default player, with that player chosen, instead of on the last player in the middle of the map.
- A match whose map differs between the players is called off with a message instead of leaving everyone waiting.
- Chat lines sent while a player is returning to a match are no longer lost.
- A player who took their hand back in a resumed multiplayer save is no longer reported as having left the match.

## [0.4.0] - 2026-12-21

- A multiplayer save resumed from the match start, with a guest taking a saved hand, runs.
- A defeated host who opens the statistics no longer pauses the players still playing.
- Chat and password fields stop at 255 characters, the most the network carries, instead of silently dropping a longer text.
- Player names and chat refuse characters that could fake chat lines.
- The dedicated server accepts a `server.properties` saved with a UTF-8 BOM and limits what a connected peer can make it write to its log.
- The single-player map preview shows the selected map when returning from a multiplayer lobby.
- The match chat leaf stays visible over the open chat panel. Local defeat leaves the playlist playing.
- Multiplayer lobbies play sounds for room creation, arrivals, departures, and chat messages.
- Multiplayer match notices now appear in the shared lobby and match chat, including results, return votes, and reconnect attempts.
- Drag the handle to resize the match chat panel. The chat action toggle enables copying messages and recalling sent text with the arrow keys.
- Multiplayer match chat plays sounds for panel actions and new messages. New lines flash the taskbar when the game window is unfocused.
- The multiplayer lobby's Saved list shows the host's saves and seats players by their saved names. Once the required hands are taken and everyone is ready, Start resumes the match from the saved tick.
- Hosts can save multiplayer matches from the in-game menu. Manual saves and autosaves go to `SavesMP`, and the first periodic autosave is at tick 600.
- The save format is now v9. The Load list marks v8 saves as incompatible.
- The multiplayer notice log shows when a player loses their connection and when they reconnect.
- Dedicated servers wait for disconnected players to return. The room owner can drop a player after 15 seconds of waiting, and a match ends after 60 seconds with every remaining player disconnected.
- If a guest loses the connection during a multiplayer match, the game automatically tries to reconnect so the guest can resume playing. The match waits until the guest returns or is dropped.
- The Multiplayer server list shows compatible LAN rooms with their name, phase and connected player count. Select a room to join it.
- Games hosted through Create Server appear in the LAN list under the chosen name while in the lobby, loading or playing a match.
- Dedicated servers now announce their name, port, phase and player counts on the LAN every two seconds. Set `beacon=false` in `server.properties` to disable announcements.
- The dedicated server ships in its own ZIP alongside each game build. Double-click `KamReimagined-Server.exe` to host a lobby that players on the same build can join by IP address.
- A match can be played on the dedicated server: on Start every player loads the server's world, the server runs the match and checks every player's state against its own, and once all players have left the match the lobby opens again for the next one.
- On a dedicated server a player whose game stops reporting and holds the match back for 15 seconds is removed from it, so the others play on; the other players are shown who the match waits for meanwhile, and the server keeps its input delay in step with the players' connection.
- On a dedicated server the first player to join hosts the lobby and can promote another player to host; when the host leaves, the player who joined earliest of those left becomes host.
- The dedicated server takes its options (port, name, maximum players, log file, data and map folders) from the command line and from a `server.properties` file (created with the defaults on the first start), and Ctrl+C or SIGTERM stops it cleanly: connected players are told it stopped and it exits with code 0.
- The camera at match start (and after loading a save) no longer begins outside the map when the start position is near an edge or corner.
- In a multiplayer match the input delay follows the players' connection: it grows at once when the ping gets worse or the host speeds the game up, and shrinks back after the ping improves or the speed drops, so commands lag less on a good connection and the match stalls less on a bad one.

- In a multiplayer match the host can change the game speed with F5-F8 and the guests follow it; the lobby speed stays the default and guests cannot change it.

- In a multiplayer match the host can pause with P at any time and the pause stops the match for everyone; guests cannot pause and see the waiting window naming the host.

- In a multiplayer match the speed clock shows only while the game speed differs from the speed set in the lobby. F5 returns to the lobby speed, and pressing F6-F8 again at its own speed returns to the lobby speed too (x1 in single player, as before).
- A player whose connection is lost mid-match leaves without being defeated: his houses and units stay, without orders, the others play on and their message log shows "<name> has quit". Surrender is a command of the player's own hand, so every machine agrees when it defeats him. A guest who quits a multiplayer match through the menu surrenders first: the others see "<name> was defeated!" and then "<name> has quit".
- When the host leaves a match, every guest gets "The host has quit" and returns to the menu instead of freezing.
- Joining a server by an IPv4 address (the PC's LAN address or 127.0.0.1) works; before, it always failed with a connection error.
- The victory and defeat window dims the game view like the pause does, and the pause and that window share one look.
- A defeated player can no longer give orders: after choosing Continue, clicks still work but nothing happens in the game.
- When a player's connection stalls, the others see a "waiting for players" overlay with a Quit button that asks first; the host's Quit ends the match for everyone. Pause, waiting and victory never stack: only one overlay shows.
- The waiting overlay counts down 15 seconds, and on the host it names the players being waited for.
- Once the countdown ends, the host of a stalled match gets a Drop button on the waiting overlay, behind a confirmation: it removes the awaited players, who see "You were kicked by the host", and the match goes on. Their hands leave like a disconnected player's, without being defeated.
- In multiplayer, if the players' game states diverge, the match freezes with "Desync detected at tick N." instead of going on in different worlds.
- A desync also writes a diagnostic save of that moment into the Saves folder (`desync_<tick>_<time>.krsave`) and shows its path under the message, or says the save failed.
- Two PCs can play one match over the network by IP address: the guest joins the host's room, the lobby is shared, Start loads every player from the host's world snapshot, and the match runs in lockstep.
- Players can vote to save the match and return to the lobby, started from the in-game menu; it passes by majority of the connected players, and everyone stays in the same room with the hands they played.
- Guests can save a multiplayer match too, not only the host.
- A connection silent for 30 seconds counts as lost.
- The game speeds are x1, x3, x6 and x10 as in Remake.
- Players pick their lobby location from the markers on the map preview, coloured by who holds them; a random colour shows black until it is drawn.
- Text fields support selecting text.
- The application has its own icon.
- Clicking a description next to a list greys the list's selection, as the focus has left it.
- A loaded save no longer shows its notices twice.
- The server list shows an unknown LAN ping as such instead of a number.

## [0.3.0] - 2026-12-14

- Back to Multiplayer on the results of a lobby match returns to the same lobby: map, speed, slots, teams, colours and chosen locations stay, guests are not ready, and the next Start gets a new seed; Restart is hidden when the lobby had more than one human.
- In a match with more than one human, the message log gets a line when any player wins or is defeated; a defeated player gets the Continue/Results popup and after Continue watches the map without giving orders.
- The lobby's Setup panel shows the room's map and speed, not only the host's own clicks.
- A headless server runs a mission through the host and logs the state hash every 10 ticks.
- Every player has his slot colour in the match; unset colours are filled at Start without repeats, maps with fixed colours keep them.
- With "Host configures player" the host sets other players' location and team and guests cannot; picking a taken location swaps the two players; "Random locations in teams" shuffles locations within each team at Start. Both boxes keep their state; "Allow spectating" is disabled.
- Lobby fixes: server windows draw their backdrop at native size, a disabled free slot is grey, the map list header is as dark as the list and lights up under the pointer, the map box no longer draws the player count and size outside it, the speed bar no longer flashes Start, and with a slot list open other drop lists still open.
- The lobby's Start launches the match with the lobby's map, the host's chosen location (Random gives a free one) and colour; Restart keeps the slots with a new seed.
- The lobby has a chat (Arial font, recipient button, Up/Down history, colour tags shown while typing); unticking Spectators while one is present posts a system line.
- The lobby's Setup panel lists multiplayer maps by map type (sorted A–Z, sortable by column), shows the chosen map's revealed preview and description, and has the game-speed bar; the peacetime bars stay disabled at 0. A guest sees the map name instead of the list. Start is enabled once a map is chosen and the host is ready.
- In the lobby's Players panel the host can open or close a slot, use the "All" column, set his own location, team and colour, and toggle the three checkboxes; a colour another slot holds is greyed. Location lists show up to 16 rows and the map's location numbers.
- Drop lists highlight only the selected item, not the one under the pointer; the scroll-bar thumb no longer looks pressed; the slot list draws in grey with Remake's hover colours per column.
- Wrapped lines in description memos are indented.
- The lobby's Players panel shows 14 rows (flag, name, slot type, start location, team, colour, ready sign, ping), the column titles, the host star and the password lock; a host alone sees himself in row 0 and one open slot.
- The lobby's Room settings button opens the host's popup: description, password, "Remember this password", Reset all bans, Use last known password, Ask to press Ready (disabled until a network exists), OK and Cancel; Enter confirms and Esc cancels.
- Create Server (local or internet) opens the multiplayer lobby page as host: title bar, empty Players and Setup panels, and the Back, Room settings and Start buttons. Back returns to the server list with "You have disconnected"; Esc does nothing in the lobby.
- The server list's Create Server and Find Server buttons open their windows (name and port, address, port and room); Enter, Esc and F5 work as in Remake. Without a network, Create shows "not built yet" and Connect and Join show "Connection failed".
- The server list checks the player's name (empty, padded, reserved, over 16 characters, illegal characters) before hosting or joining, and remembers the name and the Create and Find fields between runs.
- The Multiplayer button opens the server list page; there is no network yet, so the list is empty. Its details panel lists a room's game and players, and a list cell cut short shows whole after the pointer rests on it.
- Trees, saplings, fields, vines and stones under grey fog show their last seen state.
- The camera stops at the explored area plus 8 tiles and is never moved or zoomed by exploring; zooming out at an edge grows the view toward the open side.
- The minimap keeps the map's proportions and shows the camera's area, with wood bands at the sides.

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
