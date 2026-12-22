# Map editor: navigation, town placement, locks, entity editing (r16397)

[O] Observable, [I] Internal. Paths are under Remake's `src/` (`data/` from its root): `PM` = `gui/pages_maped/`,
`IM` = `gui/KM_InterfaceMapEditor.pas`, `ME` = `maped/KM_MapEditor.pas`, `IG` = `gui/KM_InterfaceGame.pas`, `TH` /
`TU` = `PM`town/KM_GUIMapEdTownHouses / ...TownUnits.pas. A bare `:n` repeats the last file. Sprites are `rxGui`
unless said.

## 1. Navigation

[O] Names are the hints, Polish / English, from `data/text/text.pol.libx` and `text.eng.libx` by the ids in
`KM_TextIDs.inc` (repository root). The number after a name is the button sprite. Order is screen order. Main tabs are
41x36 (IM:305-309, :1257-1261), sub-tabs 30x26 (terrain 34x30) (IG:191-197).

### Edycja terenu / Terrain editing, 381 (PM`terrain/KM_GUIMapEdTerrain.pas`:18, :69, :259-265)
- Pędzle / Brushes, 383: paints terrain kinds with size and shape, blending masks and a "fix brushes" button.
- Zmieniaj wysokość terenu / Heights, 388: raises, flattens or sets vertex height with a shaped brush.
- Płytki / Tiles, 382: places single tiles by number, with rotation and a pipette.
- Dodaj nakładki dekoracyjne / Set tile overlays, 400: decorative overlays on tiles.
- Obiekty / Objects, 385: places and removes map objects (trees, rocks and the like).
- Kopiuj/wklej / Copy/paste, 384: selection copy, paste, flip, random map generator, coal smoothing
  (`...TerrainSelection.pas`:68-108).

### Planowanie osady / Village planning, 589 (PM`town/KM_GUIMapEdTown.pas`:16, :67-68, :227-232)
- Planowanie osady / Village planning, 391: houses, road, fields, erase (section 2).
- Jednostki / Units & Animals, 141 (player colour): citizens, warriors, animals (section 3).
- Ustawienia AI / AI settings, 62 `rxGuiMain`: army type, equipment rates, AI start point, classic AI parameters.
- Opcje obrony AI / AI defence options, 43: defence positions, recruit delay, troop formations.
- Ataki AI / AI attacks, 53: the list of scripted attacks, edited in a pop-up.
- The last three are enabled only for an AI player (:210-212).

### Skrypty wizualne / Visual scripts, 392: per player (PM`player/KM_GUIMapEdPlayer.pas`:17, :60-61, :200-206)
- Cele / Goals, 8 `rxGuiMain`: the player's victory and defeat conditions, edited in a pop-up.
- Kolory / Colors, 1159 `rxHouses`: flag colour by swatch or code, and text colour.
- (Od)blokuj budynki / Block/Enable houses, 38: house locks (section 4).
- Zablokuj handel / Block trade, 327: ware trade locks (section 5).
- Zablokuj jednostki / Block units, 141: unit locks (section 5).
- Odsłoń mgłę / Reveal fog, 393: places fog revealers and the player's starting screen centre.

### Skryptowanie globalne / Global scripting, 441 (PM`mission/KM_GUIMapEdMission.pas`:13, :52, :133-136)
- Tryb misji / Mission mode, 41: economy or fight map, mission parameters (author, descriptions, difficulty) and an
  AI preset (`...MissionMode.pas`:82-116).
- Rodzaj gracza / Player types, 656: which players are human or computer, and the default one.
- Sojusze / Alliances, 386: the alliance grid and a symmetry option.

### Menu / Menu, 389: a button list, no sub-tabs (PM`menu/KM_GUIMapEdMenu.pas`:72-92)
- Zmiana rozmiaru / Resize Map; Test mapy / Quick Play; Wczytaj mapę / Load Map; Zapisz mapę / Save Map;
  Ustawienia / Settings; Zamknij Edytor / Quit Editor. Each opens its own page in the column.

### Outside the tabs
- [O] 27 player squares under the minimap set the active player and close entity panels (IM:240-248, :651-663).
- [O] Beside the minimap (IM:251-284): Historia zmian na mapie / History, 677 (a floating list with jump, undo,
  redo); Cofnij `<` and Powtórz `>`; Zmień właściciela obiektu / Change owner, 662; Uniwersalna gumka / Universal
  eraser, 340.
- [O] Bottom left (IM:286-295): Dodatkowe menu / Extra's Menu, 494, toggles view layers (objects, houses, units,
  overlays, deposits, mining and attack radii, passability; PM`KM_GUIMapEdExtras.pas`:83-106); 496 shows a message,
  only when there is one.
- [O] Selecting opens a page in place of the tabs' one: house; unit or warrior group (section 6); defence position
  marker (group type, defender or attacker, order); fog revealer marker (IM:729-744, :1483-1506).

## 2. House page

Page origin (9,28) (TH:59). Buttons are 33x33.

| Control | Sprite | Position | Source |
|---|---|---|---|
| road, field, vineyard, erase | 335, 337, 336, 340 | x = 9, 46, 83, 157; y = 28 | TH:63-66 |
| 28 houses, build-menu icons and order | house GUI icon | 5 columns, pitch 37, from (9,83) | TH:90-94, IG:107-114 |
| wood, stone counters | 353, 352 | below the grid | TH:97-104 |

- [O] Field and vineyard buttons show the stage number: field 1-7, vineyard 1-4 (TH:71-72;
  `res/KM_ResMapElements.pas`:85,96). The first click only selects the tool; then left click +1, right click -1,
  wheel too, wrapping (TH:147-183).
- [O] Materials are shown for the selected house; road stone 1, vineyard wood 1, otherwise `-` (:228-254).
- [O] Map, left: road, field, vineyard paint while dragged (ME:707-708, :774-780). Clicking an existing field or
  vineyard re-stages it (:479-496). Road replaces a field (:724-728).
- [O] A house is placed on button release, then the tool **switches to road** unless Shift is held (:998-1010).
- [O] Erase (click or drag) removes houses, roads, overlays and fields (:734-765). Right click on the map drops the
  tool (IM:772-808).
- [O] Cursor: a house shows only build-area marks (cyan outlines, icons, red X), no house picture; road, fields and
  erase show a cyan tile or red X (`render/KM_RenderPool.pas`:1461-1476, :1680-1694; ME:1188-1195).
- [O] A placed house is complete, undamaged, repair off, delivery mode "delivery", empty
  (`houses/KM_HouseCollection.pas`:136-137; `houses/KM_Houses.pas`:526-545, :562-566).

## 3. Unit page

Page origin (9,28) (TU:55). Grids: 5 columns, pitch 37, buttons 33x33.

| Widget | Type | Sprite | Position | Caption | Range / default | Source |
|---|---|---|---|---|---|---|
| 14 citizens (school order) | flat button | 141 + unit id | from (9,30) | hint: name | - | TU:61-69; IG:132-135; `res/KM_ResUnits.pas`:388 |
| remove units | flat button | 340 | (157,104) | hint | - | TU:71-74 |
| 14 warriors | flat button | 61-70, 79-82 | from (9,146) | hint: name | - | TU:78-83; IG:170-178 |
| unit count | number field -/+ | - | (9,278), label y=258 | formation count | 0-200 / 1 | TU:88-99; `maped/KM_MapEdTypes.pas`:86 |
| columns | number field -/+ | - | (105,278) | columns | 1-25 / 1 | TU:101-112 |
| 8 animals | flat button | 71-78 | from (9,310) | hint: name | - | TU:116-121; IG:180-186 |
| fish amount | number field -/+ | - | (9,410), label y=390 | fish count | 1-255 / 10 | TU:126-137; `res/KM_ResUnits.pas`:198 |

- [O] Animals: wolf, fish, watersnake, seastar, crab, waterflower, waterleaf, duck (IG:180-182).
- [O] Count and columns are enabled for a warrior tool, fish amount for fish (TU:183-185). Count 0 uses the player's
  AI formation (ME:817-820). Citizen and warrior icons take the player's colour (TU:231-241).
- [O] Direction starts south (`gui/KM_Cursor.pas`:83). With a warrior tool right click turns it one of 8 steps,
  Ctrl backwards, Shift by 4 (ME:1080-1086; IM:797); it shows only in the ghost group. Citizens always face south;
  with their tool, animals or remove, right click drops the tool (`render/KM_RenderPool.pas`:1842-1853).
- [O] Cursor: a ghost unit or group, red X where it cannot stand; remove highlights its target (:1834-1857).
- [O] Placing also works by dragging (ME:781, :825-873). Animals belong to no player (:867).
- [O] Condition (hunger) maximum 2700 (`common/KM_Defaults.pas`:371). Default of a placed citizen 1620 (0.6), of a
  group 1350 (half) (`units/KM_Units.pas`:1262-1266, :2708; `units/KM_UnitGroup.pas`:312, :2349).
- [I] Only a non-default condition is written to the mission file (`mission/KM_MissionScript_Standard.pas`:1161-1172).

## 4. House locks

- [O] The 28-house grid; each button has a 16x16 mark at offset (15,15), `rxGuiMain`: **32 red cross = blocked, 33
  green tick = granted, none = default** (PM`player/KM_GUIMapEdPlayerBlockHouse.pas`:47-52, :94-98).
- [O] Left click: default -> blocked -> granted -> default. Right click: the reverse (:69-76).
- [O] In a match: default = buildable once the prerequisite house is built; blocked = never; granted = buildable from
  the start (only the prerequisite is skipped, no house appears) (`hands/KM_HandLocks.pas`:69-95;
  `hands/KM_HandTypes.pas`:18-19). The store is unlocked from the start (`KM_HandLocks.pas`:61-62).

## 5. Unit and trade locks

- [O] Three groups on one page: 14 citizens (from y=30); "in barracks" 9 (militia, axe, sword, bowman, crossbow,
  lance carrier, pikeman, scout, knight; y=166); "in town hall" 5 (rebel, rogue, vagabond, barbarian, warrior; y=265)
  (PM`player/KM_GUIMapEdPlayerBlockUnit.pas`:53-87; IG:132-142).
- [O] Two states, none and red cross 32; either button toggles. A third mark (24) is unreachable (:99, :143-148).
- [O] A lock stops training in barracks, town hall and school (there the button is disabled)
  (`houses/KM_HouseBarracks.pas`:336; `houses/KM_HouseTownHall.pas`:117; `gui/pages_game/KM_GUIGameHouse.pas`:1427).
- [I] One flag per unit type; the town hall argument is ignored (`KM_HandLocks.pas`:138-147). The page's groups share
  no type, so this shows only for scripted "militia in town hall" (`KM_MissionScript_Standard.pas`:573-577).
- [O] Trade: 28 storehouse wares, 5 columns; allowed (no mark, default) or blocked (cross 32), a click toggles
  (PM`player/KM_GUIMapEdPlayerBlockTrade.pas`:44-84; IG:123-130; `KM_HandLocks.pas`:58-59). It limits the marketplace
  (`houses/KM_HouseMarket.pas`:320).

## 6. Editing placed entities

- [O] Left click with no tool selects a house, unit, animal or (via any warrior) group; map markers win
  (IM:1146-1157, :1554-1570; `hands/KM_HandSpectator.pas`:287-292). Selecting **makes the owner the active player**,
  except for animals (IM:1483-1506). Esc closes the panel (PM`KM_GUIMapEdHouse.pas`:657-664).
- [O] Move: drag (over 15 px) or right click with it selected (IM:1205-1224, :1584-1626). A house moves only where it
  can be placed (`houses/KM_Houses.pas`:800-821).
- [O] Delete: the erase tools of the two town pages or the universal eraser (ME:536-563, :835-844). No Delete-key
  handling was found in IM.

### House panel (`H` = PM`KM_GUIMapEdHouse.pas`)

| Control | Behaviour | Source |
|---|---|---|
| health `-` bar `+` | left 1, right 10, Shift+left 100, Shift+right 1000; repeats when held | H:152-158, :521-531; `utils/KM_UtilsExt.pas`:73-83 |
| delivery (38 closed, 37 delivery, 664 take out) | left: delivery, closed, take out; right: reverse; instant; disabled if no wares accepted | H:667-677; `KM_Houses.pas`:14-16, :935-958 |
| repair (39 on, 40 off) | toggle | H:459-463, :681-685 |
| worker icon | toggles "closed for worker" (red triangle 49); not on barracks | H:142-148, :374-384, :417-424 |
| input, output ware rows `-` `+` | stock by 1/10/100/1000; 5 per ware, workshop outputs 5 in total | H:162-174, :567-612; `KM_Defaults.pas`:299-300 |
| storehouse | pick one of 28 wares; `-` `+` step x1, `<` `>` step x100 | H:184-205, :770-791 |
| barracks | 11 weapons and a recruit count (to 65535), same four buttons | H:233-268, :729-767 |
| town hall | one gold row to 65535, raises the gold limit with it | H:282-287, :534-557 |
| flag point (barracks, town hall, woodcutter) | button arms a tool: left click sets, right cancels; or Shift+right click with the house selected | H:626-644; ME:1049-1050; IM:1578-1590 |

- [O] No production orders and no "reset to default" for houses (the rows change stock only, H:560-613).
- [I] The mission file keeps damage, repair, closed for worker, recruits, flag point, stock and non-default delivery;
  no town hall gold limit (`KM_MissionScript_Standard.pas`:1096-1127).

### Unit and group panel (`U` = PM`KM_GUIMapEdUnit.pas`)

- [O] Citizen: name, picture, condition bar `value/2700`, `-`, "Default", `+`, description. Steps 1/10/100/1000.
  "Default" is disabled while at default; `-`/`+` leave default (U:78-94, :171-190, :234-295).
- [O] Animal: name only; fish also has the amount field (U:159-183).
- [O] Group: the same condition controls (all members) plus, buttons 56x40 (U:102-147):
  - rotate (23 counter-clockwise, 24 clockwise): left 45, right 90, Shift 180 degrees (:348-362);
  - columns (33 fewer, 32 more) around a formation picture with the count: step 1, right click 5 (:339-346);
  - `-`, food (29), `+`: count 1-200, steps 1/10/100/1000, Ctrl also sets ceil(sqrt(1.5n)) columns (:414-432);
    food toggles full and default (:260-271);
  - order list none / walk / attack position, X, Y, direction 0-7; all off for none, direction off for attack
    (:130-147, :371-394).
- [O] Shift+right click sets the order: attack position on an enemy unit or house, else walk if reachable, else none;
  direction = the group's (IM:1598-1622).
- Not verified: what removing a group's only visible warrior does; whether health 0 destroys a house in the editor.
