# KaM Remake — architecture audit

Reference: commit `c24539f`. Paths relative to the reference repo `src\` unless noted. LOC = non-blank lines.
Read-only analysis; nothing built or run.

## Executive summary
- **Lockstep simulation at 10 ticks/s (100 ms).** All player input flows through a command queue (GameInputProcess, "GIP").
  Strongest idea in the codebase; the determinism rules in `.ai\rules\project-rules.md` are worth adopting almost verbatim.
- **~35 mutable global singletons** glue everything (`gHands` 2244 refs/95 files, `gTerrain` 1440, `gGame` 830,
  `gMySpectator` 777). No injection, implicit lifetime/init order, nothing testable in isolation.
- **Simulation depends on presentation.** Units/houses/terrain call `gRenderPool`, `gSoundPlayer`, `gCursor`, `gRenderAux`
  directly; hands even uses a VCL debug form; gameplay reads GUI arrays. Pascal `implementation uses` hides the cycles.
- **Content is hardcoded:** units/houses/wares are compile-time enums with dozens of parallel `array[TKMHouseType]` tables
  across res/AI/GUI; production logic in giant `case` statements. Only original KaM binary `.dat` stats, terrain/tiles,
  sprites, texts and missions come from files.
- **Scheduler tied to VCL idle loop** (`Application.OnIdle`); `TKMGame` (3412 LOC) owns UI, saves, net hooks and the tick.

## 1. Module map

| Dir | Files / LOC | Role, key units |
|---|---|---|
| (root) | 8 / ~4.5k | `KM_Main` (window, loop), `KM_GameApp` (app controller), `KM_Projectiles`, `KM_Log`, `KM_Exceptions`, `KM_Console` |
| ai | 24 / 20.4k | Legacy AI (`KM_AIMayor`, `KM_AIArmy`, `KM_AIFields`) + newAI, loose GOAP (`newAI\KM_CityPlanner` 3605, `KM_CityBuilder`, `KM_Eye`, `KM_Supervisor`, `KM_ArmyAttack`) |
| common | 11 / 4.7k | `KM_Defaults` (constants, enums, 203 mutable debug/feature flags), `KM_CommonClasses` (TKMemoryStream serialization), `KM_Points`, `KM_CommonTypes` |
| controls | 19 / 9.2k | Custom OpenGL UI widget toolkit |
| forms | 5 / 2.8k | VCL/LCL forms, mostly debug (`KM_FormMain`, `KM_FormLogistics`) |
| game | 16 / 7.8k | `KM_Game` (session), `gip\KM_GameInputProcess` (+ `_Multi`, `_Single`), `KM_FogOfWar`, `KM_GameSavePoints`, `misc\KM_RandomChecks`, notifications |
| gui | 76 / 31.4k | `KM_InterfaceGamePlay` (4655), `KM_InterfaceMapEditor`, `pages_menu\*`, `pages_game\*`, `pages_maped\*`, `KM_Cursor` |
| hands | 11 / 8.6k | `KM_HandsCollection` (gHands, gMySpectator), `KM_Hand`, `KM_HandLogistics` (ware delivery broker, 3130), `KM_HandConstructions`, `KM_HandStats` |
| houses | 11 / 4.5k | `KM_Houses` (TKMHouse) + subclasses: Inn, Market, School, Barracks, TownHall, Store, SwineStable, Tower |
| maped | 3 / 1.8k | Map editor, undo history |
| media | 7 / 2.5k | `KM_Sound` (OpenAL), `KM_Music` (BASS/libZPlay), `KM_Video` (VLC), `KM_ScriptSound` |
| minimap | 3 / 0.4k | Minimap generation |
| mission | 12 / 4.5k | `KM_MissionScript*` (text `.dat` parser), `KM_Maps`, `KM_Campaigns` |
| navmesh | 11 / 6.9k | AI navmesh, army positioning, vector fields, defence lines |
| net | 23 / 8.3k | `KM_Networking` (2857), `KM_NetRoom`, `KM_NetServer` (gameplay-agnostic relay), poller, file transfer |
| pathfinding | 5 / 1.3k | A* old/new, JPS, road pathing |
| perflog | 5 / 1.6k | Per-section/per-tick profiler with on-screen graphs |
| render | 10 / 5.8k | `KM_Render` (GL context), `KM_RenderPool` (sprite queue), `KM_RenderTerrain`, `KM_RenderUI`, `KM_RenderAux` (debug) |
| res | 23 / 10.6k | `KM_Resource` (gRes), `KM_ResHouses/Units/Wares`, `KM_ResSprites` (RXX atlases), `KM_ResTileset`, `KM_ResFonts`, `KM_ResTexts`, `KM_Saves` |
| scripting | 13 / 17.2k | PascalScript host: `KM_ScriptingStates` (6001), `KM_ScriptingActions` (5493), `KM_ScriptingEvents`, preprocessor |
| settings | 11 / 2.0k | XML settings (game, main, keys, server) |
| terrain | 11 / 15.7k | `KM_Terrain` (gTerrain, 5501), `KM_RandomMapGenerator` (5456), `KM_TerrainPainter`, `KM_TerrainFinder` |
| units | 25 / 11.8k | `KM_Units`, `KM_UnitWarrior`, `KM_UnitGroup`, `KM_UnitWorkPlan`; `actions\*` (Walk, Fight, Stay, GoInOut…); `tasks\*` (Build, Delivery, Mining, GoEat…) |
| utils | 23 / 6.6k | `KM_CommonUtils` (KaMRandom), IO (XML/JSON/PNG), algorithms (Hungarian, flood fill, bin packing) |

**Startup:**
1. `KaM_Remake.dpr`: `Application.Initialize` → `gMain := TKMMain.Create` → `gMain.Start` → `Application.Run`.
2. `TKMMain.Start` (`KM_Main.pas:232`): log, resolutions, `gGameAppSettings` (XML, `:303`), video player,
   `ReinitRender` (`:326`, creates `gGameApp` at `:679`), `gSystem`, `Application.OnIdle := DoIdle` (`:335`), map-cache thread.
3. `TKMGameApp.Create` (`KM_GameApp.pas:185-245`): `gResKeys`, `gRender`, `gCursor`, `gRes` + `LoadMainResources`,
   `gSoundPlayer`, `gMusic`, main menu, 4 save worker threads.
4. `TKMGame.Create` (`game\KM_Game.pas:360-456`): UI (gameplay or map editor) then `gTerrain`, `gHands`, `gAIFields`,
   scripting, pathfinder, `gProjectiles`.

## 2. Main loop and tick
- `TKMMain.DoIdle` (`KM_Main.pas:561-623`) runs from VCL `OnIdle`; resets FPU control word `Set8087CW($133F)` each pass (`:589`).
- **Priority 1 — tick:** if `TimeSince(fTickSchedule) >= fGameTickInterval` → `gGameApp.DoGameTick` → `gGame.UpdateGame`.
- **Priority 2 — UI/render:** `gGameApp.UpdateState` every 100 ms (`UI_UPDATE_INTERVAL`, `:573`; network, UI, music,
  status bar — `KM_GameApp.pas:1404`). Render capped by FPSCap (default 60, `common\KM_Defaults.pas:22`):
  `DoRender` → `UpdateStateIdle(frameDelta)` → `Render` (`KM_Main.pas:516`). `Sleep` in between (`:528`).
- **Tick rate:** `SPEED_PACE_DEFAULT = 100` ms (`KM_Defaults.pas:319`); `fGameTickInterval := 100` (`KM_Main.pas:147`).
- **Game speed:** `SetSpeedActualValue` (`KM_Game.pas:1898`): interval = SpeedPace / speed; above x5 runs `Round(speed/4)`
  ticks per update instead of shrinking the interval.
- **Catch-up:** `UpdateGame` (`:2896`) plays extra ticks when > 0.5 tick behind, capped at `MAX_TICKS_PER_GAME_UPDATE = 100`.
- **Modes** (`PlayNextTick`, `:3232`): SP/campaign → `PlayGameTick`; MP → only if `gipMP.CommandsReceived(Tick+1)`
  (`:3261`); replay → `PlayReplayTick`; map editor → animations only.
- **Tick body** (`PlayGameTick`, `:3031-3145`), in order: `ManageSaves` → `IncTick` → `GIP.TakePlannedCommands` →
  `fScripting.UpdateState` → `gTerrain.UpdateState` → `gAIFields` → `gHands.UpdateState` (units, houses, AI) →
  `gMySpectator.UpdateState` → `fPathfinding` → `gProjectiles` → `GIP.RunningTimer` (executes MP commands).
- **Render interpolation:** `tickLag = 1 - TimeSince(lastTick)/interval` (`KM_Game.pas:1531+`) →
  `gRenderPool.Render(aTickLag)` → `gHands.Paint` (`render\KM_RenderPool.pas:342`).

## 3. Global state

| Global | Refs / files | Global | Refs / files |
|---|---|---|---|
| gHands | 2244 / 95 | gNetworking | 595 / 9 |
| gResTexts | 1548 / 102 | gScriptEvents | 575 / 23 |
| gTerrain | 1440 / 66 | gCursor | 506 / 30 |
| gGame | 830 / 73 | gAIFields | 460 / 29 |
| gRes | 778 / 109 | gGameParams | 358 / 59 |
| gMySpectator | 777 / 71 | gLog | 300 / 49 |
| gGameSettings | 299 / 36 | gRenderAux | 207 / 33 |
| gGameApp | 200 / 30 | gSoundPlayer | 165 / 34 |
| gResKeys | 146 / 16 | gPerfLogs | 129 / 27 |
| gMapElements | 108 / 14 | gMain | 67 / 18 |

Others: gRenderPool, gRender, gProjectiles, gUIDTracker, gMusic, gVideoPlayer, gSystem, gChat, gScripting, gScriptSounds,
gMainSettings, gServerSettings, gKeySettings, gResLocales, gRandomCheckLogger, gExceptions. Plus 203 mutable typed
"constants" in `KM_Defaults` (feature/debug flags, `:71-89`), written at runtime by the debug form (`forms\KM_FormMain.pas:1578`, `:1728`).

**Consequences:**
- Sim objects reach siblings through globals (e.g. `gHands[Owner].GameFlagColor` in `TKMUnit` paint code).
- Sim reads presentation state: `gMySpectator` (local player) appears in units, tasks and AI (71 files).
- Fragile lifetime: `if gGame = nil then Exit` mid-tick (`KM_Game.pas:3108`, `:3117`).
- Cannot run two simulations side by side (e.g. headless validation next to a live game).

## 4. Dependency inversions
Mostly via `implementation uses` sections.
- **units → render, media:** `gRenderPool.AddUnit` (`units\KM_Units.pas:511-525`, `TKMUnit.Paint` `:2686`);
  `gSoundPlayer.Play` in fight/stay actions (`actions\KM_UnitActionStay.pas:78-87`); `KM_UnitActionWalkTo` uses `KM_RenderAux`.
- **houses → render, gui, media:** `TKMHouse.Paint` (`houses\KM_Houses.pas:2395-2426`); `KM_HouseTownHall` uses
  `KM_InterfaceGame.TownHall_Order` (`houses\KM_HouseTownHall.pas:48`, `:136`) — a GUI array decides what the town hall trains.
- **hands → gui, forms:** `gCursor.Mode := cmHouses` in storehouse placement (`hands\KM_Hand.pas:2177`, `:2222`);
  `KM_HandLogistics` uses VCL form `KM_FormLogistics` (31 refs, `:368`, `:675`) and `gMain`.
- **ai → gui, render:** `KM_AIDefensePos` uses `KM_InterfaceGame` (`ai\KM_AIDefensePos.pas:88`); 10 AI units use `KM_RenderAux`.
- **terrain → gui, settings:** painter/selection use `KM_Cursor`; `KM_Terrain` uses `KM_Sound` (`:3245`);
  `KM_TerrainTypes.pas:324` clamps height via `gGameSettings`.
- **game ↔ gui:** `TKMGame` creates the UI (`KM_Game.pas:415-425`) and the tick calls it (`:3004-3005`); GIP calls
  `GamePlayInterface.UpdateUI` and `gGameApp.PrepareReturnToLobby` (`game\gip\KM_GameInputProcess.pas:1083`, `:1103`).
- **projectiles:** sim → render callback (`KM_Game.pas:456`); sim checks `gMySpectator.FogOfWar` before sounds (`KM_Projectiles.pas:273-300`).
- **res → render, game:** `KM_ResSprites` uses `KM_Render`; `KM_Saves` uses `KM_Minimap` in interface section.

Upstream rules explicitly allow fire-and-forget presentation calls from sim — a deliberate compromise. **For us:** sim emits
events, presentation subscribes.

## 5. Hardcoding
**Compiled-in content:** enums `TKMUnitType` (`common\KM_Defaults.pas:616`), `TKMWareType`/`TKMHouseType`
(`res\KM_ResTypes.pas:12`, `:49`), ware sets like `WARES_FOOD` (`:39-44`). `HOUSE_DAT_X` (`res\KM_ResHouses.pas:233-234`,
"looks like House.Dat, but hardcoded") — footprints, inputs/outputs, unlock tree, icons, snow sprites.
`TROOP_COST`, `WARRIORS_POWER_RATES`, `WARRIOR_FIGHT_TYPE`, `MINIMAP_COLOR` (`res\KM_ResUnits.pas:168`, `:338`, `:364`, `:412`);
`PRODUCTION_RATE`, `WARFARE_COSTS`, `WARE_COLOR` (`res\KM_ResWares.pas:72-134`); `MARKET_WARES` (`KM_ResHouses.pas:150`).
`PatchUnitSpec` (`KM_ResUnits.pas:566`) silently overrides `unit.dat` balance values. **→ Our data files must include these patches.**

**Per-type `case` logic:** `TKMUnitWorkPlan.FindPlan` (`units\KM_UnitWorkPlan.pas:240-360+`) holds every production chain
with magic animation counts (`SubActAdd(haWork2,23)`, `WalkStyle(...,15,20,...)`). House factory is a `case`
(`houses\KM_HouseCollection.pas:101-112`). 79 `case <type> of` total; literals `ht*` 1728 refs/55 files, `wt*` 1384/43, `ut*` 775/42.

**Duplicated knowledge:** AI — `PRODUCTION_WARE2HOUSE`, `CONSUMPTION_WARE` (`ai\newAI\KM_CityPredictor.pas:102-148`),
`HOUSE_DEPENDENCE` (`KM_CityPlanner.pas:189`), `HOUSE_CONNECTION` (`KM_CityBuilder.pas:1480`), `WarriorHouses` (`KM_AIMayor.pas:76`).
GUI — `GUIHouseOrder`, `School_Order`, `Barracks_Order` (`gui\KM_InterfaceGame.pas:108-180`). One new ware ≈ 10 tables.

**Magic numbers:** `Peacetime * 600` (`KM_Game.pas:3013`), `*60*10` (`:3047`), `Ceil(x/300)*300` (`:3325`),
`WorkerRest * 10` (`KM_UnitWorkPlan.pas:250`). Pathfinder chosen by compile-time `case PATHFINDER_TO_USE` (`KM_Game.pas:449`).

**Determinism hole:** `KaMRandom` returns `Extended` (`utils\KM_CommonUtils.pas:81`), contradicting the "Single only" rule.

**Data-driven today:** `houses.dat`, `unit.dat` (original binary, `KM_ResHouses.pas:799`, `KM_ResUnits.pas:531`);
`mapelem.dat` (`res\KM_Resource.pas:192`); `tiles.json` (`res\KM_ResTileset.pas:113`); `interp.dat` (`KM_Resource.pas:252`);
`sounds.dat` (`res\KM_ResSound.pas:319`); palettes; RXX atlases; fonts (`.fntx`); 28 locales (`.libx`); `locales.txt`;
missions (text `.dat` commands like `!SET_HOUSE`, `mission\KM_MissionScript.pas:83`) + PascalScript `.script`; campaigns;
XML settings; key bindings.

## 6. Worth keeping (conceptually)
- **Lockstep + command pattern:** all input → GIC (~200 command types), recorded for replays, relayed in MP, executed
  single-threaded in order (`KM_GameInputProcess.pas:43`, `ExecCommand` `:914`). AI exempt but deterministic.
- **Determinism rulebook:** custom RNG, no hash-order iteration, FPU control word locked per tick, no gameplay dependence on
  GFX/SFX, `DBG_RNG_SPY` RNG caller log, `CRASH_ON_REPLAY` checks.
- **Serialization discipline:** symmetric `Save`/`Load`/`SyncLoad`; entity refs → UIDs on save, relinked on load;
  `PlaceMarker`/`CheckMarker` catch mismatches; saves build-locked, campaign progress version-independent.
- **In-memory savepoints + replay timeline**; saves written by worker threads (`KM_GameApp.pas:238-241`).
- **Entity lifetimes:** ref-counted pointers + `IsDead`/`IsDestroyed`; units use layered **Task → Action** state machines.
- **Timing:** fixed tick decoupled from render, interpolation, catch-up, speed multipliers.
- **Render pool:** entities submit sprites to a queue — keep the idea, invert who calls whom.
- **Dumb dedicated relay server** (gameplay-agnostic, Linux).
- **Tooling:** built-in perf profiler, headless Runner, DUnit tests in `Utils\`.
- **Scripting:** rich PascalScript event/action API, preprocessor, validator tool.

## 7. Third-party libraries
**src\ext:** PascalScript (submodule; mission scripts), Overbyte ICS 8 (Windows TCP), LNet (FPC/Linux, dedicated server),
dglOpenGL + LazarusOpenGL (GL), openal.pas (SFX), bass.pas / libZPlay.pas (music), OggVorbis (OGG), BGRABitmap (images, FPC),
Virtual-TreeView (debug logistics tree), FastMM4/5 (memory manager, leaks), JsonDataObjects (`tiles.json`),
VerySimpleXML (settings), SciZipFile/Zippit (zip: crash reports, map transfer), Delaunay/PolyTriangulate (navmesh),
small helpers (BinaryHeapStub, Unit_Vector, OBJLoader, KromIOUtils, URLUtils).

**Root DLLs:** bass(_win64).dll (music, default via `USEBASS`, `media\KM_Music.pas:6-23`), libzplay.dll (alt player),
ogg/vorbis/vorbisfile.dll (SFX OGG), FastMM_FullDebugMode*.dll, `lib\vlc\libvlc*.dll` (video, `media\KM_VLC.pas`).
madExcept referenced (`USE_MAD_EXCEPT`) but not vendored.

## Upstream AI rules (`.ai\rules\`) — useful parts
- **`project-rules.md`** (the gem): determinism boundary (anything touching saved/replayed/MP state is sim); banned deps
  (real time, camera, UI, threads, pointer/hash order); int/float32 math policy; single-entry input queue;
  Save/Load/SyncLoad + markers; UID references; ref-counting; list of common desync causes and fixes.
- **`project.md`:** 10 ticks/s lockstep, max 12 players, GOAP-like newAI, glossary (Hand, GIP, GIC, Tick).
- **`project-layout.md`:** official global singleton table.
- **`coding-rules.md`, `styleguide.md`:** Delphi conventions (`a`/`f`/`g`/`TKM` prefixes, 2-letter enum prefixes with
  undefined first value, no magic numbers, no `with`, composition over inheritance).
- **`comments.md`:** comments explain why, not how.
- **`agent-rules.md`:** check save/replay/MP impact on every change.
- **`tools-and-utils.md`:** `Utils\` tools — Runner, UnitTests, DedicatedServer, RXXPacker, ScriptValidator, DependenciesGrapher.
- `Docs\Readme\technical.md`: toolchain list; dedicated server = TCP 56789 relay hub, host rights passed between clients.
