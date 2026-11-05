# Build menu and build cursor modes (Remake r16397)

Sources: `KM_GUIGameBuild.pas` (G), `KM_InterfaceGamePlay.pas` (IGP), `KM_InterfaceGame.pas` (IG), `KM_Hand.pas`, `KM_RenderPool.pas`, `KM_GameInputProcess.pas`, `KM_TextIDs.inc`, all under `D:\Projekty\kam_remake_ref\src\...`.
Changelog: top section after r16397 (`Changelog.txt:17-21`) has 3 entries, none touches the build menu or build cursors. No finding below is touched by a later entry.
Cross-refs: side panel/tabs `gui-gameplay-layout.md`, widgets/cursors `gui-widgets.md`, texts `gui-texts.md`. In-world plan markers: other slice.

## 1. Build tab layout (Observable)

Panel `Panel_Build` at (TB_PAD, 44), size TB_WIDTH x 332 (G:55). All child coords are relative to it.

| Element | x, y | w x h | Sprite (GUI.rxx) | Ref |
|---|---|---|---|---|
| Title label (centered, fntOutline) | 0, 10 | TB_WIDTH | text of selected mode | G:56 |
| Selected image (centered) | 0, 40 | 32x32 | 335 initially, then mode/house icon | G:57 |
| Wood icon | 67, 40 | 32x32 | 353 | G:59 |
| Stone icon | 122, 40 | 32x32 | 352 | G:61 |
| Wood number (fntOutline, left) | 97, 50 | 20x20 | - | G:63 |
| Stone number | 152, 50 | 20x20 | - | G:64 |
| Road button | 0, 80 | 33x33 | 335 | G:66 |
| Field button | 37, 80 | 33x33 | 337 | G:67 |
| Wine button | 74, 80 | 33x33 | 336 | G:68 |
| Erase button | 148, 80 | 33x33 | 340 | G:69 |
| House grid | x = ((i-1) mod 5)*37, y = 120 + ((i-1) div 5)*37 | 33x33 | house `GUIIcon` | G:78 |

All buttons are flat buttons with a pressed state (`Down`); gap 111..147 between wine and erase is empty. Grid: 5 columns x 6 rows, 28 entries, last row has 3 (G:78; IG:107).

**House order** (row-major, IG:108-114): Row1 School, Inn, Quarry, Woodcutters, Sawmill; Row2 Farm, Mill, Bakery, Swine farm, Butchers; Row3 Vineyard, Gold mine, Coal mine, Metallurgists, Weapon workshop; Row4 Tannery, Armor workshop, Stables, Iron mine, Iron smithy; Row5 Weapon smithy, Armor smithy, Barracks, Store, Watch tower; Row6 Fishermans, Market, Town hall.
The `GUIIcon` sprite ids come from the house resource data (not in this file; not verified here).

**Cost line / label** (G:117-126). Wood and stone numbers show the value or `-` for 0. Label shows the mode/house name.

| Selection | Label text id | Wood | Stone |
|---|---|---|---|
| Erase | TX_BUILD_DEMOLISH 127 | - | - |
| Road | TX_BUILD_ROAD 129 | - | 1 |
| Field | TX_BUILD_FIELD 131 | - | - |
| Wine | TX_BUILD_WINE 133 | 1 | - |
| House | house name | `WoodCost` | `StoneCost` |

**Hints** (Observable). Road/field/wine/erase hints are TX_BUILD_ROAD_HINT 130, FIELD_HINT 132, WINE_HINT 134, CANCEL_HINT 128 plus the hotkey (G:194-197). Erase hint text: "Remove buildings/plans|Hold Shift and Ctrl to delete buildings without confirmation" (TextIDs.inc:143). Available house hint: house name + TX_BUILD_HOUSE_POSTFIX 313 "Hold Shift to place several houses" (G:212; TextIDs.inc:1628). Tab title TX_MENU_TAB_BUILD 107 (IGP:627).

**Locked house** (G:201-219, Observable). `UpdateState` runs while the tab is visible (IGP:4287). If `Locks.HouseCanBuild` is false: icon sprite 41 (the blocked-house tile), click handler removed (button does nothing), hint TX_HOUSE_NOT_AVAILABLE 156 "Building not available at this time". Re-enabled the same way when the lock lifts. Wood/stone availability is never checked (a house with no materials is still selectable).

**Hotkeys** (Observable; IGP:3530-3557, 3407-3409): rebindable; Remake defaults Q road, W field, E wine, R erase (`Changelog.txt:1023`, older entry; defaults not re-verified in code). Pressing one opens the Build tab if hidden, then selects the mode. Build-tab key `kfMenuBuild` (TX_KEY_FUNC_MENU_BUILD 849). No per-house hotkeys in game (only in Map Editor). All ignored when the Build main button is disabled (tactic maps, lost MP game, cinematic; IGP:2450, 3528).

## 2. Cursor modes

Mode state is a global cursor mode (cmNone/cmRoad/cmField/cmWine/cmHouses/cmErase) with a house type in Tag1 (G:119-120). **Internal.**

**Enter / leave** (G:115-188; IGP:625-628, 3338-3360, 4053):

| Event | Result | Tag |
|---|---|---|
| Open Build tab (main button or `kfMenuBuild`) | tab shown, **road mode auto-selected** (G:174) | Observable |
| Click mode/house button | all buttons released, clicked one pressed, mode set; clicking the pressed button again keeps it | Observable |
| Esc (`kfCloseMenu`) | closes the topmost open element in order join-menu, message, options, chat, allies, message log, then Back button; with Build open the Back button is visible so Esc leaves the tab (IGP:3338-3360) | Observable |
| Right click (mouse down in game area) | `if Build.Visible then SwitchPage(Back)`: leaves the Build tab, mode becomes none (G:178-183 `Hide` sets cmNone). Right click also does normal troop commands afterwards (IGP:4053) | Observable |
| Back button | same as Esc, tab hidden, cursor mode none | Observable |
| Demolish from house panel | goes to Build tab (IGP:1569-1574); "repeat" variant re-enters erase mode | Observable |
| Build mode requested while tab hidden by hotkey | tab opened first (IGP:3532) | Observable |
| Replay/spectate | modes other than none are ignored (IGP:3943); building allowed only as "test build" by ignoring commands (`CmdBuild` exits, GIP:1229) | Observable |

**Left button per mode** (all need a tile with fog-of-war revelation > 0; unexplored tile: `sfxCantPlace` for erase/road/field/wine/house and nothing else; IGP:3947-3951, 3650):

| Mode | Mouse down | Drag (button held, tile changes) | Mouse up | Tag |
|---|---|---|---|---|
| Road / Field / Wine | If tile can take a plan: send toggle (add) and remember tile, drag mode "plan". Else if tile holds our plan of that same type: send toggle (remove), drag mode "erase". Else drag mode stays "plan" so a later tile can start painting (IGP:3604-3620) | Per new tile: in "plan" mode add where `CanAddFakeFieldPlan`; in "erase" mode remove tiles holding the same type (IGP:3710-3723). One command per tile; the last-tile check prevents repeats | Resets last tile; mode stays (IGP:3999-4001, 4129) | Observable |
| House | n/a | n/a | If `CanAddHousePlan(P, type)` send house plan at the cursor tile. Mode: without Shift the Build menu is re-shown, which re-selects **road mode** (G:174); with Shift the house stays selected and can be placed repeatedly; also stays when placing the first storehouse. Else `sfxCantPlace` (IGP:4003-4013) | Observable |
| Erase | (see section 3) | Erase drags remove house plans and field plans tile by tile; houses are not erased by drag (IGP:3798-3811) | click action on mouse up only if no drag removed anything (`fLastDragPoint` is zero; IGP:4015) | Observable |

Roads and fields **can be painted by dragging** (also for the toggle: dragging over existing plans of the same type, started on one, erases them). Roads and fields stay in the mode after placement; houses return to road mode unless Shift is held.

**Cursor look** (Observable). The OS cursor is the default arrow in all build modes (IGP:3815-3820), no special sprite. The mode is shown in the world by a tile overlay (IGP-free, `KM_RenderPool.pas:1660-1694`):

| Mode | Valid tile | Invalid tile |
|---|---|---|
| Road / Field / Wine | cyan wire quad (needs `CanAddFakeFieldPlan` and not drag-erase mode) | red X (`TC_BLOCK`) |
| Erase | cyan quad if tile has field plan, house plan or house | red X |
| House | cyan quads / red Xs per footprint tile (`RenderWireHousePlan`) at cursor + drag offset | |
| Any non-house mode on unexplored tile | | red X |

## 3. Feedback and commands

**Sounds** (Observable, played for own hand only; not in replays): plan placed (field/road/wine toggle on, house plan) = `sfxPlaceMarker` (KM_Hand.pas:1214, 1259, 1306); cannot place or fogged = `sfxCantPlace` (volume arg 4; Hand:1228, 1263; IGP:4013, 3951, 4045); plan removed or house plan removed or field removed = `sfxClick` (Hand:1252, 1349, 1372, 1397). Sound is made at command execution in SP; in MP the local fake plan plays it (GIP:1017-1018). No text messages or popups on failure. House plan fails silently if rejected at execution (GIP:1021).

**Commands** (**Internal**; GIP:62-66, 1225-1264). One command per clicked or dragged tile.

| Action | Command | Payload |
|---|---|---|
| Road/field/wine click or drag | `gicBuildToggleFieldPlan` | x, y, field type (add or remove decided by existing plan; the UI chooses by plan state) |
| Erase field plan | `gicBuildRemoveFieldPlan` | x, y |
| Erase house plan | `gicBuildRemoveHousePlan` | x, y |
| Erase built/started house | `gicBuildRemoveHouse` | x, y |
| Place house | `gicBuildHousePlan` | house type, x, y |

The UI pre-checks (`CanAddFakeFieldPlan`: terrain `CanAddField`, no fake field there, no house plan, no ally plan; `CanRemFakeFieldPlan`: fake type equals, no ally plan; Hand:1064-1078) and the hand re-checks at execution. In MP a fake local plan is shown at once and replaced when the server confirms (GIP:1231-1251).

**Erase mode** (Observable; IGP:4014-4047):

| Target | Click |
|---|---|
| Built or started house (`HousesHitTest`) | Opens house panel with the demolish confirmation (house selected, `sfxClick`); no removal yet. **Ctrl+Shift click**: removes immediately (`gicBuildRemoveHouse`), no confirmation |
| House plan (no house yet) | Removed at once |
| Field/road/wine plan | Removed at once |
| Nothing | `sfxCantPlace` |

Erase checks houses first, then house plan, then field plan on the same tile. Existing built roads/fields are removed as "plans" via the fake-field lists; hit-test and drag details of built (non-plan) roads were not verified.

## For the design

**Keep (Observable):** panel geometry (0..181 px wide area, y 80 button row, 120 grid origin, step 37, 33x33); 28-house order and 5-column grid; sprites 335/337/336/340 for modes, 352/353 cost icons, 41 for blocked; road mode auto-selected on tab open and after each house placed (Shift keeps house); cost line `-` for zero and road = 1 stone, wine = 1 wood, field free; label above the cost line; hints with `|` hotkey suffix; locked house = sprite 41, no click, hint 156; drag painting with add/erase drag mode set by the first tile; erase asks confirmation for houses except Ctrl+Shift; unfinished house plans and field plans erased instantly; sounds placeMarker/cantPlace/click; red X / cyan quad overlays; Esc/right click/Back leave the tab and reset the mode; hotkeys Q W E R rebindable.

**Internal, free to replace:** global cursor mode + tag, last-drag-tile variable, toggle command (a design may send explicit add/remove or a tile batch per drag; one per tile is needed only for identical replay semantics), fake-plan MP prediction.

**Open questions:**
- `GUIIcon` sprite ids per house and `HouseCanBuild` lock source (map script/block list) need a data-side look.
- Exact TB_PAD/TB_WIDTH values are in `gui-gameplay-layout.md`.
- Whether Esc with an active build mode but with the tab hidden can happen (not seen).
- Right click in the world with Build open both leaves the tab and issues normal right-click orders (IGP:4050-4064): keep?

## 4. House icons and house panel for G2

Abbreviations: RH = `src/res/KM_ResHouses.pas`, GH = `src/gui/pages_game/KM_GUIGameHouse.pas`, IGP as above. No Changelog.txt entry in lines 17-60 touches these.

**Icon ids** (Observable ids, **Internal** source). Both come from the code table `HOUSE_DAT_X` (`BuildIcon`, `TabletSpriteId`; RH:223-224, 234-554), read via `GUIIcon` (RH:617-620) and `TabletIcon` (RH:729-732). Both are GUI.rxx sprites. **Tablet = GUIIcon - 50 for all 29 houses** (verified against RH:238-547; full 29-row table with KaM ids and snow ids: `sprites-houses.md:81-112`).

| Houses (our `houses.json` order, id 0..28) | GUIIcon | TabletIcon |
|---|---|---|
| sawmill, iron_smithy, weapon_smithy, coal_mine, iron_mine, gold_mine, fisherman, bakery, farm, woodcutter, armor_smithy, store, stables, school, quarry, metallurgist, swine_farm, watch_tower, town_hall, weapon_workshop, armor_workshop, barracks, mill, siege_workshop, butchers, tannery (ids 0..25) | 301..326 in that order (id + 301) | 251..276 (id + 251) |
| inn (27 in Remake dat index; json id 26) | 328 | 278 |
| vineyard | 329 | 279 |
| marketplace (json id 28; hardcoded outside the dat slots, KaM id 30) | 327 | 277 |

Remake dat index 26 is an empty slot (`htNone`), so in Remake enum order market comes last. `ReleasedBy`/`UnlockedByHouse` is in the same record (RH:707), already in `economy-house-data.md` §3, not repeated.

**Our data** (Q3): `guiIcon` is already in `assets_src/houses/houses.json` for all 29 houses (values 301..329, equal to the table above; checked all 29 lines), read in `src/data/src/house_types.cpp:230-237`, field `HouseType::guiIcon` (`house_types.hpp:75`), used by `src/game/src/house_panel.cpp:55` as `logoIcon`. **Tablet ids are not in our data** (no `tablet` match in `src/`, `assets_src/houses`); add as `guiIcon - 50` or a `tabletIcon` field. Grep for `demolish`/`repair` in `src/data`, `src/game`: no hits (no panel buttons yet).

**Demolish** (Observable). There is **no demolish button on the house panel**. The path is Build tab Erase button (sprite 340, 148,80; section 1) then click on a house (IGP:4014-4047): selects the house, opens its panel in "ask demolish" mode (GH:567-633) with a click sound; Ctrl+Shift click demolishes at once. Only objects that are houses (`HousesHitTest`) are asked about; house plans are removed instantly (IGP:4036-4041). A site that already exists as a house object (builder started) takes the confirmation like a finished house (same branch; `IsComplete` is not checked there).

Confirmation page (GH:182, 219-226, 618-633; panel origin x = TB_PAD 9, y 44, width TB_WIDTH 180; coordinates inside the panel):

| Element | Pos / size | Content |
|---|---|---|
| Label | 0,130 / 180 wide, wrap, grey font, centred | TX_HOUSE_DEMOLISH 143 "Do you really want to\|demolish this building?" |
| Yes button (`bsGame`, text) | 0,185 / 180x30 | TX_HOUSE_DEMOLISH_YES 142 "Destroy"; hint 144 "Destroy selected building" |
| No button | 0,220 / 180x30 | TX_HOUSE_DEMOLISH_NO 135 "Cancel"; hint = same 135 |
| Still shown | | header (flag 1159 rxHouses at 0,17; name label outline font; logo GUIIcon at 90,41; health bar 120,50 55x15), worker image; all else hidden |

No sprites on Yes/No, text only. Yes sends `gicBuildRemoveHouse` at the house position, clears selection (GH:997-1011). Both buttons then return to the Build tab (IGP:1569-1574); Shift held on click re-enters Erase mode.

**Repair toggle** (Observable; GH:190-192, 670-672, 1014-1020). Button 30x30 at 30,42 (right of delivery-mode button 0,42, sprite 37), bsGame, rxGui sprite **39 when `BuildingRepair` on, 40 when off**; hint TX_HOUSE_TOGGLE_REPAIR_HINT 155 "Switch on/off house repair". Shown only for a completed house; command `gicHouseRepairToggle`. Not part of the site panel.

**Panel of a site (house not complete)** (Observable; GH:635-654, 210-217):

| Element | Pos | Content |
|---|---|---|
| Header | as above | flag, name (outline), logo GUIIcon at 90,41, health bar 120,50 (`GetHealth` = progress - damage, caption "hp/MaxHealth") |
| Label | 0,110 centred | TX_HOUSE_UNDER_CONSTRUCTION 141 "House under\|construction" |
| Timber icon + label | icon 40,170 40x40 sprite 655; text 60,210 | "delivered / WoodCost" |
| Stone icon + label | icon 100,170 40x40 sprite 654; text 120,210 | "delivered / StoneCost" |
| Worker image | 60,41 | shown only if house can have a worker; no worker button |
| Hidden | | repair, delivery mode, worker button, ware rows, demolish items (unless ask mode) |

Delivered counts (`KM_Houses.pas:1197-1215`): wood = full cost once stone phase started, else `supplyWood + ceil(progress/50)`; stone = 0 in wood phase until supply arrives (`supplyStone`), in stone phase `supplyStone + ceil(progress/50) - WoodCost`. Counts include delivered-but-not-yet-built material. There is no progress bar beyond the health bar; the world sprite shows build stages.

**Not verified:** hint text for the logo click (TX_HOUSE_LOGO_HINT 1185 "Go to selected house", GH:207) is given only for completeness; whether a site is a house object before the first builder arrives (affects when Erase asks vs removes a plan) was not traced.
- Default hotkeys QWER only confirmed from the changelog, not from the key table.
- Built (non-plan) road erase: what the erase mode does on a completed road tile was not traced.
