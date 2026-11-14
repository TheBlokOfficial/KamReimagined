# Barracks rally point flag (G4 slice 18)

Source: Remake r16397, `D:\Projekty\kam_remake_ref\src`. Changelog check: the file's newest block is r16397 (`Changelog.txt:24`), so nothing here is touched by a later entry. History only: rally point added in an old release (`Changelog.txt:1926`), flag not drawn under FOW fixed (`:1425`), flag-point actions/script event (`:209`). I = Internal, O = Observable.

## 1. Drawing

| Aspect | Finding | Tag | Source |
|---|---|---|---|
| Sprite | RX library `rxGui`, index 249 for Barracks (and TownHall); woodcutter uses 660. Single static sprite, no animation frames | O | `res/KM_ResHouses.pas:674-683`; `render/KM_RenderPool.pas:693,1457` |
| Team colour | Hand's `GameFlagColor` passed as flag colour | O | `KM_RenderPool.pas:560` |
| When | Only while the selected object is a `TKMHouseWFlagPoint` (barracks selected via `gMySpectator.Selected`). Nothing otherwise | O | `KM_RenderPool.pas:555-556` |
| Only when set | Drawn only if `IsFlagPointSet` = flag point differs from `PointBelowEntrance` | O | `KM_RenderPool.pas:559`; `houses/KM_Houses.pas:2576-2579` |
| Own hand only | Colour taken from `house.Owner`, no own-hand check in the draw code; ally/spectator selection not verified here | I (unverified) | `KM_RenderPool.pas:560` |
| Anchor | Tile centre: point `(X-0.5, Y-0.5)` in tile coords, plus sprite pivot X/Y divided by `CELL_SIZE_PX` (pivot Y added as downward offset, terrain height at that point). The pivot values come from the RX data, not code | O | `KM_RenderPool.pas:531,690-691` |
| Connector | Yes: a dotted line from the house entrance `(Entrance.X-0.5, Entrance.Y-0.5)` to the flag point, in the flag colour, stipple pattern `$F0F0` (factor 2), no end dots (`aDots=False`). Drawn in the first pass only | O | `KM_RenderPool.pas:523-526,537`; `render/KM_RenderAux.pas:250-263` |
| Render order | Two passes. Pass 1 (before units/houses, in the sorted render list as an "alert"-style sprite at the flag tile, plus the line): `PaintFlagPoints(True)` before `gHands.Paint`. Pass 2 (after FOW): sprite redrawn only if the point is not fully fogged (`CheckRevelation < FOG_OF_WAR_MAX`), forced so it shows through FOW | I | `KM_RenderPool.pas:336-359,534-541` |
| Cursor preview | MapEd only (`RenderForegroundUI_Markers`), immediate render on cursor tile | I (out of scope) | `KM_RenderPool.pas:1509` |

## 2. Right-click rule

Two entry points issue the same command `gicHouseBarracksRally` with the clicked tile `P` as (X,Y).

| Entry | Condition | Route start tried | Source |
|---|---|---|---|
| Map right-click (`mbRight`) | Barracks (or TownHall/Woodcutters) is selected, not placing a beacon, UI mode SP or MP (not replay/spectate), game not lost in MP. Runs after "cancel build" and "cancel join" checks; ends with `Exit`, so a selected house never also orders a group | tile below entrance, else its left, else its right: `RouteCanBeMade(.., P, tpWalk, 0)` for each (OR) | `gui/KM_InterfaceGamePlay.pas:4050-4087` |
| Minimap right-click | same selection and mode conditions | below entrance only | `KM_InterfaceGamePlay.pas:766-783` |

- Success: command sent, no sound, no cursor change at this point. O. `:4075-4082`
- Failure: `gSoundPlayer.Play(sfxCantPlace, P, False, 4)` at the clicked tile. O. `:4085`
- Click target (unit, house, other): not examined. The rule only uses the tile `P` and passability of a route; the barracks branch comes before any unit/house targeting and exits. O. `:4063-4087`
- Command execution: `FlagPoint := KMPoint(X,Y)` on the house (`game/gip/KM_GameInputProcess.pas:1044`); the setter snaps via `GetValidPoint` (`KM_Houses.pas:2582-2587`).
- Snap (`GetValidPoint`, `KM_Houses.pas:2609-2636`): start is below-entrance; if it is not walkable, choose left or right (random if both, uses the sim RNG); none walkable gives `(0,0)`. Then `gTerrain.GetPassablePointWithinSegment(start, clicked, tpWalk, MaxDistanceToPoint)`; for barracks distance limit is unlimited (-1) (`:2603-2606`). So an unreachable-but-route-valid click is moved to a nearby passable point. I.
- Validation on house load/reposition: `ValidateFlagPoint` re-snaps; if point was not set, resets it to below entrance (`KM_Houses.pas:793-817`). I.

## 3. Unset / clear

- Default: `fFlagPoint := PointBelowEntrance` at creation (`KM_Houses.pas:2554`). "Unset" is not a flag, it is the equality `flag = PointBelowEntrance` (`:2576-2579`). I.
- Right-clicking the tile below the entrance sets flag = that tile, i.e. unset (flag stops drawing, units go to default exit). Clicking the barracks tile itself: route start is the tile below entrance, clicked tile is the house (not walkable); `RouteCanBeMade` to a non-walkable target is expected to fail, giving sfxCantPlace. The failing result was inferred from the call, not verified in the terrain code. O.
- No dedicated clear command or button found (grep of `gicHouseBarracksRally` shows only the two click sites and the script/MapEd setters). The only way to clear is clicking the tile below the entrance. O.
- If the below-entrance tile is blocked, a "cleared" point snaps to left/right, which is not equal to `PointBelowEntrance`, so `IsFlagPointSet` becomes true (edge case). I. `KM_Houses.pas:2614-2635`

## Open for the spec

- Exact pixel pivot of sprite 249 is in the RX data (importer/atlas), not in code.
- Whether allies' or spectators' selected barracks show the flag: not checked.
