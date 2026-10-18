# KaM Remake: teren (odpowiedzi do ADR-0004)

Ścieżki `src/...` dotyczą repo referencyjnego (r16397). Formaty plików: [data-formats.md](data-formats.md) §4. Tick = 10 Hz ([simulation.md](simulation.md)).

## 1. Komórka logiczna: kafel, nie wierzchołek

| Fakt | Źródło |
|---|---|
| Jedna tablica `Land[Y,X]` (1-based) trzyma wszystko: kafle, `Height`, `Obj`, `IsUnit`, `Passability`. Brak osobnej siatki wierzchołków. | `terrain/KM_TerrainTypes.pas:89-131,153` |
| Kafel (X,Y) rysuje się jako kwadrat `x∈[X-1,X]`, `y∈[Y-1,Y]`. Jego rogi mają wysokości z `Land[Y,X]` (lewy górny), `[Y,X+1]`, `[Y+1,X+1]`, `[Y+1,X]`. Wysokość `Land[Y,X]` jest więc w lewym górnym rogu kafla (X,Y). | `render/KM_RenderTerrain.pas:527-530` |
| Jednostka na kaflu (X,Y) jest rysowana w `(X-0.5, Y-0.4)`, czyli przy środku kwadratu kafla. Pozycja logiczna to `fPositionRound` (kafel). | `res/KM_ResUnits.pas:188-189`, `render/KM_RenderPool.pas:1741` |
| Zasięg: kafle `1..MapX-1`, wierzchołki `1..MapX` (jeden więcej). | `terrain/KM_Terrain.pas:1137-1141,1174-1177` |
| „Wierzchołkowe" są tylko: wysokość, światło, `IsVertexUnit` (blokada przekątnej między 4 kaflami: NW-SE lub NE-SW), `tpElevate`, `tpFactor`. | `KM_TerrainTypes.pas:20-29`, `KM_Terrain.pas:3846-3862` |

**Wniosek dla ADR:** założenie z `terrain.md` („jednostki i obiekty stoją na wierzchołkach") nie zgadza się z kodem Remake'a. Logika to siatka N×N kafli. Wysokość leży w siatce (N+1)². Wygląd z 4 rogów istnieje tylko w edytorze (p. 3).
Obserwację ze screenów („obiekty na wierzchołkach") tłumaczy to, że sprite'y obiektów kotwiczą się względem lewego górnego rogu kafla (`pX = X-1`, `RenderPool.pas:616-619`). Zakotwiczenie wynika z pivotów w RX (unverified).

### Przechodniość: `UpdatePassability` (`KM_Terrain.pas:3752-3863`)
Liczona per kafel, zbiór flag (`tpWalk, tpWalkRoad, tpBuild, ...`, `common/KM_Defaults.pas:558-573`).

| Flaga | Warunek |
|---|---|
| `tpWalk` | kafel `Walkable` (reguła rogów niżej) **i** obiekt nie ma `AllBlocked` **i** `CheckHeightPass(hpWalking)` **i** `TileLock ∈ {none, fenced, fieldwork, roadwork}` |
| `tpWalkRoad` | `tpWalk` **i** `TileOverlay = toRoad` |
| `tpBuildNoObj` | `Roadable` (tryb ścisły) **i** nie pole zboża/winnicy **i** `TileLock = none` **i** kafel nie na brzegu mapy (`TileInMapCoords(…,1)`) **i** `CheckHeightPass(hpBuilding)` |
| `tpBuild` | `tpBuildNoObj` **i** brak domów w sąsiedztwie 3×3 (`tlFenced/Digged/House`) **i** (brak obiektu lub `CanBeRemoved`) |
| `tpMakeRoads` | `Roadable` **i** brak `AllBlocked` **i** `TileLock = none` **i** brak drogi **i** `hpWalking` |
| `tpFish` / `tpCrab` / `tpWolf` | flaga `Water` / `Sand` / `Soil` kafla (+ analogiczne warunki jak `tpWalk` dla krab i wilk) |
| `tpWorker` | jak `tpWalk`, ale też na placu budowy (`TileLock <> tlHouse`) |
| `tpFactor` | żaden z 4 rodzajów wokół wierzchołka nie jest z {Iron, IronMount, Gold, GoldMount, Lava, Abyss, Custom} |
| `tpElevate` | brak domu (`tlHouse`) na 4 kaflach wokół wierzchołka |

**Reguła rogów (`TileHasParameter`, `:1547-1585`).** Kafel bez warstw używa flag swojego ID z `tiles.json`. Kafel z warstwami (maski) liczy rogi, a każdy róg testuje flagę dla `BASE_TERRAIN[rodzaj]`.
- Gdy któryś róg to Lava lub Abyss, wynik jest `false`.
- `Roadable` dodatkowo odrzuca GrassyWater, Swamp, Ice, Water i FastWater.
- Kafel ma flagę przy ≥3 rogach. `Walkable` przyjmuje też 2 rogi, jeśli warstwa bazowa ma flagę.

**Wysokość (`CheckHeightPass`, `:4866-4919`).** Różnice 4 wysokości rogów kafla muszą być `< próg`:
- progi: chód 25, dom 18, kopalnia 25;
- krawędź 4↔2 (prawa) i przekątna 3↔2 mają próg ×2;
- komentarz w kodzie: wzór ma odpowiadać KaM, a mapy blokują „pustym obiektem" (`OBJ_BLOCK=61`).

**Przekątne:** `CanWalkDiagonally` sprawdza `DiagonalBlocked` obiektu na jednym z 2 kafli krawędzi, zależnie od kierunku (`:2150-2169`).

## 2. Etykiety debugu

| Element | Znaczenie | Źródło |
|---|---|---|
| `37-0-C-8` | `Terrain` bazowej warstwy `-` `Rotation` `[-C]` `-` `BlendingLvl`. | `render/KM_RenderGameAux.pas:57-63` |
| `C` | `IsCustom`: kafel postawiony ręcznie z palety (`EditTile`, `RotateTile`). Pędzel go czyści (`BrushTerrainTile`). Chroni kafel przed przebudową, o ile nie włączono „zastąp ręczne". | `KM_TerrainPainter.pas:431,695,1707-1711,2236` |
| ostatnia liczba | `BlendingLvl` 0..15, domyślnie 8 (`(15+1) div 2`). Steruje alfą rogów niewłasnych warstwy: `1 - lvl/15` (8 daje ≈0,47). Rogi własne mają alfę 1. | `common/KM_Defaults.pas:363-364`, `KM_RenderTerrain.pas:545-577` |
| liczby w rogach (0/34/35/215) | `BASE_TERRAIN[rodzaj]`, czyli ID kafla-reprezentanta rodzaju. 0=Grass, 34=GrassDirt, 35=Dirt, 215=CobbleStone. Rodzaj rogu to `TerKinds[(róg+4-rotacja) mod 4]` kafla. | `res/KM_ResTilesetTypes.pas:120-121`, `KM_Terrain.pas:1834`, `RenderGameAux.pas:104-115` |
| czerwone `C` (tryb ter-kinds) | `tkCustom` w wierzchołkowym `LandTerKind`. | `RenderGameAux.pas:85-94` |

Dla kafla z warstwami debug pisze dodatkowe linie `BASE_TERRAIN[rodzaj]*rotacja` (kolory per warstwa).
`tkCustom` i `tkGrass` mają to samo ID reprezentanta (0), więc sama liczba 0 jest niejednoznaczna.

## 3. Dual-grid już istnieje, ale tylko w edytorze

Edytor trzyma **jeden rodzaj na wierzchołek** (`LandTerKind[Y,X].TerKind`). Kafel (X,Y) powstaje z wierzchołków A=(X,Y), B=(X+1,Y), C=(X,Y+1), D=(X+1,Y+1) (`KM_TerrainPainter.pas:679-775`). Gra zapisuje tylko kafle, a `LandTerKind` odtwarza z nich `GenerateAddnData`.

**Algorytm `RebuildTile` (`:697-775`):**
1. Liczy układ rogów (`nodes`). 1..3 to liczba rogów rodzaju o wyższym indeksie enuma (1=róg, 2=połowa, 3=trzy rogi). 4 to kafel jednolity. 5/6 to przekątne `\` i `/`.
2. Szuka kafla w tabeli `Combo[wyższy, niższy, 1..3]` (`:140-171`). Wartość ujemna oznacza obrót o 180°. Lawa dostaje dodatkowo +90°.
3. Przekątne (A=D lub B=C) są spłaszczane do wariantu „3 rogi", więc inny róg jest tracony.
4. Kafel jednolity dostaje losowy wariant z `RandomTiling` (wagi: Grass 15 wariantów, dla reszty ~1/6 szansy na wariant inny niż główny) i losową rotację 0..3 (`:177-207,755-759`).
5. Brak wpisu w `Combo` oznacza `found=False`. Wtedy kafel zostaje bez zmian albo (przy pędzlu maski) przejście rysują warstwy (p. niżej).

**Pokrycie `Combo`.** Z odczytu tabeli ok. 60 par z 406 możliwych ma dedykowane kafle (liczba przybliżona, unverified). Każda para ma 3 kafle: 1 róg, połowa, 3 rogi. Zakresy ID: 0..255 oryginał, 256..596 dodane przez Remake (`res/KM_ResTileset.pas:412`, `TILES_CNT=597`).

| Grupa | Pary z kaflami (rząd = rodzaj wyższy) |
|---|---|
| Trawy/piach | Grass↔{Moss(brak „3 rogi"), PaleGrass, CoastSand, GrassSand1, GrassSand3, GrassDirt, Dirt, GrassyWater, Swamp}; łańcuch GS1↔GS2↔GS3, CoastSand↔{GS2,GS3,Sand,Dirt}, Sand↔{GS2,GS3}; GrassDirt↔{PaleGrass,Dirt}; Dirt↔Cobble (bez „3 rogi") |
| Śnieg/lód | Snow↔{Ice,SnowOnDirt,DeepSnow}; SnowOnGrass↔{Grass,SnowOnDirt,Dirt*}; SnowOnDirt↔Dirt |
| Kamień/góry | Stone↔{Grass,CoastSand,Sand,Dirt,Snow,SnowOnDirt}; Gold/IronMount↔{Grass,CoastSand,GS2,GrassDirt,Dirt,SnowOnDirt,Snow,Stone}; Gold↔IronMount; Abyss↔{GoldMount,IronMount}; Lava↔{GoldMount,IronMount} |
| Rudy | Gold/Iron↔{Stone, góra, Iron↔Gold}; Coal i Gravel używają kafli sąsiednich rodzajów (kopie wpisów, wiersze Gravel/Coal) |
| Woda | Water/FastWater↔{Grass,CoastSand,GS2,Dirt,Cobble,GrassyWater,Ice,Stone,GoldMount,IronMount,Abyss}; Water↔FastWater |

`*` = wpis zapożyczony z innej pary (SnowOnDirt↔Dirt).

**Czego nie ma:**
- układu naprzemiennego (A B / B A);
- kafla z 3 rodzajami — wyjątek: blok 357..596 (góra + 2 rodzaje nizinne: Grass/Dirt/CoastSand/SnowOnDirt). Użycia w `Combo` nie znalazłem (unverified);
- większości par poza listą, np. Grass↔Sand/Snow/Ice, Water↔Snow/Lava, Lava↔cokolwiek poza górami.

**Fallback na warstwy (`GetMaskType`, `:905-1143`).** Gdy `Combo` nie pokrywa układu, kafel składa się z maks. 4 warstw:
- `TKMTileMaskType` ma 8 wartości (bez maski, 2Straight, 2Diagonal, 2Corner, 2Opposite, 3Straight, 3Opposite, 4Square), `res/KM_ResTilesetTypes.pas:15-35`;
- warstw odpowiednio 1,2,2,2,2,3,3,4 (`:126-127`);
- kolejność rodzajów wyznacza `TER_KIND_ORDER` (`:111-118`). Water/GrassyWater/FastWater zawsze w warstwie bazowej, bo animowane;
- każdy kafel warstwy to sprite wygenerowany (`BASE_TERRAIN[rodzaj]` AND maska, `GenerateTerrainTransitions`) z jedną z 5 masek: Soft1..3, Straight, Gradient;
- `TERRAIN_EQUALITY_PAIRS` (Water=FastWater, SnowOnGrass=SnowOnDirt) nie liczą się jako kolizja (`:210-218`).

**Konwersja kafle → wierzchołki (`GenerateAddnData`, `:1820-2005`).** Remake nie głosuje. Każdy kafel ustawia 4 wierzchołki z „dokładnością", a wyższa dokładność nadpisuje niższą:

| Dokładność | Źródło |
|---|---|
| 5 | kafle specjalne (wodospady, mosty), pozostają `tkCustom` |
| 4 | główny kafel rodzaju (`Combo[T,T,1]`) |
| 3 | kafel z `RandomTiling` (także „inna woda") |
| 2 | kafel krawędziowy z `Combo` (1/2/3 rogi, z rotacją) |
| 1 | losowe kafle Coal |

Reszta zostaje `tkCustom`. Wyjątki: Stone nigdy nie jest nadpisywany przez Grass, a Grass+Stone daje dokładność 5. Dla dual-grid to gotowa recepta konwersji map. Raport niejednoznaczności trzeba dodać samemu.

## 4. Wysokość, oświetlenie, cienie

Wartości liczone w `TKMTerrain.UpdateLighting(X,Y)` (`KM_Terrain.pas:4551-4576`), per wierzchołek (indeks = lewy górny róg kafla):

```
if X=1 or Y=1 or X=MapX or Y=MapY:  Light = -1                    // brzeg mapy do czerni
else
  s = clamp( (H[Y,X] - (H[Y+1,X] + H[Y,X-1]) / 2) / 22 , -1, 1)  // 22 ≈ 1.33*16
  if kafel bazowy ma flagę Water:  s = clamp(s*1.3 + 0.1, -1, 1)   // WATER_LIGHT_MULTIPLIER=1.3
  Light = s
```
`H` to `RenderHeight` (`HEIGHT_DEFAULT=30` w trybie „płaski teren", `KM_TerrainTypes.pas:311-317`).
Źródło światła to więc kierunek lewy-dół: wierzchołek wyższy od średniej sąsiadów S i W jest jasny, a niższy ciemny.

**Rysowanie (`KM_RenderTerrain.pas:905-1048`, kolejność `:1251-1261`):** kafle → animacje → warstwy → nakładki → światło → cień.
- Tekstura `fTextG` to gradient 256×1: `G[i] = clamp(round(i*1.0625 - 16), 0, 255)`, szary, nearest, clamp (`:147-150`). Oryginał KaM miał 0..255, Remake „wygładził".
- Światło: koordynata tekstury = `Light` (interpolowana po kwadracie). Blend `(DST_COLOR, ONE)`, czyli `out = dst * (1 + G(L))`. Dla L≤0 koordynata jest ujemna (clamp), więc G=0 i nic się nie dzieje.
- Cień: koordynata = `-Light`. Blend `(ZERO, ONE_MINUS_SRC_COLOR)`, czyli `out = dst * (1 - G(-L))`. Dla L=-1 powstaje czerń.
- Mnożnik jasności ≈ `1 + max(0, 1.0625·L - 0.0625)` dla L>0 (do ×2) i `1 - max(0, 1.0625·|L| - 0.0625)` dla L<0.
- Mgła wojny: osobny przebieg (`:1052-1128`).

**Przesunięcie Y.** Ekran: `y = tileY − H / CELL_HEIGHT_DIV`, gdzie `CELL_HEIGHT_DIV = 33.333` (`common/KM_Defaults.pas:14`). 1 jednostka wysokości to 1,2 px przy kaflu 40 px (`CELL_SIZE_PX`). Dla sprite'ów (drzewa, jednostki) wysokość jest interpolowana dwuliniowo z 4 wierzchołków: `HeightAt/RenderHeightAt` (`KM_Terrain.pas:5153-5186`).

## 5. Woda, lawa, animacje

- Animację definiuje `AnimLayers` w `tiles.json`: `Frames` (ticków na klatkę) i lista sprite'ów. Klatka = `Anims[(AnimStep div Frames) mod n] - 1` (`KM_ResTilesetTypes.pas:308-319`).
- `AnimStep` to licznik terenu, +1 na tick, czyli 10/s (`KM_Terrain.pas:5431`). Faza jest **globalna**, bez offsetu per kafel.
- Animacja to **osobny sprite nałożony na kafel bazowy** z tą samą rotacją (`KM_RenderTerrain.pas:776-792`). Nie jest renderowana pod mgłą (`> FOG_OF_WAR_ACT`, `:494,778`). Ścieżka VBO sprawdza też rodzaje warstw (`:323-373`).
- Każdy kafel przejścia z wodą ma własną 8-klatkową animację z brzegiem (np. 105-107, 114-127, 241-243), więc brzegi „falują" bez blendowania.

| Typ | Kafle (przykłady) | Pętla |
|---|---|---|
| Woda, przybrzeże, wodospad-woda | 48, 105-127, 142-143, 192-244 (m.in. 192/193/194/200 współdzielą sprite'y 5230-5237) | 8 klatek × 1 tick = 0,8 s |
| Lód | 4, 10, 12, 22, 23, 44, 264-265 | 8 × 1 tick |
| Bagno | 40-43, 91-92 | 3 klatki × 8 ticków = 2,4 s |
| Lawa (przejście z górą) | 15 | 3 × 8 ticków |
| Wodospady/mosty (custom) | 216-219, 224-233 | druga warstwa 5 klatek × 1 tick; dwie warstwy naraz |

Czysta lawa (kafel 7) nie ma `AnimLayers`. Woda z bagnem (kafel 196) łączy warstwę 8×1 i 3×8 (`tiles.json`, kafle 196, 230).

## 6. Co skaluje się źle z rozmiarem mapy (wnioski z kodu, inference)

`MAX_MAP_SIZE = 256` (`common/KM_Defaults.pas:11`). Dużo struktur to **statyczne tablice max-size**, więc zmiana limitu to zmiana wszystkich.

| Obszar | Zachowanie | Skala |
|---|---|---|
| Pamięć | `fLand`, `fLandExt` jako `array[1..256,1..256]` inline (`KM_Terrain.pas:17-18`); FOW `fRevealedRadius` 256² na gracza (`KM_FogOfWar.pas:38`); bufory VBO na `MAX_RENDERABLE_TILES` (`RenderTerrain.pas:123-125`) | liniowo, ×16 dla 1024² |
| Pathfinding A* | `fOpenRef[0..MAX,0..MAX]` rekordów węzłów **na instancję** (`PathFindingAStarNew.pas:26`); sterta, trasa bez limitu przeszukania; `RouteID` zamiast czyszczenia (`:94-104`); cache długich tras (`FEAT_CACHE_PATHFINDING`) | koszt ścieżki ∝ przeszukany obszar; brak hierarchii. Liczba instancji: unverified |
| WalkConnect | Test osiągalności przez ID obszarów. Zmiana przechodniości = flood fill; lokalnie, jeśli prostokąt+1 ma jedno ID przed i po, inaczej **globalnie** (`KM_TerrainWalkConnect.pas:40-109`) | O(N) przy zmianie topologii (budowa, drzewo) |
| FOW | `UpdateState` robi pełną pętlę N razy na tick **na każdą rękę** (też AI), gdy `DynamicFOW` (`KM_FogOfWar.pas:554-594`, `KM_Hand.pas:2113`; komentarz o optymalizacji dla AI) | O(N·gracze) na tick |
| Wzrost | `KM_Terrain.pas:5439-5492`: co tick przetwarza co 200. kafel (`TERRAIN_PACE=200`), więc **każdy kafel co 200 ticków** niezależnie od mapy | tempo niezależne od rozmiaru, koszt N/200 na tick; wzorzec do zachowania |
| AI NavMesh | pełna regeneracja co `MAX_HANDS*330` ticków; kolejka `MAX_MAP_SIZE²` (`navmesh/KM_NavMesh.pas:201,281`) | O(N) skokowo |
| Render | pętle po `fClipRect` (widoczny wycinek), VBO przebudowywany co tick dla wycinka (`RenderTerrain.pas:385-389`). Zrzut całej mapy ograniczony przez `MaxFBOSize` (`KM_GameApp.pas:1338`) | od ekranu, nie od mapy |
| Minimapa | pełny przebieg po mapie (`minimap/KM_MinimapGame.pas:88-168`); częstotliwość odświeżania: unverified | O(N) |

Najmocniej skalują się: FOW (pętla po całej mapie co tick na gracza), globalny flood fill i płaski A* bez hierarchii. Dyskusji z GitHuba nie sprawdzałem (brak dostępu).

## Pytania otwarte
- Zakotwiczenie sprite'ów obiektów względem kafla/wierzchołka wynika z pivotów w RX. Trzeba je zmierzyć przy eksporcie zasobów, żeby ustalić, czy „na wierzchołku" jest wizualnie prawdziwe.
- Użycie bloku 357..596 w edytorze i generatorze (poza `Combo`) nie zostało znalezione.
- Faktyczna liczba i rozmiar instancji pathfindera oraz częstotliwość odświeżania minimapy.
