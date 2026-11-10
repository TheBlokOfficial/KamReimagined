# Gotowy dom z misji (`SET_HOUSE`): parametry, obrys, efekty na terenie

Repo: `D:\Projekty\kam_remake_ref`, ścieżki `src/...`. Znaczniki: **[O]** Observable, **[I]** Internal.
Układ houses.dat i kolejność typów: [sprites-houses.md](sprites-houses.md) §1–2. Overlay dróg: [tile-overlays.md](tile-overlays.md). Spłaszczanie: [terrain-resources.md](terrain-resources.md).

## 1. Komendy i walidacja

| Komenda | Parametry (0-based, gra dodaje +1) | Efekt | Źródło |
|---|---|---|---|
| `SET_HOUSE` | `id x y` | dom gotowy (`hbsDone`) u bieżącego gracza; zapamiętuje go jako „ostatni dom" | Standard.pas:360-366 |
| `SET_STOCK` | `x y` | Store + drogi na (X,Y+1), (X-1,Y+1), (X-2,Y+1) (X,Y po +1). **Bez** walidacji `CanPlaceHouseFromScript` | Standard.pas:471-477 |
| `SET_HOUSE_DAMAGE` | `hp` | `AddDamage(hp)`, obrażenia ograniczone do MaxHealth; przy zdrowiu 0 dom jest od razu burzony | Standard.pas:368-375, Houses.pas:1296-1330 |
| `SET_HOUSE_DELIVERY_MODE` | `0..2` | tryb dostaw (tylko dla domów, które go dopuszczają) | Standard.pas:377-391 |
| `SET_HOUSE_REPAIR_MODE` | – | włącza naprawę | Standard.pas:393-398 |
| `SET_HOUSE_CLOSED_FOR_WORKER` | – | zamyka dom dla robotnika | Standard.pas:400-406 |
| `ADD_WARE_TO_LAST`, `UNIT_ADD_TO_LAST` | – | `ADD_WARE_TO_LAST typ ilość`: towar do ostatniego domu (ilość jak w `ADD_WARE`: -1 i nadmiar = 65535); dom przyjmuje go do wejścia lub wyjścia (`WareAddToEitherFromScript`), magazyn dowolny towar, koszary tylko uzbrojenie, inny dom tylko towar ze swoich slotów, reszta daje błąd; u nas tylko magazyn (reszta pominięta). `UNIT_ADD_TO_LAST`: rekrut do koszar, poza zakresem | Standard.pas:431-437 (`UNIT_ADD_TO_LAST`), 532-548, Houses.pas:1777-1818 |

- **[O]** `SET_CURR_PLAYER` ustawia właściciela i zeruje „ostatni dom" (Standard.pas:236-245). Dla gracza wyłączonego komenda `SET_HOUSE` jest ignorowana po cichu (:360).
- **[O]** Współrzędne to **pozycja domu** (`fPosition`), nie wejście: `AddHouse(..., RelativeEntrance=False)` (Standard.pas:363-364, HouseCollection.pas:134-140). Wejście: `Entrance = (Position.X + EntranceOffsetX, Position.Y)` (Houses.pas:405-406).
- **[O]** Pozycja to wiersz dolny planu, kolumna 3 (wzór w §2).
- Walidacja **[O]** (`CanPlaceHouseFromScript`, Terrain.pas:4810-4849), dla każdego kafla planu z wartością ≠ 0:

| Warunek | Gdy niespełniony |
|---|---|
| kafel w mapie z marginesem 1 (`1 < x < MapX-1`, to samo dla y; `TileInMapCoords(..,1)`, :1130-1134) | odrzucenie |
| `TileIsWalkable` (teren chodzalny, woda i góry odpadają) | odrzucenie |
| nie pole zboża, nie pole winorośli | odrzucenie |
| kopalnia żelaza lub złota: `TileGoodForIronMine/GoldMine` na każdym kaflu | odrzucenie |
| w kwadracie 3×3 wokół kafla nie ma `TileLock` ∈ {Fenced, Digged, House} (czyli nie nachodzi na inny dom ani plan **i nie przylega do nich**) | odrzucenie |
| `IsUnit = nil` na kaflu (jednostki dodane **po** domu są odsuwane automatycznie) | odrzucenie |

- **Drzewa i obiekty nie blokują** (komentarz :4826).
- Brak sprawdzenia wysokości (`CheckHeightPass`), a więc stromy teren nie przeszkadza.
- Odrzucenie **[O]**: dom nie powstaje, `AddError` dodaje tylko ostrzeżenie (`MinorErrors`, MissionScript.pas:324-326), wczytywanie trwa dalej.
- Odrzucenie **[I]**: `fLastHouse` pozostaje poprzednim domem, więc kolejne `SET_HOUSE_DAMAGE` itp. trafi w niego (Standard.pas:360-366). Poza mapą (`PointInMap`) komenda jest cicho pomijana bez błędu.
- Id spoza 0..29 jest ignorowane. Id 26 → `htNone` (puste miejsce w tablicy). Zachowanie dla niego jest niezweryfikowane (prawdopodobnie błąd lub crash; w naszym wczytywaniu traktować jako błąd).

Mapowanie id skryptu (0-based) → typ (`HOUSE_ID_TO_TYPE`, ResHouses.pas:193-199):
0 Sawmill, 1 IronSmithy, 2 WeaponSmithy, 3 CoalMine, 4 IronMine, 5 GoldMine, 6 Fisherman, 7 Bakery, 8 Farm, 9 Woodcutter, 10 ArmorSmithy, 11 Store, 12 Stables, 13 School, 14 Quarry, 15 Metallurgist, 16 Swine, 17 WatchTower, 18 TownHall, 19 WeaponWorkshop, 20 ArmorWorkshop, 21 Barracks, 22 Mill, 23 SiegeWorkshop, 24 Butchers, 25 Tannery, 26 (brak), 27 Inn, 28 Vineyard, 29 Market.

## 2. Obrys domu (`PlanYX`)

- **[O]** `TKMHouseArea = array[1..4,1..4] of Byte`, indeks `[I,K]` = [wiersz, kolumna] (ResHouses.pas:46). `GetArea` zwraca `HOUSE_DAT_X[type].PlanYX` (:599-602), czyli plan jest zakodowany na stałe w Remake'u, a nie w houses.dat.
- Kafel planu `[I,K]` leży na `(Pos.X + K - 3, Pos.Y + I - 4)` (Terrain.pas:4635-4636, 4823-4824). Przesunięcia względem pozycji: dx = K−3 ∈ {−2..+1}, dy = I−4 ∈ {−3..0}.
- Wartości:
  - `0` – kafel poza domem,
  - `1` – kafel domu (TileLock House, usuwane obiekty),
  - `2` – kafel domu **i** wejście; zawsze w wierszu 4, dostaje drogę (Terrain.pas:4647-4648).
- Wejście X = `Pos.X + (K2 − 3)`, gdzie K2 to kolumna dwójki. Dla Market kod to potwierdza (`EntranceOffsetX := 1`, ResHouses.pas:819, plan `(1,1,1,2)`). Dla pozostałych typów wartość leży w houses.dat (binarnie, niezweryfikowana). Kolumna „Wejście dx" poniżej jest **wyprowadzona z planu**, do weryfikacji czytnikiem C++.

Tabela (wiersze 1..4 od góry; wartości przepisane z kodu ResHouses.pas:236-544, nie z pamięci). Kolejność wierszy = enum `TKMHouseType` (ResTypes.pas:49-57), czyli **29 typów** (nie 30; id 26 jest puste).

| # | Typ (id skryptu) | wiersz1 | wiersz2 | wiersz3 | wiersz4 | Wejście dx | Linia |
|---|---|---|---|---|---|---|---|
| 1 | ArmorSmithy (10) | 0,0,0,0 | 0,1,1,0 | 1,1,1,1 | 1,2,1,1 | -1 | 236 |
| 2 | ArmorWorkshop (20) | 0,0,0,0 | 0,1,1,0 | 0,1,1,1 | 0,2,1,1 | -1 | 247 |
| 3 | Bakery (7) | 0,0,0,0 | 0,1,1,1 | 0,1,1,1 | 0,1,1,2 | +1 | 258 |
| 4 | Barracks (21) | 1,1,1,1 | 1,1,1,1 | 1,1,1,1 | 1,2,1,1 | -1 | 269 |
| 5 | Butchers (24) | 0,0,0,0 | 0,1,1,0 | 0,1,1,1 | 0,1,1,2 | +1 | 280 |
| 6 | CoalMine (3) | 0,0,0,0 | 0,0,0,0 | 1,1,1,0 | 1,2,1,0 | -1 | 291 |
| 7 | Farm (8) | 0,0,0,0 | 1,1,1,1 | 1,1,1,1 | 1,2,1,1 | -1 | 302 |
| 8 | Fisherman (6) | 0,0,0,0 | 0,0,0,0 | 0,1,1,0 | 0,2,1,1 | -1 | 313 |
| 9 | GoldMine (5) | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,1,2,0 | 0 | 324 |
| 10 | Inn (27) | 0,0,0,0 | 0,1,1,1 | 1,1,1,1 | 1,2,1,1 | -1 | 335 |
| 11 | IronMine (4) | 0,0,0,0 | 0,0,0,0 | 0,0,0,0 | 0,1,2,1 | 0 | 346 |
| 12 | IronSmithy (1) | 0,0,0,0 | 0,0,0,0 | 1,1,1,1 | 1,1,2,1 | 0 | 357 |
| 13 | Market (29) | 0,0,0,0 | 0,1,1,1 | 1,1,1,1 | 1,1,1,2 | +1 (kod :819) | 368 |
| 14 | Metallurgist (15) | 0,0,0,0 | 1,1,1,0 | 1,1,1,0 | 1,2,1,0 | -1 | 379 |
| 15 | Mill (22) | 0,0,0,0 | 0,0,0,0 | 0,1,1,1 | 0,1,2,1 | 0 | 390 |
| 16 | Quarry (14) | 0,0,0,0 | 0,0,0,0 | 0,1,1,1 | 0,1,2,1 | 0 | 401 |
| 17 | Sawmill (0) | 0,0,0,0 | 0,0,0,0 | 1,1,1,1 | 1,2,1,1 | -1 | 412 |
| 18 | School (13) | 0,0,0,0 | 1,1,1,0 | 1,1,1,0 | 1,2,1,0 | -1 | 423 |
| 19 | SiegeWorkshop (23) | 0,0,0,0 | 0,0,0,0 | 0,1,1,1 | 0,2,1,1 | -1 | 434 |
| 20 | Stables (12) | 0,0,0,0 | 1,1,1,1 | 1,1,1,1 | 1,1,2,1 | 0 | 445 |
| 21 | Store (11) | 0,0,0,0 | 1,1,1,0 | 1,1,1,0 | 1,2,1,0 | -1 | 456 |
| 22 | Swine (16) | 0,0,0,0 | 0,1,1,1 | 1,1,1,1 | 1,1,1,2 | +1 | 467 |
| 23 | Tannery (25) | 0,0,0,0 | 0,0,0,0 | 0,1,1,1 | 0,1,2,1 | 0 | 478 |
| 24 | TownHall (18) | 0,0,0,0 | 1,1,1,1 | 1,1,1,1 | 1,2,1,1 | -1 | 489 |
| 25 | WatchTower (17) | 0,0,0,0 | 0,0,0,0 | 0,1,1,0 | 0,1,2,0 | 0 | 500 |
| 26 | WeaponSmithy (2) | 0,0,0,0 | 0,0,0,0 | 1,1,1,1 | 1,2,1,1 | -1 | 511 |
| 27 | WeaponWorkshop (19) | 0,0,0,0 | 0,0,0,0 | 1,1,1,1 | 1,2,1,1 | -1 | 522 |
| 28 | Vineyard (28) | 0,0,0,0 | 0,0,0,0 | 0,1,1,1 | 0,1,1,2 | +1 | 533 |
| 29 | Woodcutter (9) | 0,0,0,0 | 0,0,0,0 | 1,1,1,0 | 1,1,2,0 | 0 | 544 |

Przykład: Store na (X,Y) zajmuje kafle x ∈ {X−2..X} dla wierszy Y−2..Y (wiersz 1 pusty), wejście na (X−1, Y) i droga tam.

## 3. Efekty na terenie (kolejność)

Ścieżka **[I]**: `TKMHouse.Create` z `hbsDone` → `Activate(False)` → `fBuildingProgress := MaxHealth` → `Terrain.SetHouse(pos, type, hsBuilt, owner, flatten = not MapEditor)` (Houses.pas:562-567).

**W grze (nie w edytorze), kolejność w `SetHouse` (Terrain.pas:4611-4676):**
1. **[O]** `TileOwner := owner` dla każdego kafla planu ≠ 0 (:4680-4695). Widoczne na minimapie.
2. Pętla po kaflach planu, wierszami od góry, w wierszu od lewej, dla kafla w mapie:
   - **[O]** `TileLock := House` (:4644). Kafel traci `tpWalk` (:3773), więc jest nieprzechodni także dla wejścia. Pod i wokół domu nie da się budować (:3789, 3804).
   - **[O]** `HA = 2` → `TileOverlay := Road` (:4647-4648). Tylko overlay, bez `FieldAge` i bez usuwania obiektów dla drogi.
   - **[O]** Obiekt mapy na kaflu → `OBJ_NONE` (wszystkie kafle ≠ 0, także drzewa; bez sprawdzania `CanBeRemoved`) (:4653-4657). W edytorze obiektów się nie usuwa (komentarz :4652).
   - Kafel trafia na listę do spłaszczenia (:4659). `UpdateFences` zwraca tu `none`, bo House ≠ Fenced/Digged (:5017).
3. `FlattenTerrain(lista)` (:4667-4671, 4482-4493): dla każdego kafla po kolei `DoFlattenTerrain` (:4355-4468).
4. `UpdatePassability` oraz `UpdateWalkConnect` dla prostokąta (X−3, Y−4)..(X+2, Y+1) (:4674-4675).

**Teren podłoża (rodzaj, tekstura kafla) nie jest zmieniany [O]**. Pod domem widać oryginalny teren (patrz `GroundArea`, ResHouses.pas:229 → render, osobny raport).

**Spłaszczanie, wzór (jeden kafel `(x,y)`) [O]**: wierzchołki liczymy w siatce (x..x+1, y..y+1).
- Średnia `avg` z 12 wierzchołków:
  - 4 własne narożniki (zawsze),
  - 8 sąsiednich: (x,y−1), (x+1,y−1), (x−1,y), (x+2,y), (x−1,y+1), (x+2,y+1), (x,y+2), (x+1,y+2). Sąsiedni liczy się tylko, gdy ma `tpFactor`; poza mapą pomijany (:4391-4400, 4425-4430).
- `avg = Round(suma / liczba)`; `Round` Delphi liczy połówki do parzystej (banker's).
- Każdy z 4 narożników **o ile dozwolony** dostaje `h' = Round(avg·0.5 + h·0.5)` (jeden krok, nie pełne wyrównanie; :4433-4455, KromUtils.pas:351-354).
- Dozwolony = ma `tpElevate` lub leży na x=MapX / y=MapY (:4381-4385). `tpElevate` ma wierzchołek bez kafla House w żadnym z 4 stykających się kafli (:3850-3862).
- Po zmianie: `EnsureWalkable` dla 3×3 kafli. Kafel z `tpWalk`, który przestał spełniać `CheckHeightPass(hpWalking)`, jest rekurencyjnie spłaszczany. Po głębokości 16 ignoruje `tpElevate`, a po 32 się poddaje (:4367-4379, 4355-4365, 4412-4413).
- Na końcu `UpdatePassability` dla kafla ±1 (:4464).

**Konsekwencja kolejności [O]**: w trakcie `SetHouse` wszystkie locki House są już ustawione, ale `tpElevate` jest odświeżany dopiero po spłaszczeniu każdego kafla (:4464). Pierwszy kafel (lewy górny) widzi jeszcze stare `tpElevate` i zmienia wszystkie 4 swoje wierzchołki. Następne kafle nie mogą już ruszać wierzchołków, które odświeżono (te z lewej i górnej strony). W praktyce dom spłaszcza głównie wierzchołki na prawej i dolnej krawędzi względem poprzedników. Wynik zależy od kolejności wierszami od góry (Terrain.pas:4631-4632) i od tego, **którym kaflom `tpElevate` został odświeżony**, więc przepisanie wymaga odtworzenia tej sekwencji, a nie „wyrównania obrysu". Dokładny algorytm: §6.1. Wierzchołki dwóch różnych domów się nie stykają, bo walidacja wymaga luki ≥1 kafla (§1).

**Porządek względem dróg i pól [O]**:
- Cały plik misji jest przetwarzany po kolei: domy powstają natychmiast, w kolejności komend, wraz ze spłaszczeniem.
- `SET_STREET` (`ctSetRoad`) tylko dopisuje do listy (`AddRoadToList`, Hand.pas:632-640).
- Pola (`SET_FIELD`) ustawiane są od razu przez `AddField` (Standard.pas:459-469).
- Dopiero `Game.AfterStart` → `gHands.AfterMissionInit` → `Hand.AfterMissionInit` kładzie drogi `SetRoads` (overlay + owner + usunięcie obiektów, Terrain.pas:2208-2243), a potem `FlattenTerrain(lista dróg)` (Game.pas:764-770, HandsCollection.pas:264-265, Hand.pas:680-692). Flatten dróg to ta sama procedura, ale kafle House blokują `tpElevate`, więc **drogi nie zmieniają wysokości wierzchołków dotykających domów** (dom ma pierwszeństwo).
- W edytorze: bez flattenu i bez usuwania obiektów przy `SetHouse` (Hand.pas:690 `aFlattenRoads = not IsMapEditor`).
- **[I]** `fPlacedOverRoad := TileHasRoad(Entrance)` jest liczone w konstruktorze **przed** `SetHouse` i przed warstwą dróg skryptu (Houses.pas:528), więc dla domów skryptowych jest `False`, chyba że mapa już miała overlay drogi na wejściu. Skutek tylko przy rozbiórce domu w stanie NoGlyph/Wood albo „cichej" (`IsSilent`): droga pod wejściem jest wtedy usuwana, o ile `not fPlacedOverRoad` (:770-774). Dla ukończonego domu burzonego normalnie flaga nie ma znaczenia (niezweryfikowane poza tym odczytem).

## 4. Stan domu po wczytaniu

| Cecha | Wartość | Źródło |
|---|---|---|
| Etap budowy | `hbsDone`, `fBuildingProgress = MaxHealth` (WoodCost+StoneCost)·50 | Houses.pas:562-567, ResHouses.pas:629-633 |
| Uszkodzenia | 0, chyba że `SET_HOUSE_DAMAGE`. Ogień: 8 poziomów po `MaxHealth div 8`, `haFireN` gdy `damage > (N−1)·dmgLevel` | Houses.pas:526, 1348-1363 |
| Robotnik | brak (`fWorker = nil`). Przydziela go później normalna logika; do tego czasu komunikat „unoccupied" co `TIME_BETWEEN_MESSAGES` | Houses.pas:530, 552, 2372 |
| Flaga i maszt | tak: akcja domu startuje z `haFlagpole, haFlag1..3` | Houses.pas:697-698 |
| Zapasy i zamówienia | puste (`fWareIn/Out = 0`), `DeliveryMode = Delivery`, naprawa wyłączona | Houses.pas:532-545 |
| Śnieg | `fSnowStep = 1` (domy ze skryptu są od razu pod śniegiem, jeśli teren śnieżny) | Houses.pas:571-573 |
| Zapotrzebowanie wejściowe | dodawane od razu przy `Activate` (`AddDemandsOnActivate`) | Houses.pas:649-666, 701 |
| Usuwanie obiektu blokującego ruch po przekątnej przy wejściu | tylko gdy `aWasBuilt` (dom zbudowany przez robotników); dla domów ze skryptu **pomijane**. Gdy aktywne: usuwa obiekt na (Ex, Ey+1), jeśli z wejścia nie można przejść ukosem do (Ex−1, Ey+1), oraz obiekt na (Ex+1, Ey+1) analogicznie, o ile `ObjectShouldBeCleared` (nie wycina drzew do ścinki). Uwaga: obiekty pod domem i tak znikają w §3 | Houses.pas:704-716 |
| Mgła wojny | odkrywana wokół kafli planu promieniem `Sight` | Houses.pas:689-694 |

## 5. Podsumowanie

- **[O]**: pozycja = wiersz dolny/kolumna 3 planu; obrys i `2` jako wejście; walidacja i cichy skip z ostrzeżeniem; locki, droga pod wejściem, usunięcie obiektów (wszystkie, także drzewa); flatten jednokrokowy z blokadą `tpElevate`; dom pierwszy, drogi później; brak robotnika, flaga, zero zniszczeń.
- **[I]**: `TileLock`/`tpElevate` jako maska passability, odświeżanie passability po każdym kaflu; `fLastHouse` po odrzuceniu; `PlacedOverRoad`; `HOUSE_DAT_X` jako stała w kodzie.

## 6. Szczegóły do implementacji

### 6.1 `tpElevate` i kolejność spłaszczania

- **[I]** `tpElevate` to bit w `Land^[y,x].Passability` (jedna tablica z passability kafli). Indeks `[y,x]` oznacza **wierzchołek** (x,y) = lewy-górny róg kafla (x,y); nie ma osobnej tablicy (Terrain.pas:3856-3862, 4384).
- **[I]** Wartość: wierzchołek w mapie (1..MapX, 1..MapY) i żaden z 4 kafli (x−1..x, y−1..y) w mapie nie ma `TileLock = tlHouse` (:3852-3862).
- Wczytanie: `UpdatePassability` na całej mapie (:470, 547). Pętla przycięta do **1..MapX−1 × 1..MapY−1** (:4591-4592), więc wierzchołki x=MapX i y=MapY **nigdy** nie dostają bitu. Dlatego `CanElevateAt` zezwala na nie bez bitu (:4383-4384): na krawędzi mapy zawsze można zmienić wysokość. Dla domów ze skryptu (margines 1) nie ma to znaczenia.
- Odświeżenie po `DoFlattenTerrain(x,y)`: `UpdatePassability(KMRectGrow(KMRect(aLoc),1))` (:4464) = **kafle (x−1..x+1, y−1..y+1)**, czyli bit `tpElevate` dla **wierzchołków** (x−1..x+1, y−1..y+1). `SetHouse` końcowo odświeża (X−3..X+2, Y−4..Y+1) (:4674), co obejmuje wszystkie wierzchołki planu.
- **Algorytm [O]**: wszystkie locki House ustawione z góry (:4631-4660). Dla kafli planu w kolejności wierszami (góra→dół, lewo→prawo):
  1. Wierzchołek V kafla t jest zmieniany **tylko jeśli** nie leży w zbiorze odświeżonym przez żaden wcześniejszy kafel s planu, tj. NIE (|V.x−s.x| ≤ 1 i |V.y−s.y| ≤ 1, licząc V jako (x..x+1,y..y+1) kafla t) (albo V na krawędzi mapy).
  2. Liczenie `avg` (12 wierzchołków, aktualne wysokości), zmiana dozwolonych 4 rogów: `h' = Round(avg/2 + h/2)`.
  3. Odświeżenie 3×3 wokół t. Każdy własny wierzchołek t styka się z kaflem t (House), więc po odświeżeniu traci `tpElevate`.
  
  Wniosek: wierzchołek zmienia się najwyżej raz. Dla bloku pełnego (np. Store 3×3, kafle (i,j), i,j=0..2, wierzchołki (p,q), p,q=0..3): (0,0): V00 V10 V01 V11; (1,0): V20 V21; (2,0): V30 V31; (0,1): V02 V12; (1,1): V22; (2,1): V32; (0,2): V03 V13; (1,2): V23; (2,2): V33. Każdy z 16 wierzchołków raz, przez pierwszy kafel (wg kolejności), który go ma. Dla kształtów nieprostokątnych (np. brak kafla w rogu) wierzchołek może być pominięty przez odświeżenie sąsiada, dlatego trzeba symulować regułę 1, nie „pierwszy właściciel".
- **[O]** Kolejność ma znaczenie liczbowe: `avg` kolejnego kafla widzi już zmienione wysokości.

### 6.2 Definicje testów kafla

- **[I]** `TileIsWalkable` = `TileHasParameter(x,y, tileset.Walkable, allow2Corner=True, strict=False)` (Terrain.pas:1595, 1547-1585). Kafel poza 1..MapX−1/1..MapY−1 → `False`.
  - Bez warstw (`HasNoLayers`): flaga `Walkable` tilesetu dla `BaseLayer.Terrain` (:1561-1562; flaga z JSON ResTileset.pas:780).
  - Z warstwami: rogi `TileCornerTerKind` k=0..3; jakikolwiek róg `tkLava`/`tkAbyss` → `False`; `Cnt` = rogi z `Walkable[BASE_TERRAIN[kind]]`; wynik `Cnt ≥ 3` lub (`Cnt = 2` i `Walkable[BaseLayer.Terrain]`) (:1566-1583).
- `TileGoodForIronMine` (:1226-1242): `IronMinable[BaseLayer.Terrain]` i `BaseLayer.Rotation mod 4 = 0` **lub** (róg0, róg1 ∈ {tkIron, tkIronMount}) i `Roadable[BASE_TERRAIN[róg2]]` i `Roadable[BASE_TERRAIN[róg3]]`. Rogi: 0 lewy-górny, 1 prawy-górny, 2 prawy-dolny, 3 lewy-dolny (:1865-1868). `GoldMine`: to samo z `GoldMinable` i {tkGold, tkGoldMount} (:1256-1272).
- Pole zboża (:1652-1662): `Corn[BaseLayer.Terrain]` i `TileOverlay = none`. Winorośl (:1679-1690): `Wine[BaseLayer.Terrain]` i overlay none i `ObjectIsWine`. Droga na kaflu zboża **zdejmuje** status pola i wejście jest dozwolone.

### 6.3 `EnsureWalkable` i `CheckHeightPass`

- **[O]** Rekurencja uruchamia się, gdy kafel z 3×3 ma jeszcze **nieodświeżony** `tpWalk` i po zmianie wysokości nie spełnia `CheckHeightPass(hpWalking)` (:4371-4378). Nieodświeżone: kafle poza obrysem (zwykły teren wokół) i jeszcze nieprzetworzone kafle domu, w tym sam kafel (0,0). Kafle domu już odświeżone straciły `tpWalk` (lock House, :3773) i są pomijane.
- Test `hpWalking` (:4915, 4868-4905): różnice wysokości czterech rogów `< 25`: boki 1-2, 3-4, 1-3 `< 25`; 2-4 `< 50`; przekątna 1-4 `< 25`; 2-3 `< 50` (1=lewy-górny, 2=prawy-górny, 3=lewy-dolny, 4=prawy-dolny). Wysokość Byte, bez przeskalowania.
- Na płaskim lub łagodnym terenie nie uruchamia się nigdy (spłaszczanie nie podnosi różnic wewnątrz domu). Na stromym terenie obrys może spłaszczyć kafle poza domem, więc zmieni wysokości poza obrysem. Ocena: **nie wiadomo**, czy mapy kampanii mają takie miejsca; bez pomiaru nie pomijać (koszt implementacji mały).

### 6.4 Wejście domu

- **[I]** `EntranceOffsetX` jest nadpisywane w kodzie **tylko** dla Market (`:= 1`, `EntranceOffsetXpx := 4`; ResHouses.pas:819-820). Inne zapisy: brak (grep po `src`, reszta to odczyty i eksport CSV :945-956).

### 6.5 Kolor flagi gracza

- **[O]** Domyślny kolor ręki: `DEFAULT_PLAYERS_COLORS[handId]` (Hand.pas:425; Defaults.pas:913-941), potem nadpisuje go skrypt. Format `$AABBGGRR` (R w najniższym bajcie, zgodnie z `Color32`: ResPalettes.pas:70). Tabela (R,G,B): 0 `$FF0000EB`=(EB,00,00) czerwony; 1 `$FF076CF8`; 2 `$FF00B5FF`; 3 `$FF07FFFF`; 4 `$FF0EC5A2`; 5 `$FF88FF88`; 6 `$FF07FF07`; 7 `$FF00A100`; 8 `$FF134B00`; 9 `$FF7A9E00`; 10 `$FFFACE64`; 11 `$FFFB886D`; 12 `$FFCC6600`; 13 `$FF581F00`; 14 `$FFCB3972`; 15 `$FF720468`; 16 `$FFDE8FFB`; 17 `$FFFF07FF`; 18 `$FF9DB4FB`; 19 `$FF4A00A8`; 20 `$FF00005E`; 21 `$FF666690`; 22 `$FF103C52`; 23 `$FF519EC9`; 24 `$FFFFFFFF`; 25 `$FF838383`; 26 `$FF1B1B1B`. Bajty w tabeli są w kolejności BBGGRR po `$FF`.
- `SET_MAP_COLOR i`: `FlagColor := DefaultPalette.Color32(i)`, czyli indeks 0..255 w `pal0.bbm` (Standard.pas:764-766, ResPalettes.pas:137-140, 54). `SET_RGB_COLOR v`: `FlagColor := v or $FF000000`, `v` = $BBGGRR; edytor zapisuje `FlagColor and $00FFFFFF` i to ma pierwszeństwo przy wczytaniu (Standard.pas:768-769, 933-934). Kolejność wczytania decyduje (ostatnia komenda wygrywa). Że `v` jest dziesiętnym BBGGRR: niezweryfikowane.
- **[O]** `PlayersColorMode` domyślnie `pcmDefault` (GameSettings.pas:456; enum CommonTypes.pas:100): flagi mają własny kolor gracza (`GetGameFlagColor` zwraca `fFlagColor`, Hand.pas:1020-1036). Tryby ally/enemy i teams to opcje.

### 6.6 `SET_STOCK`: pozycja magazynu

- **[O]** `AddHouse(htStore, P0+1, P1+1, False)` (Standard.pas:473). `RelativeEntrance=False` daje pozycję domu = (x+1,y+1) w 1-based, czyli (x,y) z pliku, bez przesunięcia (HouseCollection.pas:136-139; `True` odejmowałoby `EntranceOffsetX`). `SET_HOUSE` woła tak samo (Standard.pas:363-364). Dla Store `EntranceOffsetX = −1`: wejście = (X−1, Y). Drogi na (X, Y+1), (X−1, Y+1), (X−2, Y+1) (:474-476) leżą centralnie pod wejściem.
- **[I]** Ta sama ścieżka co `SET_HOUSE`: `TKMHouseStore.Create(hbsDone)` → `SetHouse(hsBuilt, flatten = not MapEditor)` (HouseCollection.pas:109, Houses.pas:566): blokady, droga na kaflu `2`, usunięcie obiektów, spłaszczanie, jak w §3. Dom powstaje od razu, w kolejności komend.
- **[O]** Drogi `SET_STOCK` są odroczone: `AddRoadToList` (Hand.pas:632-640, kafle poza mapą pomijane), kładzione w `AfterMissionInit` razem z `SET_STREET` (Hand.pas:686-688).
- **[O]** Brak walidacji: bez `CanPlaceHouseFromScript`; tylko `PointInMap(x+1,y+1)` (Standard.pas:471). Kafle planu poza mapą są pomijane (Terrain.pas:4637). Nachodzący Store nie odrzuca sąsiada: późniejszy `SetHouse` nadpisuje blokadę i nakładkę oraz usuwa obiekty, a oba domy istnieją (z kodu; w grze niezweryfikowane).

## Otwarte pytania

1. Wartości `EntranceOffsetX` z houses.dat dla 28 typów poza Market są wyprowadzone z planu, niezweryfikowane. Do sprawdzenia czytnikiem C++ (`entrance dx` powinno być równe `col(2)−3`).
2. `SET_HOUSE` z id 26 (`htNone`): czy crash, czy cichy skip (`gRes.Houses[htNone]` może nie istnieć). Niezweryfikowane.
3. Algorytm z §6.1 wyprowadzony z kodu; wymaga testu porównawczego na realnej misji (wysokości przed i po), szczególnie dla `EnsureWalkable` (§6.3).
4. Skala wysokości: Remake 0..100, nasza 0..255 → zaokrąglenia `Round(avg·0.5 + h·0.5)` przeliczyć na jednostki wewnętrzne. Decyzja dla architekta. Uwaga: próg `hpWalking` 25 jest w jednostkach Byte Remake'a.
