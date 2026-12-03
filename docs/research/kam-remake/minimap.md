# Remake minimap and tile ownership

Quick research, session 146, Remake r16397 reference copy `c24539f`. Paths under `kam_remake_ref\src`. Not yet
covered: the view rectangle drawing (`KM_ControlsMinimapView.pas:116,233`), right click, `FindCornField`.

**Rendering.** One pixel per tile in an RGBA array, uploaded to a power-of-two texture (Internal;
`minimap\KM_Minimap.pas:23-25`, `controls\KM_ControlsMinimapView.pas:126-145`). Panel 176×176 at (10,10) of the main
panel (Observable; `gui\KM_InterfaceGamePlay.pas:850`). Aspect kept: the longer axis fills the panel, the shorter is
scaled and centred, non-integer stretch (Observable; `KM_ControlsMinimapView.pas:97-113`). Updated every 10 ticks and
on fog, spectator or colour-mode change (Observable; `KM_InterfaceGamePlay.pas:4269-4271,1851,1945`).

**What it draws** (Observable; `minimap\KM_MinimapGame.pas:96-139`), by priority:

| # | Tile | Colour |
|---|---|---|
| 1 | Owned tile (house, road), not a corn or wine field | owner's flag colour |
| 2 | Owned road with a non-animal unit on it | unit owner's colour |
| 3 | Unit | animal: its minimap colour; other: owner's colour |
| 4 | Else | terrain `MainColor` of the base tile |

Corn and wine fields are deliberately not drawn (:112-114). Fog value 0 is black; otherwise the colour is darkened by
fog and light (:96-101,130-138). `GameFlagColor` can show own/ally/enemy colours instead (`hands\KM_Hand.pas:1020-1033`).
Left click or drag moves the view centre to the tile, clamped to the map (`KM_ControlsMinimapView.pas:154-198`).

**Player colours.** 26 entries in `common\KM_Defaults.pas:913-941`; grey-ish ones: Grey `#838383`, Light brown
`#906666`, White, Black `#1B1B1B`. Multiplayer teams use Red, Orange, Yellow, Neon green, Sky blue, Pink (:944-951).

**Tile ownership.** `TileOwner` (`terrain\KM_TerrainTypes.pas:116`) has no gameplay reader: winemakers search fields by
radius, type, age, lock and route only (`KM_Terrain.pas:2452-2488`; corn by inference), road and field placement has no
owner term (:4852-4863), walking and AI ignore it. It is read for the minimap, editor overlays, field counts saved by
the editor, mission save, hand deletion (removes its roads and fields, :2353-2388) and script queries
(`KM_ScriptingStates.pas:3703-3745`). Our `sim` stores no owner on finished roads or fields; only plans carry a hand.
