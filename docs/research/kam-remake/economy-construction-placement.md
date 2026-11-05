# Economy G2 (E15): plan placement and house locks

Reference r16397. Paths under `D:\Projekty\kam_remake_ref\src\`; `T:` = `terrain/KM_Terrain.pas`, `H:` = `hands/KM_Hand.pas`. Changelog top section (unreleased, `Changelog.txt:17-21`) has 3 entries (terrain connectivity after brush from script, replay without AI, animals blocking diagonally): none touches placement or locks. No finding below is touched by a later entry. Cross-refs: footprint/terrain effects of a finished house `house-placement.md`; unlock tree data `economy-house-data.md`; passability table `terrain.md` §tpBuild. `HA` = house build area 4x4, value 0 none / 1 footprint / 2 entrance tile; tile = `Loc.X + K - 3 - EntranceOffsetX`, `Loc.Y + I - 4`.

## 1. House plan validity

Placement = terrain check (`T:4758 CanPlaceHouse`) then hand check (`H:1081 CanAddHousePlan`); the same pair runs on click (`gui/KM_InterfaceGamePlay.pas:4004`) and again when the command executes (`game/gip/KM_GameInputProcess.pas:1021`), so a plan that became invalid in transit is silently dropped (**Internal**, lockstep).

Per footprint tile (`HA<>0`), ALL must hold:

| # | Rule | Source | Tag |
|---|---|---|---|
| 1 | Tile inside map **inset 1** (1 tile border free): `1+1 <= X <= mapX-2`, same for Y | `T:4773`, `T:1130`, `H:1097` | Observable |
| 2 | `tpBuild` in passability (all houses except mines, below) | `T:4778` | Observable |
| 3 | Fog: tile revealed (`CheckTileRevelation > 0`); AI/script hands skip; first free storehouse placement uses *initial* revelation | `H:1097-1100` | Observable |
| 4 | No allied (incl. own, `fAlliances[self]=atAlly` `H:424`) **field/road plan** on the tile | `H:1105-1108` | Observable |
| 5 | No allied (incl. own) **house plan** on tile or in its 3x3 neighbourhood (plans keep 1 tile gap) | `H:1110-1112` | Observable |

`tpBuild` (`T:3793-3806`, detail in `terrain.md`): tile Roadable (strict: no water/swamp/ice; lava/abyss prohibited), not corn/wine field, `TileLock = none`, inside inset 1, **slope < 18** (`hpBuilding`), no house/fence/dig lock (`tlFenced/tlDigged/tlHouse`) in the 3x3 around it, object absent or `CanBeRemoved`. Slope test (`T:4866-4919`): tile corner heights p1..p4 (TL,TR,BL,BR); sides and diagonals need `|diff| < limit`, except 4-2 (right side) and 3-2 (anti-diagonal) which allow `< 2*limit`. Limits: walk/road/field 25, mines 25, other houses 18.

**Mines** (`T:4776-4777`, `T:1245-1253`): tile needs ore terrain (iron/gold, horizontal mountain edge `Rotation mod 4 = 0`, or corners 0,1 ore and 2,3 roadable), object absent or removable, inside inset 1, no house lock in 3x3, `TileLock=none`, slope < 25 (more lenient than houses). Mines do NOT need `tpBuild` (terrain is not roadable).

**What does NOT block a house plan** (verified by absence in the code above): units standing on the tile (no unit check; script-placed houses do check `IsUnit`, `T:4845`), existing **roads** (tpBuild ignores road overlay; the finished house overwrites it, `house-placement.md:95-96`), plans of non-allied hands (only allies are checked), trees/objects with `CanBeRemoved`. Tile ownership is not checked. Distance to other houses: only the 3x3 gap against locked tiles (rule `tpBuild`) and plans (rule 5).
- **Observable**: own field/road plans block house plans (rule 4); an existing road does not.
- Not verified: which map objects have `CanBeRemoved` (data in `gMapElements`, `res/KM_ResMapElements.pas:22`; trees are removable per comment "can build over this object", per-id table not read).

**Result kinds driving the markers** (`T:3048-3120`, `H:1881-1949`, `render/KM_RenderPool.pas:1461`, ids `common/KM_Defaults.pas:714-718`). **Observable**:

| Mark | Meaning |
|---|---|
| `TC_OUTLINE` (0) | cyan wire tile: footprint tile OK |
| `TC_ENTRANCE` (481) | entrance tile OK |
| `TC_BLOCK` (479) | red X: footprint tile bad; also painted on neighbouring tiles that carry a house lock (fenced/dug/house) or a plan in 3x3, and on on-map border tiles outside inset 1 |
| `TC_BLOCK_ENTRANCE` (482) | red X on the entrance tile |
| `TC_BLOCK_MINE` (480) | red X on a mine footprint tile |

Marks are per tile; one red tile does not turn the others red but the click is rejected if any tile is bad (`H:1086-1102`). A later mark replaces earlier ones on the same tile (entrance can carry two). Fog over a tile shows red; unrevealed tiles outside the map are not drawn.

**Not checked at plan time** (so allowed and resolved later): the tile below the entrance (road access) — the human player may plan a house with no road (`CanAddHousePlan` has no such check; the AI-only variant `H:1118-1194` demands road room below the footprint and non-choke upper corners and is not player behaviour, **Internal**); worker reachability (`BestBid` skips unreachable plans, `hands/KM_HandConstructions.pas:716`, the plan just waits, **Observable**).

**Plan lifetime.** `AddHousePlan` (`H:1294`) shifts X by `EntranceOffsetX`, adds the plan, bumps stats "planned", fires script event, plays place sound for the local player. Footprint cells of a plan answer `HasPlan` for 4x4 `HA<>0` cells (`hands/KM_HandConstructions.pas:799-816`). Shift-click keeps the house selected for further plans; otherwise the build menu reopens (`KM_InterfaceGamePlay.pas:4008-4010`). Invalid click = "can't place" sound (`:4013`).

## 2. Road, field and wine plans

`H:1052 CanAddFieldPlan` = `T:4852 CanAddField` AND no own field/road plan on tile AND no house plan (own) on tile AND no allied plan (field or house) on tile (`H:1007-1017`). The UI uses the fake-plan variant `CanAddFakeFieldPlan` (`H:1064`), which sees plans the player has just clicked but the command has not yet applied (**Internal**, lag hiding); both run again at command execution (`H:1200 ToggleFieldPlan`).

| Plan | Terrain rule (`T:4852-4863`) | Details |
|---|---|---|
| Road | tile inside map (inset 0, roads reach the edge column/row 1..map-1) and `tpMakeRoads`: Roadable (strict), object not `AllBlocked`, `TileLock = none`, **no road overlay yet**, slope < 25 (`T:3808-3813`) | no house-proximity rule; may be planned next to/under nothing but a house tile is excluded via `TileLock` (fenced/digged/house) and a house plan via hand check |
| Corn / Wine | `TileGoodForField` (`T:1275`): Soil (strict-less corner rule), object not `AllBlocked`, `TileLock = none`, overlay not road/dig4, not already corn or wine field, slope < 25 | wine and corn share the same rule; wine is not restricted to special terrain here |
| other | `False` | |

- **Observable**: no limit on distance to a farm/vineyard or to a road when planning; fields may be drawn anywhere legal and must lie in revealed area (`KM_InterfaceGamePlay.pas:3650`, `:3793`; red X sprite `TC_BLOCK` shown on unrevealed tiles `KM_RenderPool.pas:1662`). Units on the tile do not block planning (no unit check; workers wait/push, not verified).
- **Observable**: dragging with LMB paints plans continuously; the first click decides the mode: on a plannable tile = *plan mode*, on an existing own plan of the same type = *erase mode* (`KM_InterfaceGamePlay.pas:3604-3620`, `:3710-3723`). Toggle semantics on the same type removes it (`H:1207-1209`). Placing a different type on an existing plan: refused (CanAdd sees a plan) and the old one stays.
- Cursor: cyan wire tile = ok, red X (`TC_BLOCK`) = not (`KM_RenderPool.pas:1680-1693`). **Observable**.
- Roads planned over a corn field tile: road wins and strips the field status (`house-placement.md:164`); not re-verified here.

**Deleting.** Erase tool (`cmErase`, `KM_InterfaceGamePlay.pas:3798-3811`, `:4014-4046`). **Observable**:
- Own **house plan**: removed on click or drag; any cell of the 4x4 footprint works; a worker already assigned is cancelled (`hands/KM_HandConstructions.pas:827-842`); stats "planned" decremented (`H:1338-1350`).
- Own **road/field/wine plan** (still a plan, not yet built): removed; drag erases tile after tile. Sound is single-player only.
- A **started house** (site) or finished house: not removed directly; click selects it and opens the house page with the demolish button; Ctrl+Shift+click demolishes without confirmation (`:4017-4033`, `gicBuildRemoveHouse`).
- **Finished roads and fields cannot be erased by the player** in the code read: `cmErase` branches only on house plan / fake field plan / house. A field/road plan turns into a real tile only when the worker finishes it, after which `HasField` is empty. Nothing was found that lets the player delete a finished road. Cursor on erase: cyan wire if a plan or own house is under it, red X otherwise (`KM_RenderPool.pas:1670-1679`).
- **Internal**: deletion of a real plan also runs a "fake deleted" overlay so the plan vanishes instantly for the player (`H:1247-1253`).

## 3. Locks and the build menu

State per hand (`hands/KM_HandLocks.pas`): `HouseUnlocked[type]` (by progress, init: only **Store** true, `:62`), `HouseLock[type]` in `{hlDefault, hlBlocked, hlGranted}` (default hlDefault `:65`), per-unit blocked flag, per-ware trade permission. Effective rule (`:87-95`): hlDefault -> unlocked flag; hlBlocked -> never; hlGranted -> always. **Observable**.

| Event | Effect | Source |
|---|---|---|
| A house of type X is created (built **or** placed by mission script, in the `Locks.HouseCreated` of house creation) | every house whose `ReleasedBy = X` becomes unlocked, permanently (never relocked if X is destroyed) | `KM_HandLocks.pas:69-83`, `houses/KM_Houses.pas:684` |
| Mission `ctBlockHouse` | `hlBlocked` (overrides unlock and grant) | `mission/KM_MissionScript_Standard.pas:581-585` |
| Mission `ctReleaseHouse` | `hlGranted` | `:587-591` |
| Mission `ctReleaseAllHouses` | `hlGranted` for all houses | `:593-595` |
| Script `HouseAllow(hand,type,false/true)` | granted -> blocked; blocked -> default (does not grant); lock enum readable | `scripting/KM_ScriptingActions.pas:2541-2557` |
| Script `HouseUnlock` | granted; does not override blocked (per doc comment) | `:2521-2528` |

`ReleasedBy` comes from the house data table (see `economy-house-data.md`; Store -> School/Inn..., first-house chain). **Internal**: unlocking is evaluated only when a house is *created* (first building finished or script-placed), not when it is merely planned. Savegames store locks and the unlocked flags (`KM_HandLocks.pas:150-167`).

**Build menu** (`gui/pages_game/KM_GUIGameBuild.pas:201-220`, order `gui/KM_InterfaceGame.pas:108` `GUIHouseOrder`). **Observable**: each slot, refreshed every UpdateState: `HouseCanBuild` true -> button enabled, house icon, hint `"<HouseName>" + TX_BUILD_HOUSE_POSTFIX`, click starts plan mode; false -> button keeps its place, icon is texture **41** (a generic locked icon), OnClick cleared (no response), hint `TX_HOUSE_NOT_AVAILABLE`. No distinction between "not yet unlocked" and "blocked by mission": both look the same. The stats page uses the same icon rule but still shows a locked-type house if you own one (`pages_game/KM_GUIGameStats.pas:190-198`). Road/field/wine/erase buttons are always present (`Button_BuildRoad...`, `:194-197`).

**Plan count.** **No cap found**: `AddPlan` reuses an empty slot or grows the array (`KM_HandConstructions.pas:690-705`, `LENGTH_INC`); no `MaxPlan`/count test in `hands/`. The practical limits are workers (each plan is a job taken by the nearest reachable idle worker, `:708-727`) and wares. Plans not yet taken stay `jsOpen` indefinitely. **Observable** (absence of limit; not verified against all call sites in `scripting/`).

**First free storehouse** (`H:2138-2147`): when the map allows choosing the start location, house plan placement before the first store uses initial fog revelation and the build menu is not reopened after placing it (`H:1099`, `KM_InterfaceGamePlay.pas:4009`). **Observable**, map-dependent; keep optional.

## For the design

G2 must keep (**Observable**):
- House plan = every footprint cell passes `tpBuild` + revealed + not on an own/allied plan; plus a 1-tile gap to other plans and to existing house/fence locks, 1-tile map border; mines have their own ore/removable-object rule and slope < 25.
- Red/green marker set of 5 kinds: outline, entrance, block, block-entrance, block-mine; neighbouring tiles turn red where an adjacent house/plan causes the refusal.
- Road/field/wine: one legal-tile test per type, cursor wire/X, drag paint with toggle/erase mode chosen by the first tile, no distance rule, revealed tiles only.
- Erase tool removes plans only; started or finished houses go through the demolish confirmation; finished roads and fields are not erasable.
- Locks: Store only at start; houses unlocked permanently when their `ReleasedBy` house is created; mission block/grant/grant-all; locked slots show the same disabled icon and message.
- No plan count limit, no road required at plan time.

Open questions:
1. Whether a house plan may stand on an existing road/field: code says road yes (overwritten), corn/wine no. Confirm road under plan in game.
2. Whether own planned-but-unbuilt road under a house plan should be refused (code refuses: own plans count as ally).
3. Per-id `CanBeRemoved` table for trees/objects (data file, not read) and which objects are `AllBlocked` for roads.
4. Unit on a planned tile: confirm in game how workers/walkers behave (no check in the plan code).
5. Whether to keep the single "locked" look for both lock reasons or add a hint; any change is a deviation for `deviations.md`.
6. `Rotation mod 4` and corner rules for mines depend on terrain data (`terrain.md` / `tileset`), not duplicated here.

## 4. Removable and blocking map objects

Answers open question 3. `R:` = `res/KM_ResMapElements.pas`. Changelog top section (`Changelog.txt:17-21`) and r16397 (`:24-60`) have no entry touching these flags (only "melee blocked by trees", `:46`, unrelated).

- **Source (Internal)**: both flags are per-id fields of `TKMMapElement` (`R:17,22`), read from `data\defines\mapelem.dat` (`res/KM_Resource.pas:192`, record 99 B, `R:129-141`). In the install it is `D:\Gry\KaM Remake Beta r16397\data\defines\mapelem.dat`. The per-id values live only in that binary; no code table holds them. Exception: object 63 is overridden in code to all flags false, `CanBeRemoved = True` (`R:147-156`). I cannot read the binary, so the per-id lists of both flags are **not verified**.
- **Format documented**: yes, `sprites-mapelem.md` §1 (`AllBlocked` at byte 78, `CanBeRemoved` at byte 95, line 19/24), also `data-formats.md:167`. Per-id values of the two flags are not listed there.
- **CanBeRemoved (Observable)**: a tile whose object is none or `CanBeRemoved` still gets `tpBuild` (`T:3805`); same test for iron mine (`T:1248`), `T:1352`, `T:4749`. Comment: "we can build over this object" (`R:22`). Any other object makes the house footprint tile red. The digger clears every dug cell's object unconditionally: `RemoveObject(fCellsToDig[...])`, "all objects are removed" (`units/tasks/KM_UnitTaskBuild.pas:744`).
- **AllBlocked (Observable)**: "all passability blocked EXCEPT BUILD" (`R:17`). Blocks `tpOwn/tpWalk/tpWorker` (`T:3768-3776,3841`), `tpMakeRoads` (`T:3809`), field plans (`TileGoodForField`, `T:1278`), crab and wolf (`T:3822,3831`). Does not block `tpBuild`, so `AllBlocked + CanBeRemoved` = a house may be planned and dug, but no road or field.
- **Killed by road (Observable)**: flag `KillByRoad` (`R:23`, `TKMKillByRoad = kbrNever | kbrNWCorner | kbrWest`, `R:11`), not in the file: table `OBJ_KILL_BY_ROAD` in code (`R:107-123`), assigned at load (`R:141`). `kbrWest`: removed when the tile west of it has a road (checked for the finished tile and its east neighbour, `T:3311-3338`). `kbrNWCorner`: removed when the 4 tiles around its north-west vertex all have a road (`T:3317-3331`). Called at road completion (`UnitTaskBuild.pas:283`) after corn/wine/grass on the tile itself is removed (`:277-278`). Id lists: `sprites-mapelem.md` §6.

**Our state.** Present: reader `src/data/src/map_elements.cpp:30,35` (both flags, plus the id-63 override, `:39-46`); `MapElement::allBlocked/canBeRemoved` (`src/data/include/kr/data/map_elements.hpp:41,44`); `allBlocked` used in `src/sim/src/passability.cpp:76,118`; `canBeRemoved` only in `src/sim/src/tree_growth.cpp:25,111`; killByRoad table `assets_src/objects/map_objects.json` (rules `map_object_rules.hpp:30`), applied in `src/game/src/mission_terrain.cpp:522`. Missing: a `tpBuild`-style passability using `canBeRemoved` (not in `passability.cpp`), any runtime removal at road completion or dig, and a verified per-id dump of the two flags (needs a tool run over the install's `mapelem.dat`).
