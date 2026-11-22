# Płoty pól i winnic

Status: **odłożone** do budowy pól przez robotnika (ustalone w sesji 17, uzupełnione w sesji 20). Brak widoczny dla
gracza: pola i winnice z misji nie mają płotu, bo nie ma go ani w `sim`, ani w renderze, a `GUI.rxx` nie jest
importowany. Wznowienie: [raport sesji 26](../archive/sessions/2026-10/2026-10-23-ui-u6b.md), „Następne sesje” pkt 3.

## Zachowanie Remake'a

- Płot nie jest zapisany w mapie ani w stanie gry, tylko wyliczany z pól przy każdej zmianie kafla. Rodzaj płotu:
  pszenica, winnica albo plac budowy. Bok kafla dostaje płot, gdy sąsiad nie jest polem tego samego rodzaju
  (`KM_Terrain.pas:5007-5048`).
- Sprite'y z `GUI.rxx`: pszenica 461/465, winnica 462/466; przy budowie domu deski 463/467 i sznurek planu 105/117.
- Rysowanie po wysokości krawędzi kafla (`KM_RenderTerrain.pas:1341`), po nakładkach terenu.
- Research: [tile-overlays.md](../research/kam-remake/tile-overlays.md) pkt 7 i ustalenie o płotkach,
  [terrain-render-layers.md](../research/kam-remake/terrain-render-layers.md).

## Projekt wycinka

- Import sprite'ów płotów z `GUI.rxx` ([ADR-0003](../decisions/0003-asset-pipeline.md)); numery sprite'ów w
  `assets_src/terrain/fences.json`.
- Klasyfikator rodzaju i maski boków płotu jako czysta funkcja z terenu. Rozpoznawanie pól już jest: `isField`
  w `src/game/src/mission_terrain.cpp`, `cropField` w `passability.hpp` (bez rozróżnienia pszenicy i winnicy).
- Rysowanie w renderze jako warstwa między terenem a sprite'ami świata (`application.cpp:641-642`), wysokość
  z `spriteLiftAt`.
- Szacunek: ok. 300 linii produkcyjnych w dwóch wycinkach, bez ADR-u; wygląd ocenia użytkownik.

## Dlaczego odłożone

- `sim` nie zna rodzaju pola. Pszenicę od winnicy odróżnia dziś tylko `game` (`OriginalMap.look`, `TileLook.baseTile`
  z flagami `TileDefinition.corn/.wine` w `data`), a `sim::TerrainView` nie ma id kafla. Płot liczony teraz w `render`
  z listy startowej trzeba by przepisać, gdy pola zmienią się w grze.
- Budowa dróg, pól i winnic przez robotnika (plan na kafelku, robotnik buduje) jeszcze nie istnieje; dziś wszystkie
  pochodzą z importu misji. Gdy dojdzie, ta sama warstwa płotów rysuje plac budowy i plan.

## Otwarty research

`RenderFence` (`KM_RenderTerrain.pas:864-887`, `:1341`): który sprite (461/465, 462/466) na który bok, kotwica
i wysokość końców krawędzi. Bez tego rysowanie nie ruszy.
