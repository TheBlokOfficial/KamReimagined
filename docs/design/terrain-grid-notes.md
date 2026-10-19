# Siatka terenu: przekątna kafla, rogi mapy, układ współrzędnych

Notatka do decyzji (sesja 6). Odstępstwa widoczne dla gracza: [deviations.md](deviations.md). Wygląd i wyliczanie z rogów: [ADR-0006](../decisions/0006-terrain-appearance.md).
„Remake” = KaM Remake (ścieżki `src/...` w jego repozytorium), „u nas” = `src/` tego repozytorium.

## a) Przekątna kafla

| | Remake | U nas |
|---|---|---|
| Wierzchołki quada | NW, SW, SE, NE | `kCorners` w shaderze |
| Trójkąty | NW–SW–SE, NW–NE–SE | NW–NE–SW, NE–SE–SW |
| Przekątna | NW–SE | NE–SW |

Źródła:
- Remake: `src/render/KM_RenderTerrain.pas:431-442` (indeksy `(0,1,2)`, `(0,3,2)`).
- U nas: `src/render/src/terrain_shaders.hpp:49` (`kCorners`), `:76-80` (`main`); picking `src/render/src/terrain_picking.cpp:58-59`.
- Wysokość dla jednostek w Remake'u jest dwuliniowa: `src/terrain/KM_Terrain.pas:5153-5167`.

Skutki:
- Geometria: kafel o czterech różnych wysokościach zgina się wzdłuż innej przekątnej, więc grzbiety, doliny i sylwetki wzgórz mają inny kształt. To jedyna widoczna różnica.
- Rozgrywka: nie zależy od przekątnej, bo wysokość dla jednostek w Remake'u jest dwuliniowa (jw.).
- Światło: nie zależy od siatki, bo jest dwuliniowe per teksel ([deviations.md #8](deviations.md)).
- Alfa rogów warstw: liczona w trójkątach NW–SE niezależnie od siatki ([ADR-0006](../decisions/0006-terrain-appearance.md) pkt 6).
- Picking: musi używać tego samego podziału quada co shader.

**Decyzja:** przekątna kafla zostanie zmieniona na NW–SE jak w oryginale w sesji 7 (decyzja przyjęta). Naprawa niezamierzonej niezgodności; koszt niski (kolejność wierzchołków w shaderze, picking, testy). Bez wpływu na rogi mapy (część b).

## b) Zaciemnienie rogów mapy

- Remake: wierzchołki z `X=1`, `Y=1`, `X=MapX`, `Y=MapY` mają światło −1 (`src/terrain/KM_Terrain.pas:4551-4576`, opis w [research terrain.md §4](../research/kam-remake/terrain.md)).
- U nas: brzeg to wierzchołki `x∈{0,W}`, `y∈{0,H}` ([terrain-appearance review, E11](../design/reviews/terrain-appearance.md)); światło dwuliniowe per teksel.
- Efekt: u nas cztery rogi są jednakowo zaciemnione. Remake w kaflach prawym górnym i lewym dolnym maluje cały trójkąt na czarno, bo wszystkie jego wierzchołki leżą na brzegu.
- Opis odstępstwa: [deviations.md #8](deviations.md).

**Decyzja:** zostaje nasze zaciemnienie, per teksel, jednakowe we wszystkich czterech rogach, objęte [#8](deviations.md) (decyzja użytkownika, sesja 6). Zmiana przekątnej tego nie zmienia.

## c) Początek układu współrzędnych

| | Remake / oryginał | U nas |
|---|---|---|
| Indeksy kafli | `Land[Y,X]`, 1-based, (1,1) w lewym górnym rogu (`src/terrain/KM_TerrainTypes.pas:89-131`) | (0,0) w lewym górnym rogu |
| Plik `.map` | wiersz po wierszu, od góry (`src/terrain/KM_Terrain.pas:507-509`, [map-file.md §2](../research/kam-remake/map-file.md)) | zgodnie z czytnikiem `.map` |
| Skrypty misji, narzędzia | liczone od lewego górnego (np. `SET_HOUSE x y`) | wzory z researchu przenosimy 1:1 |
| Ekran | — | y rośnie w dół; wysokość podnosi wierzchołek w górę ekranu; rysowanie od górnych wierszy |

Dziś gracz nie widzi współrzędnych nigdzie.

Opcje:
1. **Odwrócenie wewnętrzne** (Y od dołu): koszt w każdym imporcie map i skryptów oraz w każdym wzorze z researchu, ryzyko błędów, zero wartości dla gracza.
2. **Tylko wyświetlanie** (edytor, debug): tanie, ale to odstępstwo widoczne dla gracza (D3, [workflow.md §2](../workflow.md)) i niezgodność ze skryptami i narzędziami Remake'a.

**Decyzja:** zostaje lewy górny róg, także w wyświetlaniu. Temat zamknięty (decyzja użytkownika, sesja 6).
