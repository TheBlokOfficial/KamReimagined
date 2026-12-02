# Fog of war as the player sees it (Remake)

Scope: rendering, input and orders, sound and messages. Data model and sight radii are in another report. Paths are in `D:\Projekty\kam_remake_ref` (checkout `c24539f`, `src\`). Tags: **O** = Observable, **I** = Internal. **Not checked against the r16397 vs later changelog** (out of budget); everything below is read from `c24539f`.

## Mode that matters

| Fact | Tag | Source |
|---|---|---|
| Single player uses **static fog**: `DynamicFOW` defaults False, only MP lobby/server sets it (server ini default False) | O | `game/KM_GameParams.pas:130`, `settings/KM_ServerSettings.pas:170`, `game/KM_Game.pas:595` |
| Static: a vertex counts as revealed (255) if value >= `FOG_OF_WAR_MIN`=80, else 0. Revealed stays revealed forever (no "explored but dim" state, no decay) | O | `game/KM_FogOfWar.pas:389-398`, `common/KM_Defaults.pas:531-535` |
| Units/houses reveal with amount 255, so values are only 0 or 255 in SP | I | `units/KM_Units.pas:1290,1749`, `houses/KM_Houses.pas:694` |
| Dynamic (MP only): value >= `ACT`=160 is full; below it scales `(F<<8)/160`; each tile loses `DEC`=12 once per `FOW_PACE`=10 ticks (staggered by `(y*mapX+x+step) mod 10`); a tile just reached 255 skips one decay. Gives pulsing fog that thickens after units leave | O (MP) | `KM_FogOfWar.pas:386-399,553-580`, `KM_Defaults.pas:18` |

## Q1. Rendering

| Layer | Behaviour | Tag | Source |
|---|---|---|---|
| Fog overlay | One pass after all sprites: multiply blend `glBlendFunc(GL_ZERO, GL_SRC_COLOR)` of a 256x1 grey ramp texture; texcoord = raw vertex value/255, so every tile quad is shaded by the 4 corner values | O | `render/KM_RenderTerrain.pas:1052-1076,1103-1124` |
| Ramp | `round(i*1.0625-16)` clamped 0..255, nearest filter: 0 = pure black, 255 = untouched, ~15 and below = black | O | `KM_RenderTerrain.pas:143-150` |
| Edge | In SP values are 0/255 only, so the edge is a one-tile-wide gradient between a black and a revealed vertex (UV interpolation across the quad), not a hard tile edge. No fade-in or animation on reveal in static mode (value jumps to 255 at once) | O | same, plus `KM_FogOfWar.pas:170-182` |
| Black, not dark | Unrevealed = fully black; terrain, objects and houses behind it are not shown (nothing remembered) | O | ramp above |
| Terrain tiles | Tile skipped when all four `RenderRevelation` corners <= 80. RenderRevelation is revealed with radius + 5 (`RENDER_RADIUS_ADD`), so terrain and sprites are drawn in a 5-tile ring beyond sight, then blacked by the overlay (large sprites such as a barracks would otherwise pop) | I | `KM_RenderTerrain.pas:273-278`, `KM_FogOfWar.pas:110-111,207-223` |
| Objects, houses, units, house-site sprites | Skipped when `CheckVerticeRenderRev` <= 80 at the sprite tile; otherwise drawn full colour and darkened by the overlay ("FOW is rendered over the top") | O | `render/KM_RenderPool.pas:572,590,1204,1257,1440` |
| Animation under fog | Dynamic only: map-object animation frozen when tile value <= 128; projectiles not drawn when value <= 128. In static mode projectiles are not culled, only blacked | O | `KM_RenderPool.pas:606-610,658-663,1008-1012` |
| Plans, fences, markers | Terrain overlays and fences drawn before sprites, so also darkened by the overlay. Cursor and construction marker drawn after the overlay (foreground) | O | `KM_RenderPool.pas:320-324,361-362` |
| Rally/flag point and beacon alerts | Two passes: sprite amid the list if revealed (>0), second pass **after** the fog if value < 255, "force to paint even under FOW" so they are visible in fog | O | `KM_RenderPool.pas:534-541,356-359`, `game/notifications/KM_Alerts.pas:385-407` |
| Team-name labels | Drawn only if unit visible and revelation > 80 | O | `gui/KM_InterfaceGamePlay.pas:4525` |
| Draw order | terrain base, overlays/fences/plans, background UI, sorted sprites (objects, houses, units, projectiles, alerts pass 0), **fog multiply**, flags/alerts pass 1, cursor UI | O | `KM_RenderPool.pas:314-362` |
| Minimap | Tile with `CheckTileRevelation = 0` is black `$FF000000`; revealed tile shows owner colour (tile owner, unit flag colour, animals) or terrain colour with light offset `-(255-fow)`. In SP no dimming (fow is 0/255). Owner colours show on any revealed tile | O | `minimap/KM_MinimapGame.pas:96-139` |
| Tile revelation | Tile value = max of its 4 corner vertices; point value bilinear over the 4 vertices; off-map = 0 | I | `KM_FogOfWar.pas:457-498` |

## Q2. Input and orders under fog

Gate used by input: `CheckTileRevelation(cell) > 0` (any corner revealed), so in SP a tile is "known" if any corner is.

| Action | Result under fog | Source |
|---|---|---|
| Road, field, wine, erase: LMB down/drag on unrevealed cell | Silently ignored | `KM_InterfaceGamePlay.pas:3650,3793` |
| LMB up on unrevealed cell in modes erase/road/field/wine/houses | Plays `sfxCantPlace` (non-attenuated, vol 4); no select, no plan. In `cmNone` (select) nothing at all | `KM_InterfaceGamePlay.pas:3947-3952` |
| Cursor in road/field/wine/erase mode over unrevealed tile | Red X sprite | `KM_RenderPool.pas:1660-1664` |
| House plan | `CanAddHousePlan`: terrain check, then every footprint tile must be revealed (>0), else refused; marks show the same forbidden mark as for blocked terrain. First storehouse uses the mission's initial revealers instead. Refusal plays `sfxCantPlace` | `hands/KM_Hand.pas:1086-1100,1896-1917`, `KM_InterfaceGamePlay.pas:4004-4013` |
| Left-click selecting | Unit hit comes from the render-list picker, which returns nothing when value at cursor <= 80, so hidden units cannot be picked. Houses use the tile test but only the revealed-cell branch of `MouseUp` runs. Enemy objects are unselectable anyway (only own/allied) | `KM_RenderPool.pas:1956-1962`, `hands/KM_HandSpectator.pas:196-210,247-264` |
| Cursor shapes | `kmcAttack` only if selected own group, cursor cell revealed (>0) and hit entity is an enemy; info cursor only for own/ally entity; otherwise default | `KM_InterfaceGamePlay.pas:3839-3868` |
| RMB order with a group selected | Order of tests: enemy unit under cursor, enemy house under cursor, else walk (if `CanWalkTo`). **No fog test on any of them** | `KM_InterfaceGamePlay.pas:4098-4121` |
| Minimap click | Not read (out of budget); not verified | - |

### Probing leaks (each is a way to learn what is under fog)

| # | Leak | Why | What the player perceives |
|---|---|---|---|
| L1 | **Hidden enemy house**: RMB with a group selected on an unrevealed tile that holds an enemy house issues `gicArmyAttackHouse` and plays the attack voice | `HitTestCursor` falls back to `gHands.HousesHitTest(cell)`, a pure tile lookup, no fog test (`KM_HandSpectator.pas:203-209`); order sent at `KM_InterfaceGamePlay.pas:4110-4114` | Troops start marching and attack voice plays, where an empty tile would give a walk order |
| L2 | **Hidden house, direction selector**: on RMB down over a house tile `canWalkTo` is False, so the direction arrow does not appear; over an empty walkable tile it does | `KM_InterfaceGamePlay.pas:3668-3697` | Same probe as L1, visible before release |
| L3 | **Terrain passability of unexplored tiles**: the direction selector (and walk order) appears only if `group.CanWalkTo(cell)`; mountains, water, objects, blocked tiles give no arrow and no order, no error sound | `KM_InterfaceGamePlay.pas:3682,4117`, `units/KM_UnitGroup.pas:728-731` | Probing blocked vs free tiles in black areas |
| L4 | **Rally/cut-point reachability**: barracks, town hall and woodcutter RMB uses `RouteCanBeMade` to the clicked tile with no fog test; unreachable plays `sfxCantPlace`, reachable sets the point | `KM_InterfaceGamePlay.pas:4063-4086` | Sound vs flag appearing (flag drawn after the fog, so it is visible) for unexplored tiles |
| L5 | **Walking into fog is not stopped**: ordered march paths through real terrain and unrevealed tiles, so reaching a tile reveals it; no mask on routing | `KM_InterfaceGamePlay.pas:4119` | Not a probe by itself, but L3 gives the pre-check |

Not leaks: hidden enemy units (picker gated, `KM_RenderPool.pas:1962`); attack cursor (gated on cursor cell, `KM_InterfaceGamePlay.pas:3857`, though a house on a cell with any corner revealed but unseen is still just revealed terrain); house placement (fog and terrain refusals are indistinguishable); road/field (silent).

## Q3. Sounds, messages, alerts, panel

| Item | Under fog | Tag | Source |
|---|---|---|---|
| Unit idle/work sounds | Suppressed unless tile value is 255 | O | `units/actions/KM_UnitActionStay.pas:73` |
| Battle cry, fight sounds | Suppressed unless 255 | O | `units/actions/KM_UnitActionFight.pas:170-175` |
| Unit death voice | Suppressed unless 255 | O | `units/tasks/KM_UnitTaskDie.pas:87-92` |
| Attack-house sounds (aim, melee) | Suppressed unless 255 | O | `units/tasks/KM_UnitTaskAttackHouse.pas:133,195` |
| Projectile launch / hit sound | Suppressed unless 255 at start tile / target point | O | `KM_Projectiles.pas:273,298` |
| House work sounds, house destroy sound | Suppressed unless 255 | O | `houses/KM_Houses.pas:747,2074`, `houses/KM_HouseSwineStable.pas:72` |
| Script sounds with location | Played only if revelation > 0 (flag-dependent) | O | `media/KM_ScriptSound.pas:192` |
| Sound player itself | No fog test; every caller gates. UI sounds (`sfxCantPlace`, order voices) play regardless (L1, L4) | I | `media/KM_Sound.pas:404-460` |
| Why gated | Sound is per-player so it must not use the sim RNG ("sound playback depends on FOW") | I | `KM_UnitActionFight.pas:171` |
| Ranged units ignore opponents on tiles with value != 255 | AI/auto-target rule, tile-based | O | `KM_UnitActionFight.pas:198-200` |
| Messages (hungry troop, unmanned house, etc.) | Own-hand events only; no fog gate; horn `sfxMessageNotice` on every new message of the own hand (rate-limited in the player) | O | `game/KM_Game.pas:1696-1707`, `media/KM_Sound.pas:408-418`, `units/KM_UnitGroup.pas:2000` |
| Alerts/beacons | Drawn if revealed (pass 0) and again over the fog when value < 255 (pass 1) | O | `KM_Alerts.pas:397-407` |
| Selected object walks into fog | No fog test found in selection, unit panel or house panel code. Own units reveal their own tile so own selection never enters fog; allied selection is covered by shared fog (`SyncFogOfWar`, `hands/KM_HandsCollection.pas:1131-1140`). Panel code was not read in full | O (partial) | grep of `gui\` shows fog tests only at `KM_InterfaceGamePlay.pas:3650,3793,3857,3947,4525` |

## Gaps (not verified)

- Changelog entries after r16397 touching fog (checkout `c24539f` vs release).
- Minimap click handling under fog, and the minimap refresh cadence.
- Whether `Revelation` can hold non-0/255 values in SP (script `FogRevealCircle` and `!SET_...` use amount 255: `scripting/KM_ScriptingActions.pas:2323`, `mission/KM_MissionScript_Standard.pas:354`, so apparently not).
- Panel reaction in the allied-selection case.
