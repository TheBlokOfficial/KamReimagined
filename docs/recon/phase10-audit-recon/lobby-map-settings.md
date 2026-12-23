# B-121: does the lobby keep the map's settings

Code read on branch `fix/phase10-host-tools`, 2026-12-23. Nothing was built or run.
Rule checked: `docs/design/editor.md:359-362` (the lobby opens with the map's values and overrides only what it shows).

Both map kinds give one `content::MapEntry` (`map_catalog.cpp:88-136` own, `:207-223` Remake) and one assembly
(`match_assembly.cpp:220-379`), so results hold for both unless said.

## Verdict per item

| Item | Single map page | Network lobby |
| --- | --- | --- |
| Team | works | does not: map teams replaced by "everyone enemies" (D1) |
| Colour | works | does not: random colour (D2), blocked colours overridable (G1, G2), computer colours offered (G3) |
| Start location | works (map's default human preselected) | opens "Random" (D3) |
| Human / computer | works | works |
| AI settings | works | works |
| Disabled places | none exist | works |
| Player name | none in the file or the match | works (from the join, not from the file) |

## Trace

- **Team.** File: alliances (`map_catalog.cpp:129-134`, `.dat` SET_ALLIANCE). Single page shows Allies/Enemies flags
  (`single_map_page.cpp:295-320`) and the match uses the map's alliances. Lobby rows start at team 0 (`lobby_room.cpp:332-336`);
  `LobbyMap` carries no teams (`lobby_maps.cpp:30-36`). Unless the map blocks teams, `match_assembly.cpp:166-181` appends
  Ally/Enemy for every human pair, team 0 = Enemy. Human-computer alliances stay. Blocked teams: "-" shown, map's kept.
- **Colour.** Single page: row 0 is the map's colour, nothing sent (`single_map_page.cpp:265,286-289`). Lobby: 0 = random;
  `lobby_room.cpp:671-689` draws a palette colour unless the map blocks colours; `lobby_maps.cpp:60-68` sends it.
- **Location.** Single page: `single_map_page.cpp:230-246`, reset on map change. Lobby: every row "Random" on SetMap
  (`lobby_room.cpp:523-525`), drawn at start (`:643-653`). `defaultHuman` is not used by the lobby.
- **Human / computer.** Lobby offers only `canBeHuman` places (`lobby_maps.cpp:19-28`), slots are only Open/Closed
  (`players_panel.cpp:202-209`); computer-only places always play (`match_assembly.cpp:65-70`). Single page: an untaken
  place with computer settings is played by the computer, a taken one by the player (`:337-342`).
- **AI settings.** Single page keeps all; lobby keeps those of computer-only places (`match_assembly.cpp:161-165`), Remake behaviour.
  The editor writes no settings yet, so a computer player made in the editor idles (designed: "later", `editor.md:359-360`).
  Imported maps keep theirs.
- **Disabled places** (not taken, Closed, Open). Own maps: `match_assembly.cpp:100-146`; Remake maps: `rules.enabledHands`
  (`:261-267`). Both leave nothing of the player but ownerless roads.
- **Name.** No per-player name in either format (`map_meta.hpp:15-21`). Network: `match_launcher.cpp:69-75,268-270`.
  A Restart of a hosted lobby match runs without names (`shell.cpp:1497-1500`).
- **Change one thing.** A location, team or colour change touches only that row (`lobby_room.cpp:429-465`); a location
  swap under "host configures players" moves the holder, as intended.
- **Switch map.** Single page: location and fog reset to the new map's; the colour row index survives (`single_map_page.cpp:280`),
  so it may name another colour, visibly. Lobby: location and fog reset; team survives unless the new map blocks teams;
  colour always survives (`lobby_room.cpp:523-530`). Team and colour surviving matches Remake (`KM_NetRoom.pas:1005-1021`).

## Bugs

Sizes are estimates of changed lines, without tests.

- **G1. A colour chosen earlier overrides a map that blocks colours.** `lobby_room.cpp:523-530` resets no colour and
  `:681` uses any non-zero one. Scenario: pick red on map A, switch to map B with BlockColorSelection, Start: red, not B's colour.
  Fix: in the SetMap loop `if (m_map && m_map->blockColors) slot.color = 0;` (about 2 lines).
- **G2. The blocked colour control looks usable.** `lobby_players.cpp:123-130` does not know `blockColors`
  (`lobby_session.cpp:177` passes only the team block): the dropdown opens, the room refuses (`lobby_room.cpp:459`),
  the choice jumps back. The preview marker stays black (`lobby_setup_panel.cpp:368-374`) although the match colour is
  known. Fix: a `colorsBlocked` flag in `LobbyPlayers`, test it in `colorDropEnabled`, use the map colour for the marker
  when blocked (about 10 lines).
- **G3. Colours of computer-only places are not excluded.** The single page filters them (`single_map_page.cpp:267-276`),
  as does Remake's lobby (`KM_GUIMenuLobby.pas:1828-1831`); ours offers all (`players_panel.cpp:482-488`) and draws from
  all (`lobby_room.cpp:672-679`). Scenario: coop map with a blue computer; a player picks or draws the same blue.
  Fix: allowed-colour set in `LobbyMap` and `LobbyPlayers` via `colorsAwayFrom`; the host side needs the palette to
  resolve Remake maps' colour indices (about 30-40 lines, host, game, menu).

## Decisions about how the game works (owner)

- **D1. What "-" means in the Team column.** Today: no team, so a map with teams 1+2 vs 3+4 starts as free for all
  when nobody touches the column. Remake does the same (`KM_Game.pas:963-964,996-1018`); our design note says the
  lobby opens with the map's teams.
  - (a) Keep the map's alliance when both rows are "-" (`match_assembly.cpp:173`, 2 lines). Nothing shows the teams,
    and free for all on such a map needs a different number per player.
  - (b) Show the map's team in the row when a location is taken, give a "Random" row its location's team at Start
    unless the player set one (`LobbyMap` teams, room, about 40-60 lines; needs a "set by hand" state, and teams of
    random rows are not visible before Start).
  - (c) Keep Remake's rule and correct `editor.md`.
  - Recommendation: (b), because it shows what it overrides; runner-up (a).
- **D2. Untouched colour.** Today random, shown as a "random" tile (intended, `lobby_setup_panel.cpp:368-369`), so the
  map's colours are never used by people unless blocked. Alternative: untouched = the map's colour (about 15 lines in
  `start()` and the panel; needs a rule for duplicates). Recommendation: keep random, correct `editor.md`.
- **D3. Untouched location.** "Random" in the lobby, the map's default human on the single page. A lobby has several
  people, so one default place helps only the host. Recommendation: keep, correct `editor.md`.

## Not covered

Saved-game lobby, campaign starts, the dedicated server's own catalogue scan, mission event files.
