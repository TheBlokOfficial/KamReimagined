# Sprite'y obiektów mapy (`Trees.rxx`) i `mapelem.dat`: jak wyprowadzić nazwy semantyczne

Status: **częściowy**. Układ binarny, algorytm, tabele zahardkodowane i zbiory sprite'ów animowanych są ustalone. **Nie ustalono** wartości `Step[1]` dla ok. 177 obiektów statycznych (brak powłoki do odczytu binarnego `mapelem.dat`, patrz §9). Importer i tak czyta `mapelem.dat` sam, więc brak tej tabeli nie blokuje algorytmu, blokuje tylko listę oczekiwanych nazw do testów.

Skróty: `Ref` = `D:\Projekty\kam_remake_ref\src\`, `R` = `D:\Gry\KaM Remake Beta r16397\`, `E` = `R\Export\TreeAnim\`. Tagi: **[Obs]** = Observable, **[Int]** = Internal, "niezweryfikowane" = zgadnięte.

## 1. Układ `mapelem.dat` [Int, ale to format wejściowy importera]

Plik = 254 rekordy × 99 B, bez nagłówka, little-endian. **Zweryfikowano rozmiar**: plik w `R\data\defines\mapelem.dat` ma dokładnie 25146 B = 254 × 99 (test regexem `\A.{25146}\z` na pliku). Kod czyta 256 rekordów (`ELEMENT_SIZE = 99`, `Ref\res\KM_ResMapElements.pas:129-142`), więc rekordy 254 i 255 zostają wyzerowane (`Anim.Count = 0`, wszystkie flagi 0). `OBJECTS_CNT = 255` (`:49`), `fCount = size div 99 = 254` (`:143`).

| Offset | Typ | Pole | Znaczenie / użycie w Remake |
|---|---|---|---|
| 0 | `i16[30]` | `Anim.Step[1..30]` | **0-based** indeksy sprite'ów w `Trees.rxx`. Numer sprite'a w RXX/eksporcie = `Step[k] + 1` (`Ref\res\KM_ResExporter.pas:842`, `Ref\render\KM_RenderPool.pas:612`; komentarz o 0-indeksowaniu `KM_ResSprites.pas:334` dotyczy units, ale ta sama konwencja) |
| 60 | `i16` | `Anim.Count` | liczba klatek (1..30). `Count = 0` = obiekt niewidoczny (`KM_RenderPool.pas:604`) |
| 62 | `i32` | `Anim.MoveX` | w kodzie dla obiektów nieużywane (grep `Anim.Move[XY]` = 0 trafień); niezweryfikowane wartości |
| 66 | `i32` | `Anim.MoveY` | jw. |
| 70 | `LongBool` | `CuttableTree` | **nieużywane w logice Remake'a** (grep: tylko deklaracja i reset obiektu 63). Ścinalność wynika z tabeli `CHOPABLE_TREES` (§3) |
| 74 | `LongBool` | `DiagonalBlocked` | blokuje chód po przekątnej przez ten wierzchołek; drzewa i inne. `KM_Terrain.pas:2159-2168`, `KM_TerrainWalkConnect.pas:209`. Dodatkowo: dom nie może stać o 1 pole dalej (`KM_Terrain.pas:859-865`) [Obs] |
| 78 | `LongBool` | `AllBlocked` | blokuje całą przechodniość z wyjątkiem budowy (`KM_Terrain.pas:1278,3768-3841`) [Obs] |
| 82 | `LongBool` | `WineOrCorn` | rysuj 2 lub 4 sprite'y na polu (`KM_RenderPool.pas:574`) [Obs: wygląd]; także rozpoznanie pola uprawnego (`KM_Hand.pas:2193`, `KM_Terrain.pas:2226`) |
| 86 | `LongBool` | `CanGrow` | **nieużywane** (grep). Wzrost jest zahardkodowany (§3, §5) |
| 90 | `LongBool` | `DontPlantNear` | sąsiednie pola (8) nie przyjmą drzewa/pniaka (`KM_Terrain.pas:1294-1301`) [Obs] |
| 94 | `i8` | `Stump` | `-1` = zwykły obiekt. **Różne od -1 = obiekt "padającego drzewa"**: ukryty w palecie edytora (`KM_GUIMapEdTerrainObjects.pas:617-618`) i nie wolno go postawić (`KM_Terrain.pas:868-873`). Wartość (id pniaka) niezweryfikowana, kod jej nie czyta (pniak idzie z `CHOPABLE_TREES`) |
| 95 | `LongBool` | `CanBeRemoved` | "można zbudować na obiekcie" (komentarz `KM_ResMapElements.pas:22`): `KM_Terrain.pas:1248,1352,3805,4749`. `AllBlocked` + `CanBeRemoved` = nie przejdziesz, ale dom wolno (`ExportToText` `:210`) [Obs] |
| (poza plikiem) | enum 1 B | `KillByRoad` | z tabeli w kodzie `OBJ_KILL_BY_ROAD` (`:107-123`), patrz §6 |

Razem 60+2+4+4 = 70 B animacji (`KM_CommonTypes.pas:71-75`) + 5×4 + 4 + 1 ... dokładnie: 6 flag × 4 = 24, `Stump` 1, `CanBeRemoved` 4 → 99. LongBool w pliku: wartość prawda niezweryfikowana (0/1 czy -1); parsować jako `!= 0`.

**Nadpisanie w kodzie**: obiekt 63 jest po wczytaniu podmieniany na `Count=1, Step[1]=16` (czyli sprite 17), wszystkie flagi 0, `Stump=-1`, `CanBeRemoved=True` (`KM_ResMapElements.pas:147-156`). Importer musi zastosować to samo (wersja z pliku nie jest tym, co gracz widzi).

**ID obiektu = 0-based indeks rekordu**: zgodne z pętlą eksportu `for I := 0 to Count-1` (`KM_ResExporter.pas:834`) i z faktem, że `Step[1]` rekordu 69 = 244 (sprite 245, zweryfikowano zapytaniem na bajtach pliku: offset 69·99 = 6831, bajt 0xF4). Przy odczycie z `Utils\_KaM Editor` tablica jest 1-based (`KM_Unit1.pas:330`), nie mylić.

Ostatnie ID zarezerwowane: `OBJ_BLOCK = 61` (niewidzialna ściana; w edytorze czerwony kontur, `KM_RenderPool.pas:592-601`), `OBJ_INVISIBLE = 254` (obiekt bez atrybutów, służy do czyszczenia pola), `OBJ_NONE = 255` (`KM_TerrainTypes.pas:170-172`).

## 2. Zbiór sprite'ów `Trees.rxx` (251 szt.) [Obs: asset]

Id 1..255 bez czterech dziur: **37, 43, 44, 74** (dziury widoczne w `R\Export\Trees.rxx\` do id 104; łączna liczba 251 z `asset-inventory.md` §1 zgadza się z 255 − 4). Zob. też eksport `TreeAnim`: obiekty z `Count > 1` mają folder `E\<idObiektu>\`, obiekty z `Count = 1` leżą płasko bez id (`KM_ResExporter.pas:845-850`).

Rozkład (z globów `E`, sprawdzone):

| Grupa | Liczba sprite'ów | Id |
|---|---|---|
| Użyte w animacjach wieloklatkowych (77 obiektów) | **191** | 6-9, 11, 24, 27-33, 45-73 (z 61-66 zboże), 70-73, 75-173 poza statycznymi, 177-193, 196-201, 203-207, 209-220, 222-235, 239-243, 250-253 (pełna lista per obiekt w §4) |
| Tylko statyczne (obiekty `Count=1`) | **60** | 1-5, 10, 12-23, 25, 26, 34-36, 38-42, 105, 142-145, 150-154, 171-176, 194, 195, 202, 208, 221, 236-238, 244-249, 254, 255 |

Widoczne bezpośrednio w eksporcie jako płaskie (potwierdzone): 4, 5, 12, 17-23, 25, 26, 34-36, 38-42, 105, 176, 194, 195, 221, 238, 244-249, 254, 255. Pozostałe z 60 wyznaczono arytmetycznie (251 − 191); suma się zgadza.

Wyjątki sprite'ów:
- **254** to ikona "blokada" w edytorze (`KM_GUIMapEdTerrainObjects.pas:222,291`), nie obiekt. **255**: brak odniesienia w kodzie (niezweryfikowane; w eksporcie leży płasko, więc należy do jakiegoś obiektu statycznego).
- **17** to obiekt 63 (hack wyżej).
- Ikony pędzli edytora to sprite'y bezpośrednio (`KM_GUIMapEdTerrainObjects.pas:142-151`): drzewa 226, "wszystko" 34, kwiaty 14, grzyby 4, pniaki 26, martwe drzewa 39, kamienie 21, krzewy 143, kaktusy 173, ruiny 245. Użyteczne do kontroli wzrokowej (np. 245 = ruina 69, zgadza się z odczytem pliku).
- **Sprite'y są współdzielone** między obiektami (patrz §4): 27/70/71 są ramkami sadzonek aż 4 gatunków (obiekty 88, 97, 102, 107), 225-227 dla 5 gatunków sosen, itd. Importer nie może nazywać po sprite'cie "należącym do jednego obiektu".
- Pivot/rozmiar/cień: sprite'y mają tylko cień alfa (`KM_ResSprites.pas:341` `ssOnlyShadow` dla rxTrees); pozycja = `pivot` z RXX względem wierzchołka pola (`KM_RenderPool.pas:616-621`). Pivot rysowany jest per-ramka, ale wysokość terenu liczona z ramki `Step[1]` (`:612,618-619`).

## 3. Tabele zahardkodowane (jedyne źródło znaczenia drzew) [Obs]

### 3.1 `CHOPABLE_TREES` (`KM_ResMapElements.pas:61-78`)

Kolumny `TKMChopableAge = (caAge1, caAge2, caAge3, caAgeFull, caAgeFall, caAgeStump)` (`KM_ResTypes.pas:8`). Wartości to **ID obiektów** (nie sprite'ów). Kolumna `Sprity` pochodzi z eksportu `E` (zbiór ramek folderu; **kolejność ramek niepewna**, bo glob jest sortowany po czasie zapisu, importer bierze ją z `Step[]`).

| # | Podłoże (`:62-73`; wybór `KM_Terrain.pas:3031-3043`) | Age1 (sadzonka) | Age2 | Age3 | Full (do ścięcia) | Fall (padanie) | Stump (obiekt) |
|---|---|---|---|---|---|---|---|
| 1 | trawa | 88 {27,70,71} | 89 {129-131} | 90 {132-134} | **90** | 91 {189-193} | 37 |
| 2 | trawa | 97 {27,70,71} | 98 {129-131} | 99 {132-134} | 100 {28-30} | 101 {239-243} | 41 |
| 3 | trawa | 102 {27,70,71} | 103 {129-131} | 104 {132-134} | 105 {31-33} | 106 {183-188} | 45 |
| 4 | trawa | 107 {27,70,71} | 108 {129-131} | 109 {135-137} | 110 {67-69} | 111 {203-207} | 41 |
| 5 | trawa | 112 {11,24} | 113 {85-87} | 114 {82-84} | **114** | 115 {215-220} | 25 |
| 6 | trawa | 116 {11,24} | 117 {85-87} | 118 {82-84} | 119 {75-77} | 120 {209-214} | 25 |
| 7 | trawa i żółta | 92 {72,73} | 93 {120-122} | 94 {117-119} | 95 {91-93} | 96 {100-104} | 49 |
| 8 | tylko żółta ziemia | 121 {72,73} | 122 {126-128} | 123 {123-125} | 124 {94-96} | 125 {6-9} | 64 |
| 9 | ziemia (sosny) | 149 {225-227} | 150 {115,116} | 151 {222-224} | **151** | 152 {233-235} | 29 |
| 10 | sosny | 153 {225-227} | 154 {115,116} | 155 {112-114} | **155** | 156 {177-182} | 29 |
| 11 | sosny | 157 {225-227} | 158 {115,116} | 159 {112-114} | 160 {106-108} | 161 {196-201} | 33 |
| 12 | sosny | 162 {225-227} | 163 {115,116} | 164 {222-224} | 165 {88-90} | 166 {228-232} | 33 |
| 13 | sosny | 167 {225-227} | 168 {115,116} | 169 {222-224} | 170 {97-99} | 171 {228-232} | 33 |

Komentarze w kodzie: wiersze 1 i 2 "bardzo podobne, różnią się detalem i kierunkiem padania" (`:63-64`), wiersze 5 i 6 tak samo (`:68-69`). Wiersze 1-6 = podłoże trawiaste, 7 = trawa+żółte, 8 = tylko żółte, 9-13 = "dirt (pine trees)". Nazw gatunków (dąb, brzoza…) kod **nie** zawiera.

Wybór drzewa przy sadzeniu: wiersz losowany z 1..7 (trawa), 7..8 (żółta), 9..13 (sosny), `KM_Terrain.pas:3040-3043`; RMG dzieli inaczej (patrz §3.4).

Kolumna Age1/2/3 używana przy wzroście, `Fall`: `FallTree` wstawia na polu obiekt `Stump` i dopisuje do listy `FallingTrees` obiekt `Fall` z numerem kroku startu (`KM_Terrain.pas:3238-3243`). Po `Count-1` krokach (`:5435`) `ChopTree` zdejmuje animację; pole zostaje z pniakiem. Animacja padania nie jest zapętlona (`RenderMapElement1(..., aLoopAnim=False)`, `KM_RenderPool.pas:500`).

### 3.2 Czasy wzrostu [Obs]

`TERRAIN_PACE = 200` (`KM_Defaults.pas:17`): każde pole jest aktualizowane co 200 ticków (`KM_Terrain.pas:5439-5491`). Progi w `KM_ResMapElements.pas:81-101` dzielone `div 200`, w tickach:

| Co | Próg (ticki) | Skutek |
|---|---|---|
| Drzewo Age1 → Age2 | 2400 | obiekt `CHOPABLE_TREES[w, caAge2]` (`KM_Terrain.pas:5485`) |
| Age2 → Age3 | 5000 | `caAge3` (`:5486`) |
| Age3 → Full | 8000 | `caAgeFull`; drwal może ściąć od `TREE_AGE_FULL` (`KM_UnitTaskMining.pas:205`) |
| Zboże: wysiew → młode | 1400 | teren 59, bez obiektu (`KM_Terrain.pas:5453`) |
| → siewki | 2200 | teren 60 (`:5454`) |
| → "zielonkawe" | 4400 | teren 60 + obiekt 58 (`:5455`) |
| → dojrzałe | 6400 | teren 60 + obiekt 59 (`:5456-5459`) |
| Winorośl 54 → 55 | 1600 | (`:5465`; w oryginalnym KaM tyle co zboże, komentarz `:95`) |
| 55 → 56 | 3400 | (`:5466`) |
| 56 → 57 (zbiór) | 5000 | (`:5467-5469`) |

Mapa wczytana zakłada wiek drzewa z obiektu: Age2 → `TREE_AGE_1`, Age3 → `TREE_AGE_2`, Full → `TREE_AGE_FULL` (`:536-538`, `:907-909`).

### 3.3 Pola uprawne: obiekty a etapy [Obs] (`KM_Terrain.pas:3421-3444, 5359-5375`)

| Etap zboża | Teren (kafel) | Obiekt | Uwagi |
|---|---|---|---|
| 0 puste pole | 62 | brak | |
| 1 zasiane | 61 | brak | `SowCorn` (`:3342-3347`) |
| 2 młode siewki | 59 | brak | |
| 3 siewki | 60 | brak | |
| 4 mniejsze zielonkawe | 60 | **58** (3 klatki, sprite'y 61-63) | `CORN_STAGE5_OBJ_ID` nazwa myląca (`KM_TerrainTypes.pas:179`) |
| 5 dojrzałe | 60 | **59** (3 klatki, 64-66) | gotowe do żniw; `CutCorn` wymaga etapu 5 (`:3352`) |
| 6 skoszone | 63 | brak | `CutCorn` ustawia teren 63 i `Obj=255` (`:3355-3357`) |

| Etap winorośli | Teren | Obiekt (4 klatki każdy) | Sprite'y |
|---|---|---|---|
| 0 nowe owoce | `WINE_TERRAIN_ID = 55` | **54** | 45-48 |
| 1 zaczynają rosnąć | 55 | **55** | 49-52 |
| 2 rosną dalej | 55 | **56** | 53-56 |
| 3 gotowe do zbioru | 55 | **57** | 57-60 |

`CutGrapes` cofa do obiektu 54 i `FieldAge=1` (`:3366-3367`). `ObjectIsCorn = [58..59]`, `ObjectIsWine = [54..57]` (`KM_ResMapElements.pas:295-304`). Usunięcie pola zabija obiekty 54..59 (`KM_Terrain.pas:2280,2318`).

Rysowanie [Obs]: obiekty z `WineOrCorn=True` rysowane są jako kilka sprite'ów na jednym polu (`KM_RenderPool.pas:631-679`): winorośl (54-57, `aIsDouble`) = 2 sprite'y w pozycjach (x−0.75, y−0.6) z krokiem `animStep` oraz (x−0.25, y−0.6) z `animStep+1`; pozostałe (58, 59) = 4 sprite'y w (−0.75,−0.75) `a`, (−0.25,−0.75) `a+1`, (−0.75,−0.25) `a+1`, (−0.25,−0.25) `a`. Jedna klatka animacji = jeden sprite z `Step[(a mod Count)+1]`. Kierunek: importer eksportuje **jedną klatkę na sprite**, a układ 2/4 sprite'ów to reguła silnika (do spisania w definicji obiektu, nie w nazwie pliku).

### 3.4 Listy grup obiektów (kategoryzacja statycznych i zwykłych) [Obs]

Źródło: `Ref\terrain\KM_TerrainPainter.pas:242-249` (pędzle edytora) i `Ref\terrain\KM_RandomMapGenerator.pas:3564-3578` (generator map). Oba sprzeczne w kilku miejscach (flagowane).

| Kategoria | Obiekty (ID) | Źródło |
|---|---|---|
| Kamienie (stones) | 0, 1, 2, 3, 4, 8, 9 (pędzel); RMG dodaje 68 | `TerrainPainter:243`, `RMG:3565` |
| Krzewy/krzaki (shrub/bush) | 210, 211, 212, 213, 214, 215 (pędzel `RandomBush`); RMG: 5, 6, 7 + 210-215 ("oShrub") | `TerrainPainter:245`, `RMG:3566` |
| Gałęzie/drobne pniaki (branch) | 10-16 (RMG dodaje 38, 42, 43, 46) | `RMG:3567`, `TerrainPainter:249` |
| Grzyby | 17, 18, 19, 21 (RMG dodaje 251) | `TerrainPainter:242`, `RMG:3568` |
| Kwiaty | 22, 23, 24 (RMG dodaje 249, 250) | `TerrainPainter:244`, `RMG:3569` |
| Pniaki (stumps) | 25, 26, 27, 29, 30, 31, 33, 34, 35, 37, 38, 39, 41, 42, 43, 45, 46, 47, 49, 50, 51, 64, 65, 66 oraz 10-16 | `TerrainPainter:249` |
| Pniaki powstające po ścięciu | 25, 29, 33, 37, 41, 45, 49, 64 | kolumna Stump §3.1 |
| Kukurydza/winorośl | 54-57, 58-59 | §3.3 |
| Trawy/chwasty (RMG "oGrass") | 58, 59, 60, 62, 63 | `RMG:3570` (nazwa zgadnięta z RMG; wygląd niezweryfikowany) |
| Ruiny (debris) | 68-73 | `TerrainPainter:247`, `RMG:3571`, pozostałość po domu `KM_Terrain.pas:4936` (`68 + KaMRandom(6)`) |
| Martwe drzewa (dead) | 190, 191, 192, 193, 194 (RMG: 190-193, 195, 196) | `TerrainPainter:248`, `RMG:3572` |
| Palmy | 200-206 (po 4 klatki) | `RMG:3577`, zbiory sprite'ów §4 |
| Kaktusy | 216, 217, 218, 219, 220 | `TerrainPainter:246`, `RMG:3576` |
| Drzewa tropikalne | 112-114, 116-119, 121-124 | `RMG:3575` (wiersze 5, 6, 8 z §3.1) |
| Drzewa liściaste (RMG "oTree") | 88-90, 92-95, 97-100, 102-105, 107-110 | `RMG:3573` |
| Iglaki (RMG "oConifer") | 149-151, 153-155, 157-160, 162-165, 167-170, **172** | `RMG:3574`; 172 nie występuje w `CHOPABLE_TREES` (sprite'y 109-111, 3 klatki) |
| "Water types" RMG | 31-37 | `RMG:3578`. **Sprzeczne** z listą pniaków pędzla (31, 33, 34, 35, 37 to pniaki). Nazwa RMG to prawdopodobnie błąd lub inny sens: oznaczyć jako pniaki za `CHOPABLE_TREES` (33, 37 to pewne pniaki) |

Obiekty bez żadnej wzmianki w kodzie: 20 (występuje w listach Grass/Moss jako roślina), 28, 32, 36, 40, 44, 48, 52, 53, 74-87, 126-189 (z wyjątkiem animowanych drzew), 195-199 (195-196 martwe wg RMG), 207-209, 221-248, 252, 253. Dla nich importer ustawia nazwę ogólną (§7, krok 8).

Dodatkowa wskazówka: obiekty "szerokie" (stoją między polami): `OBJ_MIDDLE_X = [8,9,54..61,80,81,212,213,215]`, `OBJ_MIDDLE_Y = [... 1..5,10..12,17..19,21..24,63,126,210,211,249..253]` (`KM_TerrainSelection.pas:712-713`); to lista obiektów, które przy rotacji/odbiciu zaznaczenia nie są przesuwane. Pomocne do grupowania (np. 80, 81, 126, 210, 211, 249-253 to małe dekoracje).

## 4. Obiekty animowane: zbiory sprite'ów (z `E`, 77 obiektów) [Obs]

Liczba klatek = liczba plików w folderze. Kolejność ramek: z `Step[]`.

| Obiekty | Klatek | Sprite'y | Rola |
|---|---|---|---|
| 54 / 55 / 56 / 57 | 4 | 45-48 / 49-52 / 53-56 / 57-60 | winorośl etap 0/1/2/3 |
| 58 / 59 | 3 | 61-63 / 64-66 | zboże etap 4/5 |
| 60 oraz 62 | 4 | 250-253 (identyczne) | niezidentyfikowane, animowana roślinność (niezweryfikowane wzrokiem) |
| 88, 97, 102, 107 | 3 | 27, 70, 71 | wspólna sadzonka drzew z wierszy 1-4 |
| 89, 98, 103, 108 | 3 | 129-131 | wspólny etap Age2 wierszy 1-4 |
| 90, 99, 104 | 3 | 132-134 | wspólny etap Age3 wierszy 1-3 |
| 109 | 3 | 135-137 | Age3 wiersza 4 |
| 100 / 105 / 110 | 3 | 28-30 / 31-33 / 67-69 | pełne drzewo wierszy 2/3/4 |
| 91 / 101 / 106 / 111 | 5 / 5 / 6 / 5 | 189-193 / 239-243 / 183-188 / 203-207 | padanie wierszy 1-4 |
| 112, 116 | 2 | 11, 24 | sadzonki wierszy 5, 6 |
| 113, 117 | 3 | 85-87 | Age2 wierszy 5, 6 |
| 114, 118 | 3 | 82-84 | Age3 wierszy 5, 6 |
| 119 | 3 | 75-77 | pełne drzewo wiersza 6 |
| 115 / 120 | 6 / 6 | 215-220 / 209-214 | padanie wierszy 5/6 |
| 92, 121 | 2 | 72, 73 | sadzonki wierszy 7, 8 |
| 93 / 94 / 95 / 96 | 3/3/3/5 | 120-122 / 117-119 / 91-93 / 100-104 | wiersz 7 Age2/Age3/Full/Fall |
| 122 / 123 / 124 / 125 | 3/3/3/4 | 126-128 / 123-125 / 94-96 / 6-9 | wiersz 8 Age2/Age3/Full/Fall |
| 149, 153, 157, 162, 167 | 3 | 225-227 | wspólna sadzonka sosen |
| 150, 154, 158, 163, 168 | 2 | 115, 116 | wspólny Age2 sosen |
| 151, 164, 169 | 3 | 222-224 | Age3 wierszy 9, 12, 13 |
| 155, 159 | 3 | 112-114 | Age3 wierszy 10, 11 |
| 160 / 165 / 170 | 3 | 106-108 / 88-90 / 97-99 | pełna sosna wierszy 11/12/13 |
| 152 / 156 / 161 / 166, 171 | 3 / 6 / 6 / 5, 5 | 233-235 / 177-182 / 196-201 / 228-232 | padanie wierszy 9/10/11/12, 13 |
| 172 | 3 | 109-111 | duża sosna spoza tabeli wzrostu |
| 200 / 201 / 202 / 203 / 204 / 205 / 206 | 4 | 167-170 / 138-141 / 146-149 / 159-162 / 163-166 / 78-81 / 155-158 | palmy (7 wariantów) |

Sprawdzone arytmetycznie: wszystkie ID padających drzew (91, 96, 101, 106, 111, 115, 120, 125, 152, 156, 161, 166, 171) są wieloklatkowe, a ich liczba klatek (4-6) to długość animacji padania w krokach (`KM_Terrain.pas:5435`).

## 5. Rozbieżności w eksporcie, o których trzeba pamiętać

- Kolejność plików w folderze eksportu **nie jest** kolejnością klatek (np. folder 88 daje 27, 71, 70 przy sortowaniu po czasie zapisu). Test importera na `E` musi porównywać **zbiory**, nie ciągi.
- Eksport zapisuje sprite do tego samego pliku wielokrotnie, jeśli wiele obiektów go dzieli; liczba plików w `E` (321 PNG) jest większa niż liczba unikalnych sprite'ów (251).
- Statyczne obiekty (`Count = 1`) leżą płasko bez id obiektu (`KM_ResExporter.pas:849-850`). Dlatego znaczenie sprite'ów 1-5, 10, 12-26, 34-42 itd. można ustalić **tylko** z `mapelem.dat` plus listami z §3.4 plus oględzin wzrokowych.

## 6. `KillByRoad` (poza plikiem) [Obs]

Tabela 256 bajtów w `KM_ResMapElements.pas:107-123`: `0 = kbrNever`, `1 = kbrNWCorner` (obiekt znika, gdy wszystkie 4 pola wokół wierzchołka NW mają drogę, `KM_Terrain.pas:3317-3331`), `2 = kbrWest` (znika, gdy pole na zachód ma drogę, `:3311-3338`). Wartości niezerowe:

- `kbrNWCorner` (1): 0, 6, 7, 13, 14, 15, 16, 20, 25-31, 32-45, 53, 55-58, 134, 136-139.
- `kbrWest` (2): 1-5, 10-12, 17-19, 21-24, 54, 130, 131, 141-143.
- Reszta 0 (m.in. 8, 9, 46-52, 59-127, 132, 133, 135, 140, 144-255).

(Dekodowanie z wierszy po 16: wiersz 0-15 = `1,2,2,2,2,2,1,1,0,0,2,2,2,1,1,1`; 16-31 = `1,2,2,2,1,2,2,2,2,1,1,1,1,1,1,1`; 32-47 = czternaście `1` potem `0,0`; 48-63 = `0,0,0,0,0,1,2,1,1,1,1,0,0,0,0,0`; 128-143 = `0,0,2,2,0,0,1,0,1,1,1,1,0,2,2,2`.) Wartość pomocnicza dla kategoryzacji: kamienie 0, 8, 9 ... przy czym 8, 9 nigdy nie znikają (to duże głazy).

## 7. Algorytm mapowania (dla importera)

Wejście: `mapelem.dat`, `Trees.rxx` (+ `Trees_a.rxx` dla cieni/pivotów), stałe z §3. Wyjście: `assets_src/trees/<encja>/...` + plik definicji (JSON) per encja, zgodnie z ADR-0003 pkt 2.

1. **Wczytaj** 254 rekordy; dla ID 254-255 wstaw rekord pusty. Zastosuj nadpisanie obiektu 63 (§1). Wczytaj `KillByRoad` z tabeli §6.
2. **Sprite'y**: wczytaj 251 sprite'ów, numer = 1-based id z RXX (dziury 37, 43, 44, 74 puste).
3. **Klasyfikacja obiektu** (pierwszy pasujący warunek wygrywa; "tożsamość" zawsze przez tablice z kodu, nie przez heurystyki obrazu):
   1. ID ∈ `CHOPABLE_TREES` (13 wierszy × 6 kolumn): encja drzewa `row_NN`, etap wg kolumny.
   2. ID ∈ 54..59: pola uprawne (§3.3).
   3. ID ∈ 200..206: palmy; 172: duża sosna; 112-125 wg wiersza (§3.1) mają już etap.
   4. ID ∈ {61, 254, 255}: **nie eksportuj sprite'ów** (61 = ściana edytora, 254 = niewidzialny, 255 = brak).
   5. ID ∈ list z §3.4 (stones, bushes, mushrooms, flowers, stumps, ruins, dead trees, cactus, grass): kategoria wg listy, **wariant = pozycja ID w swojej liście**.
   6. `Stump != -1` bez dopasowania do 3.1: zgłoś jako "padające drzewo nieznane" (nie powinno się zdarzyć).
   7. `Count == 0` lub `Step[1] == 0`: pomiń (jak eksport, `KM_ResExporter.pas:837`).
   8. Inaczej: kategoria `misc`, nazwa `object_<id>`; flagi z rekordu wpisz do JSON.
4. **Sprite'y współdzielone**: dla każdego sprite'a utrzymaj mapę `spriteId -> pierwsza encja (po rosnącym ID obiektu)`. Pierwszy właściciel zapisuje plik PNG, wszystkie następne encje dostają w JSON-ie odwołanie (alias) do tej samej ścieżki. Dzięki temu np. sadzonka 27/70/71 powstaje raz jako `trees/shared/sapling_a/00..02.png`, a drzewa z wierszy 1-4 w JSON-ie wskazują na nią. Alternatywa: zdublowane PNG per encja (prostsze, +~25% plików: 321 vs 251 w eksporcie). **Decyzja dla architekta**.
5. **Etapy drzew**: dla wiersza r tworzysz katalogi `sapling` (Age1), `young` (Age2), `grown` (Age3), `mature` (AgeFull), `felling` (AgeFall), oraz odwołanie do pniaka (obiekt `Stump`). Gdy Age3 i Full to ten sam obiekt (wiersze 1, 5, 9, 10: §3.1 pogrubione), `grown` i `mature` wskazują ten sam zestaw (alias), co daje jeden zbiór klatek, ale dwa wpisy etapu w JSON-ie wzrostu. Czasy wzrostu §3.2 wchodzą do definicji gry (dane), nie do nazwy.
6. **Klatki**: `NN.png` = `NN = k − 1` zero-padded do 2 cyfr, `k = 1..Count`, sprite = `Step[k] + 1`. Dla `WineOrCorn` zapisz w JSON-ie `layout: "grapes2"` (54-57) lub `"quad"` (58, 59) i offsety z §3.3.
7. **Pivot i cień**: z RXX (pivot X/Y, rozmiar) i `Trees_a.rxx` (alfa-cień); opcjonalnie kontrolnie `E\<id>\*.txt`.
8. **Statyczne/nieopisane**: nazwij `misc/object_<id>/00.png` i zostaw do ręcznej korekty w pliku nadpisań `trees_names.json` (mapa `objectId -> {category, variant}`), wczytywanej po klasyfikacji. Nazwy nadpisane ręcznie wymagają jednorazowych oględzin ~60 sprite'ów (§2).
9. **Sprite'y nieprzypisane**: wszystko, czego nie zużył żaden obiekt po krokach 1-8, trafia do `trees/_unused/<id>.png` + ostrzeżenie (oczekiwane: 254 i prawdopodobnie 255).
10. **Kontrola**: porównaj zbiór sprite'ów encji z folderami `E\<id>\` (zbiory, nie kolejność) oraz ikony pędzli §2 (226, 34, 14, 4, 26, 39, 21, 143, 173, 245).

## 8. Proponowany schemat nazw (`assets_src/trees/...`) [propozycja]

Nazwy gatunków wymagają oględzin 13 obrazków (nie wykonano). Do czasu oględzin: neutralne nazwy pochodne od komentarzy w kodzie.

| Ścieżka | Zawartość |
|---|---|
| `trees/broadleaf_01/{sapling,young,grown,mature}/NN.png` ... `broadleaf_06` | wiersze 1-6 |
| `trees/broadleaf_07` | wiersz 7 (trawa+żółta) |
| `trees/yellowland_01` | wiersz 8 (tylko żółta ziemia) |
| `trees/pine_01` ... `pine_05` | wiersze 9-13 |
| `trees/<row>/felling/NN.png` | padanie |
| `trees/shared/sapling_a` (27,70,71), `sapling_b` (11,24), `sapling_c` (72,73), `sapling_pine` (225-227), `young_pine` (115,116) | współdzielone etapy (jeśli aliasować) |
| `trees/stumps/stump_<id>.png` | pniaki (25-27, 29-31, 33-35, 37-39, 41-43, 45-47, 49-51, 64-66; w tym 8 "po ścięciu") |
| `trees/branches/branch_<id>`, `trees/stones/stone_<id>`, `trees/bushes/bush_<id>`, `trees/flowers/flower_<id>`, `trees/mushrooms/mushroom_<id>`, `trees/dead/dead_tree_<id>`, `trees/cactus/cactus_<id>`, `trees/ruins/ruin_<id>`, `trees/grass/grass_<id>` | kategorie z §3.4; `<id>` = ID obiektu Remake'a w nazwie katalogu (stabilne, przydatne do mapowania map `.map`) |
| `trees/palms/palm_01..07/NN.png` | obiekty 200-206 |
| `trees/fields/grapes/stage_0..3/NN.png` | obiekty 54-57 |
| `trees/fields/corn/stage_4`, `stage_5` | obiekty 58, 59 (stage 0-3 i 6 to kafle terenu, nie obiekty) |
| `trees/misc/object_<id>` | reszta |
| `trees/_editor/block_icon.png` | sprite 254 (ikona edytora, wątpliwe czy potrzebne) |

Uwaga: JSON mapy obiektów musi zachować **oryginalne ID obiektu**, bo mapy `.map` i `CHOPABLE_TREES` odwołują się numerycznie (`data-formats.md` §5).

## 9. Czego nie ustalono i jak domknąć

| Brak | Jak domknąć |
|---|---|
| Wartości `Step[1..Count]`, `Count` i flag dla ~177 obiektów statycznych | Brak narzędzia do odczytu pliku binarnego w tej sesji; `Grep` na pliku działa tylko jako wyrocznia tak/nie (NUL jest tam zamieniany, więc dopasowanie `\x00` zawodzi, trzeba pisać `.`). Domknięcie: skrypt (Python `-I`) wypisujący 254 rekordy lub `TKMResMapElements.ExportToText` Remake'a (tylko Anim.Count/flagi, **bez** Step) |
| Zgodność kolejności ramek z `Step[]` | tym samym skryptem; do tego czasu §4 podaje zbiory |
| Prawdziwa wartość LongBool (1 vs −1) | skrypt; parsować `!= 0` |
| Znaczenie `Stump` w pliku (czy to id pniaka) | skrypt: porównać `Stump` obiektów 91, 96, ... z kolumną Stump z §3.1 (oczekiwane 37, 49, 41, 45, 41, 25, 25, 64, 29, 29, 33, 33, 33) |
| Gatunki drzew po wyglądzie | oględziny 13 sprite'ów pełnego drzewa: 90, 100, 105, 110, 114, 119, 95, 124, 151, 155, 160, 165, 170 (ich pierwszy sprite `Step[1]+1`) |
| Obiekty 60 i 62 (sprite 250-253) i 63 (sprite 17) | oględziny |
| Sprzeczność RMG "oWaterTypes 31-37" vs pniaki | oględziny sprite'ów + `Step[1]` obiektów 31-37 |
| Co robią obiekty 20, 28, 32, 36, 40, 44, 48, 52, 53, 74-87, 126-148 | skrypt + oględziny |
| Czy wersje HD (`Steam\hd\data\defines\mapelem.dat`) mają te same ID | do porównania (`asset-inventory.md` §5) |

## 10. Podsumowanie dla `design-reviewer`

- **Obserwowalne**: tabela `CHOPABLE_TREES` (13 gatunków × 5 etapów + pniak), czasy wzrostu (2400/5000/8000 ticków; zboże 1400/2200/4400/6400; winorośl 1600/3400/5000), etapy pól 54-59 i teren, zasady `KillByRoad`, `DontPlantNear`, `DiagonalBlocked`, `AllBlocked`, `CanBeRemoved`, rozkład 2/4 sprite'ów na polu uprawnym.
- **Wewnętrzne**: `CanGrow`, `CuttableTree`, `Anim.MoveX/Y` nie są używane; nie przenosić. `Stump` w pliku to znacznik "padające drzewo".
