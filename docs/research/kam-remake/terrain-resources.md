# KaM Remake: złoża, pola i spłaszczanie terenu pod domem (Q1, Q2, Q7)

Zakres: tylko trzy pytania do modelu `deposit`/`fieldStage` w ADR-0004. Ogólny teren jest w `terrain.md`.
Referencja: `D:\Projekty\kam_remake_ref` (ścieżki poniżej względem jej korzenia). Tagi: **[O]** = Observable, **[I]** = Internal.
Ticki: gra działa 10 tick/s (komentarz "Measured from KaM ~150sec" przy 1400 tickach, `src/res/KM_ResMapElements.pas:89`), więc 200 ticków = 20 s.
"ID" oznacza ID kafla terenu (`BaseLayer.Terrain`), chyba że napisano "obiekt". `KM_Terrain.pas` = `src/terrain/KM_Terrain.pas`.

---

## Q1. Wyczerpywanie złóż kamienia i rud

### Wniosek ogólny
- **[O]** Wydobycie **zmienia ID kafla etapami**. Jedno udane wydobycie = obniżenie o jeden poziom. Nie ma osobnego licznika na kaflu: ilość złoża wynika wyłącznie z ID kafla. `KM_Terrain.pas:3687-3748`.
- **[I]** Ilość złoża to pole `Stone`/`Gold`/`Iron`/`Coal` w definicji kafla (`data/defines/tiles.json`, ładowane `src/res/KM_ResTileset.pas:783-786`), odczytywane przez `TileIsStone/Gold/Iron/Coal` tylko gdy kafel nie ma warstw przejść (`HasNoLayers`): `KM_Terrain.pas:1385-1406`.
- **[O]** **Wysokość** zmienia się tylko przy kamieniu (spłaszczenie po każdym wydobyciu), nie przy rudzie.
- **[I]** Po każdym kroku rotacja kafla jest losowana `KaMRandom(4)` (`:3705`, `:3747`), a wariant graficzny poziomu losowany `KaMRandom(2)`. W naszej wersji `deposit` jako liczba na kaflu + wariant z deterministycznego RNG daje ten sam efekt widoczny dla gracza.

### Kamień (kamieniołom)
**Sekwencja ID** (dwa równoległe zestawy wariantów graficznych, wariant losowany przy każdym kroku):

| Poziom (`Stone` w tiles.json) | Zestaw A | Zestaw B | Źródło |
|---|---|---|---|
| 5 | 132 | 137 | `KM_Terrain.pas:3688`, tiles.json:135,140 |
| 4 | 131 | 136 | `:3689` |
| 3 | 130 | 135 | `:3690` |
| 2 | 129 | 134 | `:3691` |
| 1 | 128 | 133 | `:3699-3705` |
| 0 (wyczerpany) | zob. niżej | | `:3704` |

- Krok w dół: `132/137 -> 131 + rnd(2)*5`, `131/136 -> 130 + rnd(2)*5`, `130/135 -> 129 + rnd(2)*5` (`:3688-3690`). Nowy ID należy do dowolnego z dwóch zestawów, niezależnie od starego.
- Z poziomu 2 (`129/134`) zależnie od typu podłoża (sąsiedztwo kafla Y+1, `:3683`): Grass/brak `128 + rnd(2)*5` (128 lub 133), CoastSand `266 + rnd(2)`, Dirt `275 + rnd(2)`, Snow `283 + rnd(2)`, SnowOnDirt `291 + rnd(2)` (`:3691-3698`). Te kafle (266/267, 275/276, 283/284, 291/292) są "ostatnim kawałkiem" w kodzie (`:3699-3703`), chociaż tiles.json daje im `Stone: 2` (tiles.json:269-270,278-279,286-287,294-295). **[I]** Pole `Stone` nie jest więc w pełni spójne z liczbą kroków; liczyć z kodu.
- **Liczba wydobyć do wyczerpania z kafla poziomu 5: 5** (132->131->130->129->128->wyczerpany); z poziomu 4: 4, itd. Wariant podłoża CoastSand/Dirt/Snow/SnowOnDirt nie dodaje kroków.
- `MapTileIsStone` (skrypty) zwraca `Stone * 3` (`KM_ScriptingStates.pas:4652`), a komentarz "3 stone produced from each chunk" (`KM_TerrainDeposits.pas:80`) sugeruje 3 sztuki kamienia na jeden poziom. **[O, unverified]** Rzeczywista ilość = `ResProductionX` domu z `houses.dat` (`KM_UnitWorkPlan.pas:128`, `ResourcePlan(..., wtStone)` w `:505`); plik binarny nie jest w checkoucie.

**Po wyczerpaniu (poziom 1 -> 0)** `:3699-3716`:
- **[O]** Kafel (`128, 133, 266, 267, 275, 276, 283, 284, 291, 292`) zamienia się na kafel "bez kamienia" `TRAN_TILES[transition, 0]`, gdzie `transition` = typ podłoża z kafla Y+1 (`:3683`): Grass `0`, CoastSand `32`, Dirt `35`, Snow `46`, SnowOnDirt `47` (`:3491-3497`; kafel w pozycji 0 jest w kodzie `GetRandomTile` dla tego rodzaju, ale `:3704` wstawia `TRAN_TILES[..., 0]` bezpośrednio). Rotacja losowa 0..3 (`:3705`).
- **[O]** Rodzaj rogów po wyczerpaniu: wszystkie 4 rogi stają się rodzajem podłoża (Grass/CoastSand/Dirt/Snow/SnowOnDirt), kamień znika z rogów (kafle 0, 32, 35, 46, 47 są czystym terenem).
- **[O]** Kafle sąsiednie dostają kafle przejściowe stone/podłoże, żeby krawędź była gładka: rozlewanie do 8 sąsiadów do `MAX_STEPS = 5` (`:3511`, `:3670-3677`). Bity sąsiedztwa N=1, E=2, S=4, W=8 (`:3594-3597`); tabele `TILE_ID_INDEX`/`ROT_ID` dla prostych (`:3499-3500`) i `TILE_ID_DIAG_INDEX`/`ROT_ID_DIAG` dla ukośnych (`:3501-3502`). Gdy brak kamienia w 4 kierunkach i 4 ukośnych, kafel dostaje losowy czysty kafel rodzaju z losową rotacją (`:3640-3641`). Kafle 142/143 (kamień-woda) pomijane (`:3643-3645`, `:3654-3656`); kafle z innymi rodzajami niż `[Stone, Grass, CoastSand, Dirt, Snow, SnowOnDirt]` nie są ruszane (`:3582`); kafel z kamieniem (`TileHasStone`) nie jest zmieniany (`:3579`).
- `TRAN_TILES` (indeksy 0..6) (`:3491-3497`):

| Podłoże | 0 (czysty) | 1 | 2 | 3 | 4 | 5 (przekątna) | 6 |
|---|---|---|---|---|---|---|---|
| Grass | 0 | 139 | 138 | 140 | 141 | 274 | 301 |
| CoastSand | 32 | 269 | 268 | 270 | 271 | 273 | 302 |
| Dirt | 35 | 278 | 277 | 279 | 280 | 282 | 303 |
| Snow | 46 | 286 | 285 | 287 | 288 | 290 | 304 |
| SnowOnDirt | 47 | 294 | 293 | 295 | 296 | 298 | 305 |

  Kafle przejściowe 138-141, 268-271, 277-280, 285-288, 293-296 mają `Walkable: true, Roadable: false` (tiles.json:141-144,271-274,280-283), a "przekątne" 274/282/290/298 i 301-305 są walkable i roadable.
- **[O]** Kamień jest wydobywany z kafla **nad** pozycją kamieniarza: robotnik stoi w (X,Y), deposit jest w (X, Y-1) (`KM_UnitTaskMining.pas:308`; `FindStoneLocs` sprawdza `TileHasStone(P.X, P.Y-1)`, `KM_Terrain.pas:2600`). Kafel (X,Y) musi nie być zajęty przez innego kamieniarza i musi być osiągalny (`:2601-2602`); w wierszu Y<2 nie wydobywa się (`:2598`).
- `DecStoneDeposit` zwraca `False` dla ID spoza listy (`:3711-3713`): wtedy surowiec nie jest dodawany (`KM_UnitTaskMining.pas:404,413`).

**Wysokość (kamień)**: **[O]** po **każdym** udanym wydobyciu (każdy krok, nie tylko ostatni) wywoływane jest `FlattenTerrain(aLoc, True, True)` na kaflu kamienia (`KM_Terrain.pas:3715`; `aIgnoreCanElevate=True`, więc spłaszcza się także pod domami, "to keep mountain walkable", `:4345-4350`). Formuła w Q7 (ta sama funkcja).

### Rudy (złoto, żelazo, węgiel)
Wydobycie: `DecOreDeposit` (`KM_Terrain.pas:3721-3749`) wywołane z `KM_UnitTaskMining.pas:405-407` na końcu cyklu pracy górnika; surowiec trafia do domu tylko gdy zwróci `True` (`:413-415`). Zwraca `False` dla ID spoza listy (komentarz: "two miners mining the same last piece", `:3720`). Rotacja po każdym kroku losowa 0..3 (`:3747`).

| Ruda | Etapy (od najbogatszego), ID kafla (poziom) | Po wyczerpaniu | Kroków z najbogatszego | Źródło |
|---|---|---|---|---|
| Złoto | `307 (5) -> 147 (4) -> 146 (3) -> 145 (2) -> 144 (1)` | `157 + rnd(3)` = **157/158/159**, rogi `tkGoldMount`, **nie** walkable | 5 | `:3728-3732`; tiles.json:147-150,160-162,310 |
| Żelazo | `260 (5) -> 151 (4) -> {150 lub 259} (3) -> 149 (2) -> 148 (1)` | `160 + rnd(4)` = **160-163**, rogi `tkIronMount`, **nie** walkable | 5 | `:3733-3738`; tiles.json:151-154,163-166,262-263 |
| Węgiel | `263 (5) -> 155 (4) -> 154 (3) -> 153 (2) -> 152 (1)` | `35 + rnd(2)` = **35/36**, rogi `tkDirt`, walkable, roadable, Soil | 5 | `:3739-3743`; tiles.json:38-39,155-158,266 |

- **[O]** Żelazo: z poziomu 4 (`151`) wariant poziomu 3 losowy: `150 + rnd(2)*(259-150)` = 150 lub 259; oba schodzą do 149 (`:3735-3737`).
- **[O]** Jedno udane wydobycie = jeden poziom w dół = `ProdCount` sztuk rudy (`ResProductionX` domu, `KM_UnitWorkPlan.pas:128`, unverified, `houses.dat`). Zasób deposits-API: ilość = `Tile<Coal|Iron|Gold>` bez mnożnika (`KM_TerrainDeposits.pas:81-83`).
- **[O]** Wysokość: **nie zmienia się** przy wydobyciu rudy (brak `FlattenTerrain` w `DecOreDeposit`).
- **[O]** Złoto i żelazo po wyczerpaniu są trwałym kaflem górskim bez możliwości dalszego wydobycia i bez przejść do sąsiadów; węgiel wraca do przechodniej ziemi.

**Zasięg i kolejność wyczerpywania** (`KM_Terrain.pas:2656-2753`):
- Prostokąt wydobycia `GetMiningRect` = `KMRect(Left, Top, Right, Bottom)` (kolejność potwierdzona `src/common/KM_Points.pas:124,537-543`), względem pozycji kopalni (aLoc): Złoto `(7,11,6,2)`, Żelazo `(7,11,5,2)`, Węgiel `(4,5,5,2)`, czyli X od `loc.X-Left` do `loc.X+Right`, Y od `loc.Y-Top` do `loc.Y+Bottom` (`:2659-2661`, `:2680-2681`, `:2725-2726`).
- Wybór kafla (`FindOre`, `:2631-2653`): 5 list wg poziomu, losowy kafel z **pierwszej niepustej listy od najbogatszego**: poziom 5 (`R5`: 307/260/263), 4 (`R4`: 147/151/155), 3 (`R3`, `R3_2`: 146/150+259/154), 2 (`R2`: 145/149/153), 1 (`R1`: 144/148/152) (`:2718-2721`, `:2644-2649`).
- Poziom 2 jest brany tylko z prostokąta zmniejszonego o 1 z każdej strony, poziom 1 tylko z prostokąta zmniejszonego o 2 (`:2731-2740`). **[O]** Ubogie kafle na brzegu zasięgu nie są wydobywane, bogate (3-5) tak, więc złoże wyczerpuje się "od środka".
- **[I]** `FindOrePointsByDistance` (`:2668-2701`) to druga, 3-listowa wersja nieużywana w `FindOre`.

### Podsumowanie Q1 dla `deposit` (ADR-0004)
| Zasób | Poziomy | Reprezentacja stanu | Co po wyczerpaniu | Wysokość |
|---|---|---|---|---|
| Kamień | 5 (5..1) | ID kafla, 2 warianty graficzne na poziom | czysty teren wg podłoża + wygładzenie przejść u sąsiadów (do 5 kroków) | spłaszczenie po każdym wydobyciu |
| Złoto | 5 | ID kafla | górski nieprzechodni 157-159 | bez zmian |
| Żelazo | 5 (wariant 259 na poziomie 3) | ID kafla | górski nieprzechodni 160-163 | bez zmian |
| Węgiel | 5 | ID kafla | ziemia 35/36, przechodnia | bez zmian |

---

## Q2. Pola zboża i winnice

### Reprezentacja
- **[I, O]** Pole zboża i winnica to **ID kafla (z flagą `Corn`/`Wine` w tiles.json) + obiekt mapy (`Obj`) + licznik wieku `FieldAge` (Byte)**; osobnego bytu nie ma. `src/terrain/KM_TerrainTypes.pas:106`, `KM_Terrain.pas:1652-1706`.
  - `TileIsCornField` = flaga `Corn` kafla **i** brak nakładki (`TileOverlay = toNone`).
  - `TileIsWineField` = flaga `Wine` **i** brak nakładki **i** obiekt 54..57 (`ObjectIsWine`).
  - Kafle `Corn`: 59, 60, 61, 62, 63; kafel `Wine`: 55 (`WINE_TERRAIN_ID = 55`, `KM_TerrainTypes.pas:178`); wszystkie: `Soil`, `Walkable`, `Roadable`, rogi `tkCustom` (tiles.json:58,62-66).
- **[O]** Pod polem znikają przejścia terenu: `LayersCnt := 0` ("Do not show transitions under corn/wine field", `KM_Terrain.pas:3390`).
- **[I]** `FieldAge = 255` (`CORN_AGE_MAX`, `KM_ResMapElements.pas:93`) = gotowe do zbioru (zboże i winnica; `KM_Terrain.pas:2469`, `:2554`), `FieldAge = 0` = zboże do zasiewu (`:2553`).

### Stałe czasowe
`TERRAIN_PACE = 200` (`src/common/KM_Defaults.pas:17`); `KM_ResMapElements.pas:85-101`:

| Stała | Wiek | Wzór | Ticki od zasiewu/ustawienia (zakres) |
|---|---|---|---|
| `CORN_AGE_1` | 7 | 1400 div 200 | 1000..1200 |
| `CORN_AGE_2` | 11 | 2200 div 200 | 1800..2000 |
| `CORN_AGE_3` | 22 | 4400 div 200 | 4000..4200 |
| `CORN_AGE_FULL` | 32 | 6400 div 200 | 6000..6200 |
| `WINE_AGE_1` | 8 | 1600 div 200 | 1200..1400 |
| `WINE_AGE_2` | 17 | 3400 div 200 | 3000..3200 |
| `WINE_AGE_FULL` | 25 | 5000 div 200 | 4600..4800 |
| `CORN_STAGES_COUNT` / `WINE_STAGES_COUNT` | 7 / 4 | | etapy 0..6 / 0..3 |

**Mechanizm [I]** (`KM_Terrain.pas:5438-5473`): `UpdateState` co tick: `A := fAnimStep mod 200`, przetwarza kafle o indeksie liniowym `A, A+200, A+400, ...` (`K = A mod mapX + 1`, `I = A div mapX + 1`). Każdy kafel aktualizowany **raz na 200 ticków**, w fazie zależnej od jego indeksu. `FieldAge` rośnie o 1 dla `1..254`. Wiek startowy = 1, więc do progu 7 potrzeba 6 aktualizacji: pierwsza po 1..200 tickach, kolejne co 200, stąd zakresy (5*200 + 1..200 itd.). **[O]** Czas etapu ma ziarnistość 200 ticków (20 s), deterministyczną w funkcji pozycji kafla i licznika ticków. Wartości zmierzone w oryginalnym KaM (`KM_ResMapElements.pas:89-90`).

### Zboże: etapy (0..6)
Źródła: `SetField` (`KM_Terrain.pas:3415-3445`), `UpdateState` (`:5452-5461`), `GetCornStage` (`:5353-5376`).

| Etap | Opis | `FieldAge` | ID kafla | Obiekt | Kiedy | Źródło |
|---|---|---|---|---|---|---|
| 0 | puste, zaorane | 0 | **62** | usuwa tylko 58/59 jeśli były | koniec budowy pola | `:3422`, `KM_UnitTaskBuild.pas:535` |
| 1 | zasiane | 1 | **61** | bez zmiany | rolnik siewa (`SowCorn`, od razu, nie czeka na update) | `:3342-3347`, `:3423-3426` |
| 2 | młode siewki | 7 | **59** | brak | wzrost | `:5453`, `:3427-3430` |
| 3 | siewki | 11 | **60** | brak | wzrost | `:5454`, `:3431-3434` |
| 4 | mniejsze zielone zboże | 22 | **60** | **58** | wzrost | `:5455`, `:3435-3438` |
| 5 | dojrzałe | 32, od razu przeskok na **255** | **60** | **59** | wzrost ("Skip to the end") | `:5456-5460`, `:3439-3442` |
| 6 | po zbiorze | 0 | **63** | brak | zbiór | `CutCorn` `:3350-3358`, `:3443` |

- **[O]** Zbiór (`CutCorn`) tylko z etapu 5: `FieldAge := 0`, kafel 63, `Obj := OBJ_NONE`. Rolnik widzi wiek 0 jako "do zasiewu" (`:2553`) i zasiewa: 61, wiek 1. Cykl po pierwszym razie: 61 -> 59 -> 60 -> 60+58 -> 60+59 -> (zbiór) 63 -> (siew) 61. Kafel 62 pojawia się tylko raz, po budowie pola.
- `GetCornStage`: wiek 0 -> 6 jeśli kafel 63, inaczej 0; 1..6 -> 1; 7..10 -> 2; 11..21 -> 3; 22..30 -> 4; >=31 -> 5 (`:5366-5375`). **[I]** Wiek 31 zwraca etap 5, obiekt 59 pojawia się dopiero przy 32; bez znaczenia, bo zbiór wymaga 255.
- **[O]** Budowa pola przez robotnika (`TKMTaskBuildField.Execute`, `KM_UnitTaskBuild.pas:503-543`): pętla pracy (faza 2) powtórzona 10 razy po 11 ticków (`SetActionLockedStay(11, uaWork1)`; warunek `fPhase2 in [0,10]` to zbiór dwóch wartości); w 2. iteracji `ResetDigState`, w 6. usunięcie obiektu zboża/winorośli jeśli był (`WineOrCorn`), w 6. i 8. `IncDigState` (nakładki `toDig1`, `toDig2`); potem `SetField(ftCorn)` etap 0 (kafel 62). Ok. 110 ticków pracy + dojście. Pole zboża nie wymaga materiałów.

### Winnica: etapy (0..3)
Źródła: `SetField` (`:3447-3471`), `UpdateState` (`:5463-5472`), `GetWineStage` (`:5379-5389`).

| Etap | Opis | `FieldAge` | ID kafla | Obiekt | Źródło |
|---|---|---|---|---|---|
| (przed) | wykopane, bez winorośli | 0 | **55** | brak | `SetInitWine` `:2422-2430`, `KM_UnitTaskBuild.pas:403` |
| 0 | nowe owoce | 1 | **55** | **54** | `:3454-3457` |
| 1 | owoce zaczynają rosnąć | 8 | **55** | **55** | `:3458-3461`, `:5465` |
| 2 | owoce rosną | 17 | **55** | **56** | `:3462-3465`, `:5466` |
| 3 | gotowe do zbioru | 25, przeskok na **255** | **55** | **57** | `:3466-3469`, `:5467-5471` |

- **[O]** Etap winnicy to **obiekt** 54..57 (`GetWineStage` czyta `Obj`, `:5383-5388`); kafel 55 w całym cyklu.
- **[O]** Zbiór (`CutGrapes`, tylko etap 3): `FieldAge := 1`, `Obj := 54` (`:3361-3368`). Winorośl odrasta bez ponownego sadzenia: 1 -> 8 -> 17 -> 25.
- **[O]** Obiekty winorośli blokują ruch po przekątnej (`:2405-2406`, `:5416-5419`).
- **[O]** Budowa winnicy (`TKMTaskBuildWine`, `KM_UnitTaskBuild.pas:373-427`): faza 1 blokada kafla i zapotrzebowanie na 1 sztukę drewna, 48 ticków (12*4); fazy 2-3: po 24 ticki z `IncDigState`; faza 4: `ResetDigState` + `SetInitWine` (kafel 55, wiek 0), 30 ticków; faza 5: pętla 30-tickowa do przyniesienia drewna; faza 6: 88 ticków (11*8, `uaWork2`); faza 7: `SetField(ftWine)` (etap 0), 5 ticków.

### Co zostaje po zbiorze i po usunięciu pola
- **Po zbiorze zboża**: kafel 63, brak obiektu, wiek 0. **Po zbiorze winogron**: obiekt 54, wiek 1 (nie jest "puste pole").
- **Usunięcie pola w grze**: **[O, unverified]** gracz nie usuwa zbudowanych pól. Można tylko anulować *plan* pola (`gicBuildRemoveFieldPlan`, `KM_GameInputProcess.pas:1018`). `RemField` wołają: edytor map (`KM_MapEditor.pas:522,594,726,755,762`), `TrySetTileTerrain` przy zmianie typu kafla (`KM_Terrain.pas:817-822`), `ClearPlayerLand` przy usunięciu gracza (`:2346-2374`).
- **`RemField`** (`:2268-2333`): `TileOwner := -1`, `TileOverlay := toNone`, obiekt 54..59 -> `OBJ_NONE`, `FieldAge := 0`, aktualizacja płotów/passability/walkconnect. **[I] Nie zmienia ID kafla:** kafel zostaje 59..63 lub 55, więc `TileIsCornField` nadal zwraca `True` dla kafla bez nakładki. **[O, unverified]** Wygląd po `ClearPlayerLand` nie jest dla gracza dostępny; do decyzji, czy u nas pole znika do trawy. W `TrySetTileTerrain` nowy kafel nadpisuje pole (`:817-828`), oryginalny teren pod polem nie jest nigdzie przechowywany (w edytorze map jest osobne `CornOrWineTerrain`, `:3386`).
- **[O]** Na polu nie wolno stawiać domu (`tpBuild` wymaga braku pola, `:3794-3795`); `TileGoodForField` (`:1275-1284`): `Soil`, brak blokady, `tlNone`, brak nakładki drogowej, brak istniejącego pola, test wysokości. **[I]** Droga (`tpMakeRoads`, `:3808-3813`) nie sprawdza pola; `SetRoad` ustawia `TileOverlay := toRoad` i `FieldAge := 0` (`:2392-2419`), więc `TileIsCornField` = `False`, a kafel zostaje 59..63 (wizualnie niezweryfikowane).
- **[O]** `SetObject(58|59)` na polu ustawia etap pola zamiast obiektu (`:3148-3159`); drzewa nie sadzi się przy polu z góry/z lewej (`TileGoodToPlantTree`, `:1304-1310`).
- **Pola z mapy/skryptu**: etap = `obj - 54` (`KM_Hand.pas:990,997`), wiek losowy w obrębie etapu przy `aRandomAge` (`KM_Terrain.pas:3424-3441`).

---

## Q7. Spłaszczanie terenu pod domem przy budowie

### Kiedy
- **[O]** Wysokości zmieniają się w **fazie przygotowania placu** (kopanie fundamentu przez robotnika), nie w dalszych etapach budowy ani przy stawianiu planu. `SetHouse(..., hsFence)` przy planie nie zmienia wysokości (`KM_Houses.pas:569`, `KM_Terrain.pas:4641`); `SetHouse(hsBuilt)` po ukończeniu budowy (`KM_UnitTaskBuild.pas:878`, `KM_Houses.pas:821`) jest bez flagi flatten.
- **[O]** Wyjątek: dom ustawiony od razu jako zbudowany przy starcie mapy (poza edytorem) spłaszcza cały obszar naraz (`KM_Houses.pas:566`, `KM_Terrain.pas:4650-4670`, lista punktów `:4482-4493`) i usuwa obiekty w polu domu.
- **[O]** Droga też spłaszcza teren pod sobą przy budowie (`KM_UnitTaskBuild.pas:276`).

### Sekwencja (`TKMTaskBuildHouseArea.Execute`, `KM_UnitTaskBuild.pas:681-765`)
- **Kolejność kafli [O]**: lista `fCellsToDig` jest budowana wierszami od lewej do prawej po `BuildArea[I,K] <> 0` (`I,K = 1..4`; `X = locX + K - 3`, `Y = locY + I - 4`, `:571-580`), a robotnik bierze ją **od końca** (`fLastToDig` maleje, `:745`): zaczyna od prawego-dolnego kafla, kończy na lewym-górnym. Po każdym kaflu faza wraca do 2 (`:763-764`).
- Na kafel: faza 2 dojście (jeśli kafel nieosiągalny, zadanie kończy się, `:717-725`); faza 3 11 ticków bez spłaszczania; fazy 4 i 5 po 11 ticków + 1x `FlattenTerrain`; faza 6 11 ticków + 2x `FlattenTerrain` ("twice ... to ensure it really is flat", `:740`) + `tlDigged` (blokada przejścia) + dla kafla wejścia droga + `RemoveObject` (`:741-744`). **4 wywołania spłaszczenia na kafel, ok. 44 ticków pracy.**
- Faza 7 (po wszystkich kaflach): robotnik odchodzi z placu, `fHouseReadyToBuild := True` (`:747-756`). Dopiero wtedy dom przechodzi do `hbsWood` i powstają zapotrzebowania na drewno i kamień (`:633-640`).

### Formuła `DoFlattenTerrain(aLoc)` (`KM_Terrain.pas:4355-4468`)
`aLoc` = kafel (X,Y); wierzchołek (x,y) = lewy-górny róg kafla (x,y); wysokość `Land.Height` to Byte.

1. Średnia z 12 wierzchołków (`:4425-4428`):
```
              (X,Y-1)   (X+1,Y-1)
(X-1,Y)  (X,Y)    (X+1,Y)    (X+2,Y)
(X-1,Y+1)(X,Y+1)  (X+1,Y+1)  (X+2,Y+1)
              (X,Y+2)   (X+1,Y+2)
```
   Cztery środkowe (rogi samego kafla) liczą się zawsze, jeśli leżą w mapie. Osiem zewnętrznych tylko jeśli mają `tpFactor` (`:4393`). `tpFactor`: żaden z 4 kafli wokół wierzchołka nie ma rodzaju `tkIron, tkIronMount, tkGold, tkGoldMount, tkLava, tkAbyss, tkCustom`, i wszystkie 4 kafle leżą w mapie (`:1720-1741`, `:3847-3848`).
2. `avg = Round(suma / liczbaUwzględnionych)` (`:4429-4430`).
3. Dla każdego z 4 rogów kafla (X,Y), (X+1,Y), (X,Y+1), (X+1,Y+1), **jeśli** `CanElevateAt` (passability `tpElevate`, albo `aIgnoreCanElevate`, albo wierzchołek na prawej/dolnej krawędzi mapy, `:4381-4385`):
   `h' = Round(avg * 0.5 + h * 0.5)` (`Mix(avg, h, 0.5)`, `:4435-4455`; `src/utils/KromUtils.pas:351-354`).
   Zmieniają się więc **tylko 4 rogi jednego kafla** na wywołanie, każdy o połowę drogi do średniej.
4. `tpElevate` (wierzchołek): w mapie i **żaden z 4 kafli wokół niego nie ma `TileLock = tlHouse`** (zbudowany dom), `:3850-3862`. Plan (`tlFenced`) i wykopany plac (`tlDigged`) nie blokują ("can elevate fenced and dug houses though", `:3856`). **[O]** Zbudowane domy nie zmieniają wysokości przy budowie sąsiada, ale wierzchołki wspólne z nimi też nie.
5. Naprawa przechodniości: po zmianie dla 3x3 kafli wokół, jeśli kafel miał `tpWalk`, a `CheckHeightPass(hpWalking)` już nie przechodzi, rekurencyjnie `DoFlattenTerrain` na tym kafla (`:4458-4460`, `:4368-4379`); maks. głębokość 32, po głębokości 16 ignoruje `tpElevate` (`:4360-4365`). W edytorze map wyłączone (`:4375`).
6. Aktualizacje: światło (-2..+3), passability (3x3 wokół), walkconnect (`:4462-4467`).

### Interpretacja
- **[O]** Efekt: po przejściu przez wszystkie kafle plac domu jest płaski lub prawie płaski, a wierzchołki na jego brzegu są pociągnięte w stronę średniej (teren "łagodnieje" wokół domu); każdy wierzchołek wspólny dla kilku kafli jest zmieniany wielokrotnie. Zakres poza domem tylko przez wspólne rogi i naprawę przechodniości.
- **[O]** Warunek startowy: plan na zbyt stromym terenie nie powstaje (`CheckHeightPass(hpBuilding)` w `tpBuildNoObj`, `:3798`).
- **[I]** Remake liczy wysokość w `Single` z `Round` (zaokrąglanie bankierskie Delphi). W deterministycznej symulacji (int): `h' = round_half_even((avg + h) / 2)`; różnice o 1 względem Remake'a przy .5 nie są widoczne dla gracza.

---

## Otwarte pytania
1. Ilość jednostek na jedno wydobycie (`ResProductionX`) dla kamieniołomu i kopalń: w `houses.dat` (binarny, brak w checkoucie); komentarz "3 stone produced from each chunk" (`KM_TerrainDeposits.pas:80`) sugeruje 3 dla kamienia (unverified).
2. Progi `CheckHeightPass` (hpWalking/hpBuilding) nie rozpisane, poza zakresem Q7 (`KM_Terrain.pas:4866+`).
3. Wygląd kafla po `ClearPlayerLand`/`RemField` (ID zostaje 59-63/55): nieobserwowalne w normalnej grze; do decyzji projektowej, czy w naszej wersji pole znika do trawy.
