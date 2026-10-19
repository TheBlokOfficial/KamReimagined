# Nakładki kafli (overlay): drogi, etapy kopania, pola

Referencja: `D:\Projekty\kam_remake_ref\src\` (ścieżki poniżej względem `src\`). Tagi: **[Obs]** obserwowalne, **[Int]** wnętrze Remake'a (kontekst, nie wzorzec).
Układ bajtu overlay w `.map` jest w `map-file.md` (nie powtarzam). Tu: rysowanie i pochodzenie danych.

## 0. Najważniejsze fakty

1. **[Obs]** Overlay to osobny przebieg rysowania, po warstwie bazowej, animacjach wody i warstwach przejść, **przed** oświetleniem/cieniem/FOW i przed obiektami. `render/KM_RenderTerrain.pas:1251-1261`.
2. **[Obs]** Sprite drogi zależy od 4 sąsiadów (N,E,S,W) i ma tabelę 16 wpisów (kafel + obrót). Etapy kopania to stałe kafle, bez obrotu. Wszystko z `Tileset.rxx` (atlas `rxTiles`), kafle 248-255 (id 0-based). `render/KM_RenderTerrain.pas:808-812`, `terrain/KM_TerrainTypes.pas:176`.
3. **[Obs]** Drogi i pola graczy NIE są w `.map` (również oryginalnych): pochodzą z pliku misji `.dat` (`SET_STREET`, `SET_FIELD`...), a `.map` niesie tylko drogi neutralne (rev > 10968). `terrain/KM_TerrainUtils.pas:86-93`, `mission/KM_MissionScript_Standard.pas:456-469`.

## 1. Rysowanie wartości overlay

Enum `TKMTileOverlay = (toNone, toDig1, toDig2, toDig3, toDig4, toRoad)`: `terrain/KM_TerrainTypes.pas:11`.

| Overlay | Kafel (`rxTiles`, id 0-based) | Obrót | Źródło |
|---|---|---|---|
| toNone | nic nie rysowane | n/d | `KM_RenderTerrain.pas:838` |
| toDig1 | 249 | 0 | `KM_TerrainTypes.pas:176` |
| toDig2 | 251 | 0 | j.w. |
| toDig3 | 253 | 0 | j.w. |
| toDig4 | 255 | 0 | j.w. |
| toRoad | 248/250/252/254 wg sąsiadów (niżej) | 0-3 wg sąsiadów | `KM_RenderTerrain.pas:823-836` |

Indeks tekstury to `id + 1` (`gGFXData[rxTiles, id+1]`, `KM_RenderTerrain.pas:1292`), więc w pliku `Tileset.rxx` 1-based to wpisy 249..256. [Uwaga przy mapowaniu indeksów w czytniku.]

### 1.1 Wybór kafla drogi [Obs]

Maska `road = N·1 + E·2 + S·4 + W·8`, gdzie bit = 1, gdy sąsiad ma `toRoad` (`KM_RenderTerrain.pas:825-833`). Sąsiad poza mapą liczy się jako brak drogi: warunki `pY-1 >= 1`, `pX+1 <= MapX-1`, `pY+1 <= MapY-1`, `pX-1 >= 1` (kafle mają indeksy 1..MapX-1, 1..MapY-1). Sąsiad z `toDig*` lub polem NIE łączy drogi (sprawdzane jest tylko `= toRoad`).

Tabela `RoadsConnectivity[maska] = (kafel, obrót)` (`KM_RenderTerrain.pas:808-812`):

| maska | sąsiedzi | kafel | obrót | | maska | sąsiedzi | kafel | obrót |
|---|---|---|---|---|---|---|---|---|
| 0 | brak | 248 | 0 | | 8 | W | 248 | 1 |
| 1 | N | 248 | 0 | | 9 | N+W | 250 | 2 |
| 2 | E | 248 | 1 | | 10 | E+W | 248 | 1 |
| 3 | N+E | 250 | 3 | | 11 | N+E+W | 252 | 3 |
| 4 | S | 248 | 0 | | 12 | S+W | 250 | 1 |
| 5 | N+S | 248 | 0 | | 13 | N+S+W | 252 | 2 |
| 6 | E+S | 250 | 0 | | 14 | E+S+W | 252 | 1 |
| 7 | N+E+S | 252 | 0 | | 15 | wszyscy | 254 | 0 |

Rodzina kafli: 248 = prosta (oś N-S przy obrocie 0, E-W przy 1; też pojedyncza kropka i końcówki), 250 = zakręt, 252 = T, 254 = skrzyżowanie. (Interpretacja kształtów z tabeli, nie z obrazów: niezweryfikowane wizualnie.)

### 1.2 Obrót [Obs/Int]

`Rot mod 4` (`KM_RenderTerrain.pas:1295-1297`). `GetTileUV` (`:233-270`) permutuje UV po wierzchołkach kafla (v1 = (tX-1,tY-1), v2 = (tX-1,tY), v3 = (tX,tY), v4 = (tX,tY-1), `:527-530`): rot 1 = tekstura obrócona o 90° w prawo, rot 2 = 180°, rot 3 = 270° w prawo (wyprowadzone z kodu `:244-258`; kafle mają 32x32, `KM_ResSprites.pas:1517`).

### 1.3 Alfa, blend, światło [Obs]

| Aspekt | Fakt | Źródło |
|---|---|---|
| Tekstura | RGBA8 dla `rxTiles` (alfa z RXX) | `res/KM_ResSprites.pas:1300-1301` |
| Blend | globalnie `GL_BLEND`, `SRC_ALPHA / ONE_MINUS_SRC_ALPHA`; overlay nie ustawia nic własnego | `render/KM_Render.pas:120-121`, `KM_RenderTerrain.pas:724` |
| Kolor | `glColor4f(1,1,1,1)`, chyba że highlight (edytor) | `KM_RenderTerrain.pas:1286-1289` |
| Geometria | quad kafla wg wysokości 4 narożników (`RenderHeight`), jak kafel bazowy; brak własnego z-offsetu | `KM_RenderTerrain.pas:522-538` |
| Światło/cień | **tak, stosuje się**: overlay jest w framebufferze przed `DoLighting` (`GL_DST_COLOR, GL_ONE`) i `DoShadows` (`GL_ZERO, GL_ONE_MINUS_SRC_COLOR`), obie rysują po całym kaflu | `:1258-1261`, `:917-919`, `:989-990` |
| FOW | kafel rysowany tylko gdy `CheckVerticeRenderRev > FOG_OF_WAR_MIN`; FOW-cień nakłada się później | `:273-278`, `:855`, `KM_RenderPool.pas:354` |
| Przełącznik | warstwa `mlOverlays` (wyłączona = brak dróg i kopania) | `KM_RenderTerrain.pas:850` |
| Alfa konkretnych kafli 248-255 | niezweryfikowane (dane w binarnym RXX) | - |

### 1.4 Kolejność rysowania [Obs]

`KM_RenderTerrain.pas:1251-1261` (`RenderBase`), potem `KM_RenderPool.pas:314-354`:

1. `DoTiles` (warstwa bazowa)
2. `DoAnimations` (woda/bagna/wodospady, bo animowany kafel jest zawsze warstwą bazową)
3. `DoTilesLayers` (warstwy przejść, `LayersCnt`, `BlendingLvl`)
4. **`DoOverlays`** (droga / kopanie)
5. `DoLighting`, 6. `DoShadows` (też FOW-owe ściemnienie terenu)
7. (pool) `RenderFences` (płotki zboża/winnicy/placu budowy) i `RenderPlayerPlans` (plany dróg/pól/domów), tylko gdy `mlOverlays`
8. obiekty terenu (drzewa, kukurydza itp.), domy, jednostki, posortowane (`KM_RenderPool.pas:338-349`)
9. `RenderFOW`

## 2. Drogi w oryginalnych mapach (rev 0)

- **[Obs/Int]** Brak konwersji z identyfikatorów kafli lub innego bajtu. Czytnik formatu KaM (`aGameRev = 0`) czyta z kafla tylko: teren (bajt 1), wysokość, obrót (`mod 4`), obiekt (bajt 6) i ustawia `TileOverlay := toNone`; bajty 2 i 5 są pomijane (`Seek 1`). `terrain/KM_TerrainUtils.pas:137-154`.
- **[Obs]** Drogi misji pochodzą z `.dat`: komenda `SET_STREET` (= `ctSetRoad`, `mission/KM_MissionScript.pas:111`, enum `:43`), współrzędne `P[0]+1, P[1]+1` (0-based w pliku, +1 w Remake) `mission/KM_MissionScript_Standard.pas:456-457`. Dopisywane do listy ręki (`TKMHand.AddRoadToList`, `hands/KM_Hand.pas:632-640`); punkty poza mapą są ignorowane (`:636-639`).
- **[Obs]** Same drogi kładzie się na końcu inicjalizacji misji `TKMHand.AfterMissionInit` -> `gTerrain.SetRoads` (`hands/KM_Hand.pas:680-688`, wywołanie z `hands/KM_HandsCollection.pas:265`): `TileOverlay := toRoad`, `TileOwner := gracz`, `FieldAge := 0`; usuwa obiekt pola (`WineOrCorn`) i obiekty "zabijane przez drogę" (`KillByRoad`: `kbrWest` gdy zachodni sąsiad ma drogę, `kbrNWCorner` gdy cztery kafle wokół wierzchołka mają drogę), `terrain/KM_Terrain.pas:2208-2231`, `:3309-3336`. W grze (nie w edytorze) teren pod drogami jest dodatkowo spłaszczany (`FlattenTerrain`, `hands/KM_Hand.pas:687-688`; wysokość wierzchołka mieszana 0.5 ze średnią sąsiadów, `terrain/KM_Terrain.pas:4430-4455`), więc widoczna wysokość po załadowaniu różni się od `.map`.
- **[Obs]** `SET_STOCK` dodaje magazyn w (X,Y) = (`P[0]+1`, `P[1]+1`) i 3 kafle drogi w wierszu Y+1: `(P[0]+1, P[1]+2)`, `(P[0], P[1]+2)`, `(P[0]-1, P[1]+2)` we współrzędnych Remake'a, czyli X, X−1, X−2 (`KM_MissionScript_Standard.pas:471-477`).
- **[Obs]** Domy ustawione ze skryptu jako gotowe (`hsBuilt`) kładą `toRoad` na kaflach planu z wartością 2 w `BuildArea` (`terrain/KM_Terrain.pas:4642-4648`). Zawartość `BuildArea` poza zakresem tego raportu.
- Czy oryginalna gra miała drogi w samym `.map` jako kafle terenu: niezweryfikowane (kod Remake'a tego nie czyta; jedyne źródło dróg misji to `.dat`).

Wniosek dla czytnika: żeby kampanijne mapy pokazały drogi, trzeba czytać `.dat` (`SET_STREET`, `SET_STOCK`, pola, domy `SET_HOUSE`...) i nałożyć je na teren po wczytaniu `.map`.

## 3. Inne dane wizualne kafla w `.map`

- **[Obs]** Poza: teren bazowy, obrót, wysokość, obiekt, `IsCustom`, overlay, warstwy (liczba, rogi, `BlendingLvl`) nic więcej nie jest zapisane (`terrain/KM_TerrainUtils.pas:79-99`, `map-file.md`). Oryginalny format ma 2 pomijane bajty nieznanego znaczenia (`KM_TerrainUtils.pas:143, 147`).
- **[Int]** "Płotki" (`Fences[y,x]`: `fncCorn, fncWine, fncHousePlan, fncHouseFence`, `terrain/KM_TerrainTypes.pas:31`) i strona (maska N/E/W/S) są wyliczane w czasie gry z pól i blokad (`tlFenced`, `tlDigged`) przez `UpdateFences` (`terrain/KM_Terrain.pas:5007-5046`), nie ze `.map`. Rysowane po overlayach (`KM_RenderPool.pas:322`, `KM_RenderTerrain.pas:864-880`). Granice terytorium i znaczniki pól nie są zapisywane w `.map`.
- **[Obs, tylko edytor]** Pole kukurydzy/winnicy w edytorze to "fałszywy kafel" w przebiegu overlay, rysowany **przed** drogą na tym samym kaflu: `LandMapEd.CornOrWine` 1/2 + `CornOrWineTerrain` (`KM_RenderTerrain.pas:816-821`, `maped/KM_MapEdTypes.pas:17-18`). Poza zakresem (edytor).
- **[Obs]** Właściciel kafla (`TileOwner`) nie jest rysowany w trybie normalnym; wireframe w kolorze gracza tylko w warstwie debug/właściciela (`KM_RenderPool.pas:1620-1634`).

## 4. Pola (kukurydza, winnica)

Potwierdzenie z doprecyzowaniem: **w trakcie gry** pole = kafel bazowy podmieniony w `Land` + obiekt, bez overlay. Pochodzenie: `.dat` (`SET_FIELD`, `SET_WINEFIELD`, `..._STAGED`, `mission/KM_MissionScript_Standard.pas:459-469`) przez `TKMTerrain.SetField` (`terrain/KM_Terrain.pas:3377-3480`). Id kafli poniżej są 0-based.

| Etap | Typ | Kafel bazowy | Obiekt | Źródło |
|---|---|---|---|---|
| 0 pusty | kukurydza | 62 | bez zmian (usuwa obiekt 58/59 gdy `aKeepOldObject=False`) | `Terrain.pas:3422` |
| 1 zasiane | kukurydza | 61 | j.w. | `:3425` |
| 2 młode | kukurydza | 59 | brak | `:3429` |
| 3 | kukurydza | 60 | brak | `:3433` |
| 4 | kukurydza | 60 | 58 | `:3437` |
| 5 dojrzała | kukurydza | 60 | 59 | `:3441` |
| 6 skoszona | kukurydza | 63 | brak | `:3443` |
| 0-3 winnica | wino | 55 (`WINE_TERRAIN_ID`, `KM_TerrainTypes.pas:178`) | 54 / 55 / 56 / 57 | `:3456-3468` |

- **[Obs]** Podmiana ustawia `Rotation := 0` i `LayersCnt := 0` ("nie pokazuj przejść pod polem", `Terrain.pas:3388-3390`), czyli pole przykrywa przejścia warstw.
- **[Obs]** Gdy `.map` ma już obiekt 54-59 na kaflu (typowe dla kampanii z polem), `TKMHand.AddField` wylicza etap z obiektu (`obj - 54`) zamiast z argumentu skryptu (`hands/KM_Hand.pas:986-1000`). Zakres obiektów pól 54-59: `Terrain.pas:2280`.
- **[Obs]** Wiek pola jest losowany (`aRandomAge = True`, `KaMRandom`, `Terrain.pas:3424-3436`), więc wzrost po starcie zależy od RNG; dla czytnika tylko etap startowy ma znaczenie.
- **[Obs, subtelność]** `SET_FIELD`/`SET_WINEFIELD` wołają `AddField(..., aRemoveOverlay = False)`, czyli NIE kasują overlay (np. drogi neutralnej z `.map`) na kaflu; wersje `..._STAGED` też (`KM_MissionScript_Standard.pas:459-469`). Ścieżka budowy w grze kasuje overlay (`SetField_Init`, `Terrain.pas:2392-2398`).
- **[Int]** Zapis misji z edytora emituje pola jako `..._STAGED` z etapem z terenu (`KM_MissionScript_Standard.pas:1145-1148`), drogę pomija pod wejściem domu (`:1141-1143`).

Wniosek: pole nie ma osobnej reprezentacji w `.map`. Odczyt = kafel + obiekt 54-59 z samego `.map` (jak każdy inny), a komendy `SET_FIELD*` w `.dat` ustalają etap/właściciela i mogą podmienić kafel na 55/59-63. Czy mapy kampanii mają już poprawny kafel pola w `.map` bez `.dat`: niezweryfikowane na danych.

## 5. Przypadki brzegowe

| Przypadek | Zachowanie | Źródło |
|---|---|---|
| Overlay na wodzie | Render nie sprawdza typu terenu: rysuje się tak samo. Ścieżka `.dat` (`SetRoads`) też nie sprawdza przechodniości. `CanAddField` jest tylko w ścieżce edytora `SetOverlay` (nie-drogi) i w rozgrywce | `KM_RenderTerrain.pas:823-840`, `Terrain.pas:2208-2243`, `:3177-3221` |
| Woda animowana + overlay | Animacja wody (2) przed overlay (4), więc overlay leży na wodzie | `KM_RenderTerrain.pas:1255-1258` |
| Pod domem | Brak testu w renderze; sprite domu (obiekty, krok 8) przykrywa kafel. `SetHouse` stawia drogę tylko na kaflach z `BuildArea=2`. Eksport misji pomija drogę pod wejściem domu | `Terrain.pas:4647-4648`, `KM_MissionScript_Standard.pas:1141-1143` |
| Ruina domu | `AddHouseRemainder` zostawia `toDig3` na każdym kaflu `BuildArea <> 0`, gdy dom był co najmniej w stanie `hbsStone`/`hbsDone`; planom/szkicom nic nie zostaje | `Terrain.pas:4929-4953` |
| Kopanie (etapy) | `IncDigState`: toNone -> Dig1 -> Dig2 -> Dig3 -> Dig4; z Dig4 (i toRoad) wywołanie ustawia znów `toDig1` (gałąź `else`); `ResetDigState` -> toNone. `toDig4` i `toRoad` to "road-like" (blokują pole/drzewo) | `Terrain.pas:2433-2448`, `KM_TerrainTypes.pas:175` |
| Krawędzie mapy | Kafle 1..MapX-1 x 1..MapY-1; sąsiad poza mapą = brak drogi przy wyborze kafla | `KM_RenderTerrain.pas:826-833` |
| Droga poza mapą w `.dat` | ignorowana | `KM_Hand.pas:636-639` |
| Droga na kaflu z polem | `SetRoads` kasuje obiekt pola, ale kafel bazowy pola (59-63) zostaje (pole + overlay drogi) | `Terrain.pas:2226-2227` |
| Zapis `.map` | Droga gracza (`TileOwner <> HAND_NONE`) NIE trafia do `.map`; neutralna tak; zapis gry zachowuje wszystko | `KM_TerrainUtils.pas:86-91` |
| Mgła wojny | Nie rysuje overlayów na kaflach w pełni zakrytych; reszta ściemniana wspólnym przebiegiem cienia | `KM_RenderTerrain.pas:855`, `:977-990` |

## 6. Uwagi dla odtworzenia

- Dane wejściowe renderu: `uint8 overlay` na kafel + tablica `RoadsConnectivity` (16x2). Wynik zależy tylko od `toRoad` czterech sąsiadów; Remake rysuje bezstanowo co klatkę.
- Przy NW-SE przekątnej kafla (nasza decyzja, `deviations.md`) overlay powinien dzielić geometrię z kaflem bazowym, bo Remake używa tego samego quada i wysokości (`:522-538`); wzór przekątnej niezweryfikowany.
- Niezweryfikowane: dokładny wygląd kafli 248-255 i ich alfa (RXX binarny); zachowanie rev graniczne 10968 (`>`, patrz `map-file.md`).
