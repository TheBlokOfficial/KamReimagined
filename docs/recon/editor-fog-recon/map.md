# Editor slices C6 (fog reveal markers) and C7 (the map's fog setting)

Mapped against `main` at `2dd339db`. `ed/` is `src/game/src/editor/`. Paths of the reference are under
`D:\Projekty\kam_remake_ref\src` (read only).

| | C6 | C7 |
|---|---|---|
| Size read/write | 900/250 | 1400/350 |
| Map format | no change | two optional keys in `.krmap` |
| Save, network protocol | no change | no change (`kProtocolVersion` stays 20) |
| Parallel | with C2, C5, C7 | with C2, C6; after C5 |

---

## C6: fog reveal markers

### Goal

On the player's settings sub-tab, beside the start marker, a reveal marker the author places for the active player.
Each uncovers a disc for that player from the start of a match. Start and reveal markers are drawn for the chosen
player only. Left click places, right click with the tool removes the marker under the pointer.

### What Remake offers (Observable)

- Player view page: a toggle button with GUI sprite 394, a track bar 1..64 (default 8) beside it, a "reveal all"
  checkbox, then the start ("center screen") button, sprite 391
  (`gui/pages_maped/player/KM_GUIMapEdPlayerView.pas:46-60`).
- A left click adds a marker with the bar's radius (`maped/KM_MapEditor.pas:1042`).
- Cursor and placed markers: sprite 394 in the flag colour with a circle of the radius on the ground
  (`render/KM_RenderPool.pas:1486-1491`, `maped/KM_MapEditor.pas:1114-1132`). Shown for all hands while the player
  view is open (`gui/KM_InterfaceMapEditor.pas:630-631`); ours shows the chosen player only (owner).
- Selecting a placed marker opens a page with radius bar, delete and close; dragging moves it
  (`gui/pages_maped/KM_GUIMapEdMarkerReveal.pas:58-95`, `gui/KM_InterfaceMapEditor.pas:1634-1635`). Not taken: the
  owner chose right-click removal, so moving is remove and place.
- File: `!CLEAR_UP x y r`, `x = 255` for the whole map (`mission/KM_MissionScript_Standard.pas:337-358, 956-961`).

### Sprite

394 of GUI.rxx. The whole GUI archive is already a world sprite archive; the start marker takes 391 from it
(`ed/players_page.cpp:262-272`), so nothing new is imported. That index 394 is present in our build's archive is
inferred from Remake's use of it, not checked in the data.

### What format and sim already do (verified)

- `content::MissionClearUp {hand, all, at, radius}` (`src/content/include/kr/content/original_map.hpp:112-121`): the
  disc is around vertex `(at.x+1, at.y+1)`. So `at` is simply the clicked tile.
- Imported from Remake missions (`src/content/src/mission_terrain.cpp:741-754`); written and read as `clearUps` in
  `.krmap` (`src/content/src/kr_map_json.cpp:316-324, 845-859, 1382-1393`), radius 0..2*`kMaxEdge`.
- Document, history, player removal and renumbering already carry them (`src/mapdoc/include/kr/mapdoc/stroke.hpp:123`,
  `src/mapdoc/src/document.cpp:326, 354`, `src/mapdoc/src/players.cpp:41, 60, 264`). A lobby start drops those of
  disabled locations (`src/content/src/match_assembly.cpp:124`). The lobby preview honours them
  (`src/content/src/map_preview.cpp:163-168`).

### What the start of a match does with them

`content::buildWorld` calls `startFog(fog)`, then `exploreFog` / `exploreFogAll` per entry
(`src/content/src/world_assembly.cpp:533-549`). `FogState::explore` sets only `explored` bits, for the hand **and every
hand that receives its reveals (allies)**; a tile counts when any corner is within the radius
(`src/sim/src/fog.cpp:223-270`).

- **Classic:** `isVisible == isExplored` (`fog.cpp:139-142`), so the area is permanently and live visible, as Remake's.
- **Dynamic:** explored, not visible (no viewers) until a unit or house looks: the wanted behaviour, no sim change.
  Terrain and objects show dimmed. Enemy houses there are recorded in `seenHouses` only from real visibility
  (ADR-0029 amendment), so by inference from the ADR they are not drawn until sighted; the render path was not read.
- AI hands know everything anyway (`world_assembly.cpp:534-540`).

### Widgets (Players: settings, body y; x from the page's left)

The page may use 337 px of body (`editor-panel.md`, "Foot"); it now ends at 278.

| Widget | Type, style | x, y, w x h | Notes |
|---|---|---|---|
| "Ustaw start" (existing) | game button, unchanged | 0, 212, 180x30 | picking a start ends a reveal pick and vice versa |
| Reveal toggle (new) | `addFlatButton` with GUI 394; `down` while active | 0, 246, 33x33 | hint "Odsłonięty obszar" / "Revealed area" |
| Radius (new) | `addTrackBar`, caption "Promień: N" (Grey or bar default), 63 steps for 1..64, default 8 | 37, 246, 143x40 | enabled always; the value is what the next click places |
| "Cała mapa" (new, see question 1) | checkbox | 0, 288, 180x20 | checked = an entry with `all` for this player |
| "Usuń gracza" (existing, moves) | game button | 0, 312 (was 248), 180x30 | `m_body` height follows (`ed/players_page.cpp:107`) |

Ends 342 with these numbers, 5 px over: the implementer tightens the two new rows (reveal row at 244, checkbox at 284,
remove at 306 ends 336). Without the checkbox remove sits at 290 and ends 320. Add the rows to
`editor-panel.md` "Players: settings" and to `tests/game/editor_layout_kam_remake_test.cpp`.

### Signatures to add

```cpp
// stroke.hpp, class Stroke (beside setPlayer, :229); body in mapdoc/src/players.cpp
inline constexpr std::int32_t kMaxRevealRadius = 64, kDefaultRevealRadius = 8;
// Puts a disc of `player` at `tile`, replacing that player's disc there. False for a bad player, tile or radius.
bool setReveal(std::uint8_t player, sim::TilePos tile, std::int32_t radius);
// Removes the player's disc(s) centred on `tile`; false when there is none.
bool removeReveal(std::uint8_t player, sim::TilePos tile);
bool setRevealAll(std::uint8_t player, bool all);   // only with the checkbox

// ed/players_page.hpp
class RevealTool final : public MapTool;   // usesRightButton() true; takesWheel() true
void addMarks(...);                        // addStartMarks, renamed: start of session.player + their 394s
void drawRevealAreas(const EditorSession&, render::TerrainRenderer&, const render::TerrainCamera&,
                     render::Viewport) const;
```

`setReveal` must not call `recordEntities()` when nothing changes (as `setPlayer`, `players.cpp:299-302`).

### Call sites

- `ed/players_page.cpp:66-81` StartTool as the pattern; `:135-138` widgets; `:154-200` handle (sub-tab change and
  player removal must clear the pick, as `m_picking`); `:203-251` refresh; `:253-257` escape; `:259-293` marks.
  Today `:282-288` draws every player's start: draw only `session.player`'s.
- `ed/players_page.hpp:55` `tool()` returns the start tool, the reveal tool or null.
- `ed/side_column.hpp:69-81`: call the areas from `drawOnGround` (it already gets the session, camera and view, so
  `editor_screen.cpp` stays untouched) and the renamed marks from `addMapSprites`; `showsStarts()` (`:90-92`) gates
  both. The minimap circles (`ed/minimap_view.cpp:18-34, 67-73`) stay for all players: they are not the house sprites.
- Wheel: `editor_screen.cpp:477` already withholds zoom for `takesWheel()`; read the wheel in `PlayersPage::handle`
  the way `ed/terrain_page.cpp:800-815` does (Ctrl+wheel steps the radius; over the map only).
- Circle: no circle primitive is used in the editor. Outline the border tiles of the explored disc with
  `terrain.drawTileOutlines(camera, view, tiles, rgba)` (used at `src/game/src/build_cursor.cpp:93`), tiles chosen by
  the rule of `fog.cpp:248-262` (any corner within the radius of vertex `at+1`).
- Texts: `src/data/include/kr/data/own_texts.hpp` and the own-texts JSON; take offsets from `kOwnTextBase + 320`
  (highest editor offset seen is 318).

### Steps

1. `setReveal`, `removeReveal` (and `setRevealAll`) with the mapdoc test.
2. `RevealTool`: press Left places one disc at the tile (no placing on drag); press or drag Right removes under the
   pointer. The marker under the pointer is the one whose `at` is that tile. `cursorSprites` draws 394 on the tile.
3. Page widgets, mutual exclusion with the start pick, Esc, wheel.
4. Marks and area outlines for the active player only.
5. Update `editor-panel.md` rows.

### Critical tests

- `tests/mapdoc/`: place, replace, remove; undo to start and redo to end give equal file bytes.
- A scenario (`tests/data/scenarios/`, scenarios take clear-ups, `src/content/src/scenario_build.cpp:467`): in a
  dynamic-fog scenario a cleared tile is explored and not visible; check first whether one exists.

### Done when

A marker placed in the editor, Try: the area is dimmed but uncovered in the test match; right click removes; switching
the player shows only their house and suns; undo works; save and reopen keeps them; Remake maps show their
`CLEAR_UP` discs.

### Note for C5 (running now)

`resize.cpp` must shift `clearUps[].at` with the terrain and drop discs whose `at` leaves the map, else
`validateMap` rejects the document (`kr_map_json.cpp:1392`, `onVertex`). Entries with `all` have no place.

---

## C7: the map's fog setting

### Goal

The map says whether dynamic fog is on or off by default and whether that is locked. Single-player setup and lobby open
with it; locked shows it disabled. The test match uses it. A map without the setting behaves as today.

### Where it lives

```cpp
// map_meta.hpp
struct MapFog { bool dynamic = true; bool locked = false; friend bool operator==(...) = default; };
struct MapMeta { ... std::optional<MapFog> fog; };   // empty: the map says nothing
```

`.krmap`, inside `flags`: `"dynamicFog": bool`, `"lockFog": bool`, both written together and only when `fog` is set;
`lockFog` without `dynamicFog` is an error. `kKrMapFormatVersion` stays 1: `map-format.md:184-191` lets version 1
change until maps are released. Files of maps without the setting are byte-identical. An older build refuses a map that
has the keys (`UnknownKey`), which is acceptable because joining needs the same build.

- Write: `src/content/src/kr_map_json.cpp:118-126`. Read: `:557-568` (`reader.object` key list, `flags.find(..)`
  optional, unlike the other booleans).
- **Lists without loading the map:** `readKrMapSummary` runs the same `readTexts` (`kr_map_json.cpp:1428-1434`), so
  `KrMapSummary::meta.fog` comes free. Add `std::optional<MapFog> fog` to `content::MapTextInfo`
  (`src/content/include/kr/content/map_catalog.hpp:15-26`) and set it in `readOwnEntry`
  (`src/content/src/map_catalog.cpp:108-117`). Remake maps leave it empty.
- `mapContentHash` covers the `.krmap` (`map_catalog.cpp:149-151`), so equal hashes mean an equal setting.
- Editing: `mapdoc::Entities` gets `fog` (`stroke.hpp:127-128`; capture and restore `src/mapdoc/src/document.cpp:331,
  359`), and `bool Stroke::setMapFog(content::MapFog)` records the entities only on change. `newMap`
  (`src/mapdoc/src/new_map.cpp:16`) sets `{true, false}`; opened maps keep what they have, so re-saving an old map
  changes nothing until the author touches a box.

### Behaviour per path

| Path | Today (verified) | With the setting |
|---|---|---|
| Single map page | reset to on when another map is chosen (`src/menu/src/single_map_page.cpp:331-339`) | value = `fog ? fog->dynamic : true`; checkbox `enabled = !(fog && fog->locked)`, set on every selection change; keep `m_fogDynamic` equal. Read by `menu.cpp:260` |
| Lobby room | `fog = true` at creation; host's choice survives map changes (`src/host/src/lobby_room.cpp:75, 523-546`) | see below |
| Host changes map | fog untouched | the new map's value, else the owner's own last choice |
| Dedicated server | looks maps up through `host::lobbyMap` (`src/server/src/lobby_server.cpp:170-178`) | enforced with no server change |
| Guest with the same map | shows `state.fog`, control disabled (`lobby_setup_panel.cpp:169-171`) | same; the hash makes the lock equal |
| Resumed save | the save's fog replaces the room's (`lobby_room.cpp:130-141`) | unchanged; the map's lock does not apply to a save |
| Restart of a match | replays the request (`src/game/src/match_launcher.cpp:538-542`) | unchanged |
| Command line, campaign | own defaults (`shell.cpp:103`) | unchanged, lock not enforced |
| Test match | `match.dynamicFog = true` (`src/game/src/editor_screen.cpp:463`) | `document.meta.fog ? document.meta.fog->dynamic : true` |

**The brief says the test match is always off today; the code says on** (`editor_screen.cpp:463`, passed unchanged
through `screen_flow.cpp:76-80`, `resolveStart` and `match_assembly.cpp:356`). Not run; if the owner saw it off, the
implementer should reproduce that before closing the slice.

Lobby room:

- `host::LobbyMap` (`src/host/include/kr/host/lobby_room.hpp:20-26`) gets `std::optional<content::MapFog> fog`, filled
  in `lobbyMap` (`src/host/src/lobby_maps.cpp:30-35`).
- New member `bool m_ownerFog = true`, set in `SetOptions` only when the request's fog differs from `m_state.fog`.
- `SetOptions` (`lobby_room.cpp:537-549`): refuse a request whose fog differs while `m_map->fog->locked`. The client
  sends speed and fog in one word with the shown value, so speed changes still pass.
- `SetMap` (`:523-534`): `m_state.fog = m_map && m_map->fog ? m_map->fog->dynamic : m_ownerFog`. This runs after the
  leave-save-mode block (`:506-521`), which keeps restoring `m_mapFog` for the empty-map case.
- Panel: in `LobbySetupPanel::refreshOptions` (`src/menu/src/lobby_setup_panel.cpp:156-172`) `fog.enabled` also
  requires that `selectedMap()` has no lock (no `LobbyPlayers` field needed). Make sure it runs after `chooseMap`
  (`:228`). The non-external lobby path (`lobby_page.cpp:388-398`) has no room, so on `MapChanged` set
  `m_setup.dynamicFog` from the map there.

No new message or field: `LobbyState.fog`, `SetOptions` bit 1 and `MatchStart.fog` exist
(`src/net/include/kr/net/message.hpp:107, 137, 205`). Saves keep the world's fog mode as now.

### The editor page: "Ustawienia mapy" / "Map settings"

A view of the Options (Menu) tab, as the name entry is (`ed/menu_page.hpp:20-83`, `menu_page.cpp:25-108`). C5 adds its
resize page to the same tab now: start C7 from C5's merged `menu_page` and follow its way of switching views.
Suggested files: new `ed/map_settings_page.{hpp,cpp}` held by `EditorMenuPage` (register in the game CMake list).

| Widget | Type, style | Place | Notes |
|---|---|---|---|
| Button "Ustawienia mapy" on the menu | game button, `kMenuPageWidth` x `kMenuButtonHeight` | between "Test mapy" and "Ustawienia" (`menu_page.cpp:15-21, 37-40`) | C5 adds a button too: take the next step of the column |
| Title "Ustawienia mapy" | `addTitle` | the name entry's place (`menu_page.cpp:30`) | |
| Checkbox "Dynamiczna mgła" (`kTextDynamicFog`) | checkbox, as the Players page's | body 0, 0, 180x20 | shows `fog->dynamic`, checked when unset |
| Checkbox "Zablokowana w lobby" / "Locked in the lobby" | checkbox, `wrap` | body 0, 22, 180x20 (40 if it wraps) | |
| "Wróć" | game button (`kMenuGoBackText`) | body 0, 60, 180x30 | Esc and the tab also go back (`home()`) |

A change calls `editStep(session, ...)` with `setMapFog` (`ed/edit_step.hpp`); the checkboxes are refreshed from the
document each frame, so undo shows. `EditorMenuPage::handle` (`menu_page.cpp:53-61`) has the session.

### Steps

1. `MapFog`, JSON read and write, summary, `MapTextInfo`; tests.
2. `Entities`, `setMapFog`, `newMap`.
3. Room, `LobbyMap`, lobby panel, single map page.
4. Editor view, test match; `map-format.md` and `editor.md` updated.

### Critical tests

- `tests/content/kr_map_test.cpp`: round trip with the setting, without it (no keys written), and the summary.
- `tests/host/lobby_room_test.cpp`: map default applied; locked refuses a fog change but takes a speed change; a map
  without the setting returns the owner's choice.
- `tests/mapdoc/`: undo and redo of `setMapFog` give equal bytes.

The change is to the map format, so the slice runs the full quick suite (contract, "Checks").

### Done when

Off+locked in the editor: Try is classic; single map page and lobby show unchecked and disabled; a Remake map chosen
next behaves as before; dedicated server refuses the change; save and reopen keeps it.

---

## Parallel work

| Pair | Shared files | Verdict |
|---|---|---|
| C6 and C7 | `stroke.hpp` (different classes and lines), own texts | parallel; C6 texts from 320, C7 from 330 |
| C6 and C2 | own texts only | parallel |
| C6 and C5 | own texts, possibly `stroke.hpp` | parallel; see the C5 note above |
| C7 and C2 | own texts only | parallel |
| C7 and C5 | `ed/menu_page.*`, `stroke.hpp`, `document.cpp`, maybe `editor_screen.cpp` | C7 after C5 |

## Questions for the owner

1. Remake also has "reveal the whole map" per player, and imported maps carry it. Offer the checkbox? Recommended: yes,
   otherwise an imported reveal-all cannot be seen or removed.
2. The test match of a map without the setting keeps dynamic fog on, as the code does today. Recommended: keep.
3. Under dynamic fog a revealed area shows terrain but no enemy houses until someone has really seen them.
   Recommended: keep ("explored, not watched").
