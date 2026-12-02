# Fog of war: simulation model (Remake r16397)

Paths are in the Remake reference copy (`D:\Projekty\kam_remake_ref`, `src/`). Tags: **[O]** Observable, **[I]** Internal. No fog entry in the changelog section after r16397 (`Changelog.txt:17-23`); fog entries in older sections (`:174`, `:1655-1656`, `:2428`) are already in r16397. Sight numbers come from the game's own export `D:\Gry\KaM Remake Beta r16397\Export\units.dat.csv`; house sights are NOT verified (see Gaps).

## Q1. Data model and numbers

| Item | Value | Source |
|---|---|---|
| **[I]** Storage | per hand, per **vertex** (array `[0..MapY-1][0..MapX-1]` of Byte, same indexing as tile coords). A second array `RenderRevelation` (render only, radius +5) and a `fRevealedToMax` bool grid | `game/KM_FogOfWar.pas:23-41,55-57,136-143`, `RENDER_RADIUS_ADD=5` `:111` |
| **[I]** Value range | 0..255 (`FOG_OF_WAR_MAX`); consts MIN 80, ACT 160, INC 128, DEC 12 | `common/KM_Defaults.pas:531-535` |
| **[I]** Mode switch | `FEAT_DYNAMIC_FOG_OF_WAR=False` default; `GameParams.DynamicFOW` (default False) | `KM_Defaults.pas:101`, `game/KM_GameParams.pas:130,160-165` |
| **[O]** Default (static) mode | read-out: value >= 80 -> 255 (revealed), else 0 (unexplored). Two states only | `KM_FogOfWar.pas:382-399` |
| **[O]** Dynamic mode (opt-in) | read-out: >= 160 -> 255, else `(v shl 8) div 160`: fog thickens smoothly | `KM_FogOfWar.pas:389-394` |
| **[O]** Re-cover | **Never in static mode**: `UpdateState` returns at once when not dynamic. Only mission scripts re-cover (CoverCircle/Rect/Everything) | `KM_FogOfWar.pas:554-559`, `scripting/KM_ScriptingActions.pas:2341,2389,2421` |
| **[O]** Re-cover (dynamic only) | each vertex loses 12 once per `FOW_PACE=10` ticks, phase `(I*MapX+K+animStep) mod 10`; seen-this-pass vertices (`fRevealedToMax`) skip one decrement. Reveal adds `FOG_OF_WAR_INC=128` every 10 ticks per unit/house, so a viewed vertex stays 255; an abandoned one (255) reaches <160 after 8 decrements (~80 ticks), 0 after ~22 (~220 ticks) | `KM_FogOfWar.pas:553-580`, `common/KM_Defaults.pas:18` |
| **[O]** Reveal shape | filled disc over vertex indices: `(dx^2 + dy^2) <= R^2`, clipped to the map; centre = the 1-based tile coordinate used directly as the array index. Value set to 255 (static, instant); dynamic adds Amount capped at 255 | `KM_FogOfWar.pas:148-198` |
| **[I]** Radius cache | in static mode skips a reveal if the same centre was already revealed with radius >= R (valid only until a cover call happens) | `KM_FogOfWar.pas:35-40,208-223` |
| **[O]** Tile read-out | tile (X,Y) is revealed if any of its 4 corner vertices `(X-1,Y-1),(X,Y-1),(X,Y),(X-1,Y)` is; tiles with X<=0 or Y<=0 or beyond map return 0. Point read-out: bilinear blend of 4 vertices | `KM_FogOfWar.pas:457-498` |
| **[O]** Gameplay gate | "revealed" for gameplay is exactly `CheckTileRevelation(...) = 255` (static: >=80 stored); `> 0` for placing roads/fields/houses | usages in Q3 |

### Sight radius, units (tiles; `units.dat.csv` column Sight; radius used as R above)

| Unit | Sight |
|---|---|
| Serf, Woodcutter, Miner, Animal breeder, Farmer, Carpenter, Baker, Butcher, Fisher, Builder, Stonemason, Smith, Metallurgist, Recruit | 4 |
| Militia, Axe fighter, Sword fighter, Bowman, Crossbowman, Lance carrier, Pikeman, Knight, Barbarian, Rebel, Rogue, Warrior, Vagabond | 9 |
| **Scout** | **13** (file holds 9; code patches it when equal to `DEF_SCOUT_SIGHT=9`: `res/KM_ResUnits.pas:568,578-579`) |
| Wolf, Fish, Watersnake, Seastar, Crab, Waterflower, Waterleaf, Duck | 1, never revealed: animals (`Owner = HAND_ANIMAL`) are skipped |

**[I]** Source of numbers: `data/defines/unit.dat` record field `Sight` (i16, 22-byte stat record; `res/KM_ResUnits.pas:20-29,74-79`), plus the one code patch above. This project's `assets_src/units/units.json` already carries the scout patch.

### Sight radius, houses

**[I]** From `data/defines/houses.dat` field `Sight` (i16 after MaxHealth, `res/KM_ResHouses.pas:40,91`; layout in `src/data/src/house_dat.cpp:67-70`). Code override: **Market = 10**, synthetic record (`res/KM_ResHouses.pas:830`). The other 28 values are in a binary the researcher cannot read (see Gaps).

### When reveal is applied

| Event | Static mode (default) | Dynamic mode | Source |
|---|---|---|---|
| Unit created / placed | once, radius=Sight, 255, at its position (players only, not animals) | same | `units/KM_Units.pas:1288-1290` |
| Unit changes rounded tile | each new `fPositionRound` (setter, only on change) | same | `KM_Units.pas:1744-1749` |
| Unit tick | none | every 10 ticks (`fTicker mod 10`), +128 | `KM_Units.pas:2610-2612` |
| House **activated** (built or placed by mission) | once, **from every build-area cell** (union of discs, centre `pos + (K-4, I-4)`), radius=Sight | + every 10 ticks (`FlagAnimStep mod 10`) | `houses/KM_Houses.pas:687-695,2203-2212` |
| House **plan / site** (not complete) | **no reveal** | radius 2 (`HOUSE_PLAN_SIGHT`) every 10 ticks, phase `(tick+Owner) mod 10` | `KM_Houses.pas:2336,2352-2361` |
| Teams | `RevealForTeam`: also reveals for every ally for whom `ShareFOW` is set (default True) | same | `hands/KM_HandsCollection.pas:1118-1127`, `hands/KM_Hand.pas:418` |

**[O]** Net effect in the default mode: land, once seen, stays revealed for good with no dimming levels; the explored area grows as units move, with no refresh while they stand still.

## Q2. Mission, game settings

| Topic | Behaviour | Source |
|---|---|---|
| **[O]** Mission command `!CLEAR_UP x y r` (`ctClearUp`) | per hand (current hand): `r` disc around `(x+1,y+1)`, set to 255; `x = 255` reveals the whole map. Also stored as "initial revealers" for first-storehouse placement | `mission/KM_MissionScript_Standard.pas:337-357` |
| **[O]** Initial state | all hands start fully covered; only CLEAR_UP areas plus the sight of starting units and houses are open (their `Create`/activation reveal at load) | same, `KM_Units.pas:1290` |
| **[O]** Script actions | `FogRevealCircle`, `FogCoverCircle`, `FogRevealRect`, `FogCoverRect`, `FogRevealAll`, `FogCoverAll` (per hand); state `FogRevealed(hand,x,y)` = tile revealed (`> 0`) | `scripting/KM_ScriptingActions.pas:2317-2421`, `KM_ScriptingStates.pas:4914` |
| **[O]** Allies | script `PlayerShareFog(h1,h2,bool)`, `PlayerAllianceNFogChange(...,aSyncAllyFog)`; sharing is directional per pair, default True; applies only to allies. `SyncFOW` = per-vertex max of both | `KM_ScriptingActions.pas:457-486,631-654`, `KM_FogOfWar.pas:501-512` |
| **[O]** Start sync | `SyncFogOfWar` after alliances are set in MP **except when loading a save** (so scripts' PlayerShareFog survives) | `game/KM_Game.pas:966-971`, `hands/KM_HandsCollection.pas:1131-1139` |
| **[O]** SET_ALLIANCE | sets only alliance; no fog effect by itself (sync happens in the lines above) | `KM_MissionScript_Standard.pas:702-704` |
| **[O]** Lobby/MP | only one switch: server ini `[Server] DynamicFOW=False`, sent in the game filter, stored in the game params and the save. No per-player or per-map option | `settings/KM_ServerSettings.pas:170,219`, `net/KM_NetTypes.pas:229-244,308,321`, `KM_Game.pas:595,2150` |
| **[O]** Cheat | debug `gicTempRevealMap` -> `P.FogOfWar.RevealEverything`; only with `DEBUG_CHEATS` (and `MULTIPLAYER_CHEATS` in MP) | `game/gip/KM_GameInputProcess.pas:1067-1068` |
| **[O]** Replay / MapEd / spectate | MapEd and replays use `TKMFogOfWarOpen` (always 255) or a chosen hand's fog (`FOWIndex = -1` = open). Replays of single-player start with fog on | `hands/KM_HandSpectator.pas:114-123`, `KM_Game.pas:664`, `Changelog.txt:1131-1132` |
| **[O]** AI | an AI hand has its own fog array like any hand and it is updated the same way. The AI code in `src/ai` has **no** fog reference. Explicitly ignored: AI house placement (`IsComputer or ...`) | `hands/KM_Hand.pas:1096-1100,1903-1917`, `terrain/KM_Terrain.pas:2049` (applies to AI warriors too) |
| **[I]** Save | per hand: marker, animStep, InitialRevealAll, initial revealers, then per row `fRevealedToMax`, `Revelation`, `RenderRevelation`; plus `ShareFOW[]` per hand. Radius cache not saved | `KM_FogOfWar.pas:515-550`, `KM_Hand.pas:1963,1976` |
| **[I]** Update | `fFogOfWar.UpdateState` runs in the hand's `UpdateState` every tick after houses | `KM_Hand.pas:2112-2113` |

## Q3. Simulation queries that use fog

Sim-affecting (all state decisions; **[O]** unless noted):

| Function | What the fog gates | Source |
|---|---|---|
| `TKMTerrain.UnitsHitTestWithinRad` (enemy search of warriors, `:1917`) (`gHands[aPlayer].FogOfWar.CheckTileRevelation(K,I) <> 255 -> skip`) | **a warrior/archer only picks enemies on tiles revealed for his own hand**; comment: archers shoot further than sight, so the check is needed. Done after alliance and visibility checks | `terrain/KM_Terrain.pas:2041-2049` |
| `TKMUnitActionFight.ExecuteValidateOpponent` | a **ranged** unit drops an opponent standing on a tile not 255 for his owner; melee does not | `units/actions/KM_UnitActionFight.pas:195-201` (changelog `:174`) |
| `TKMHand.CanAddHousePlan` / `CanAddFieldPlan` marks | plan allowed only on tiles revealed `> 0`; the first storehouse uses initial revealers (`CheckTileInitialRevelation`: initial disc `dist^2 < r^2`) instead; AI ignores | `hands/KM_Hand.pas:1096-1100,1903-1917` |
| Cursor/UI | road, field, vine, house-plan and erase clicks do nothing on unexplored tiles (`= 0`: plays "can't place" sound); the attack cursor only on revealed tiles; selected group move rejected the same way | `gui/KM_InterfaceGamePlay.pas:3650,3793,3857,3947` |

Local-view only (use `gMySpectator`, **not** deterministic state, must stay out of sim): sounds (fight, army, bow/crossbow draw, tree falling, arrow launch and hit, house work sounds (`houses/KM_Houses.pas:747,2074`, `KM_HouseSwineStable.pas:72`), unit die (`units/tasks/KM_UnitTaskDie.pas:89`), attack house (`KM_UnitTaskAttackHouse.pas:133,195`), idle (`KM_UnitActionStay.pas:73`), script sounds `media/KM_ScriptSound.pas:192`, `terrain/KM_Terrain.pas:3244`, `KM_Projectiles.pas:273,298`). A note in `KM_UnitActionFight.pas:167-172`: RNG is drawn before the fog check so the stream is the same for every viewer.

Rendering and UI: terrain, fences, objects, houses, units (`render/KM_RenderPool.pas:540-1962`), minimap (`minimap/KM_MinimapGame.pas:96`), alerts and beacons (`game/notifications/KM_Alerts.pas:402-405`), team-name labels (`KM_InterfaceGamePlay.pas:4525`, `> 80`). **[I]** Clicking: `HitTestCursor` has no fog check (`hands/KM_HandSpectator.pas:196-210`); fogged units cannot be clicked because the renderer does not draw them (render pick by object id). Inference, not tested.

## Gaps and for the design review

- Sight of the 28 house types (data in `houses.dat` bytes): not extractable with the tools of this slice; our `readHouseDat` (`src/data/src/house_dat.cpp:69`) reads the field, a one-line dump from a `[kam-remake]` test gives the full table. Market = 10 by code.
- Disc distance is measured between vertices, not tile centres; the +1 index shift for CLEAR_UP vs. positions is an artefact of 1-based tile coordinates over a 0-based array (same value centre).
- **Key observable choices for phase 5:** (1) two-state static fog by default (dynamic off, opt-in server setting); (2) reveal on a tile change, not on every tick; (3) house reveal on completion, from every footprint cell; (4) archers see only revealed tiles for themselves, melee do not; (5) fog is per hand and shared with allies; (6) the AI hand has a fog array but code in `src/ai` ignores it, while FindEnemy applies the AI's own array.
