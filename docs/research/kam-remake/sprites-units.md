# Sprite'y jednostek (`Units.rxx`): wyprowadzanie nazw semantycznych z `unit.dat`

Cel: importer ma nadać każdemu sprite'owi z `Units.rxx` nazwę typu `units/serf/walk/n/03.png` na podstawie `unit.dat` i stałych zahardkodowanych w kodzie Remake.
Referencja: `D:\Projekty\kam_remake_ref` (ścieżki `src/...` poniżej są względem niego). Próbki z `D:\Gry\KaM Remake Beta r16397\`.
Znaczniki: **Observable** (widoczne dla gracza), **Internal** (jak robi to Remake, kontekst dla design-reviewera), **unverified** (domysł).

**Źródła wartości:** wartości z `unit.dat` mierzy czytnik `data::readUnitDat` w teście na prawdziwym pliku (sek. 10). Układ binarny pochodzi z kodu loadera, a pokrycie referencji liczone jest z eksportu `Export\UnitAnim\`, który Remake wygenerował z tych samych tabel. Punkty, których nie rozstrzygnięto, są w sekcji 9.

## 1. Streszczenie

| Fakt | Wartość | Źródło |
|---|---|---|
| Rozmiar `unit.dat` | 15 680 + 41 × 7 898 = **339 498 B**, zgodny z plikiem | `KM_ResUnits.pas:686-705`, wyliczenie w sek. 2; pomiar: `tests/data/units_kam_remake_test.cpp` |
| Rekordów jednostek w pliku | 41 (36 używanych przez Remake, 5 pomijanych) | `KM_ResUnits.pas:688,146-157,702-705` |
| Tabele animacji | `SerfCarry[28][8]` + 41 × `[14 akcji][8 kierunków]` | `KM_ResUnits.pas:31,104,699` |
| Wpis animacji `TKMAnimLoop` | 70 B: `i16 Step[30]`, `i16 Count`, `i32 MoveX`, `i32 MoveY` | `src/common/KM_CommonTypes.pas:71-75` |
| Indeks sprite'a w RXX | `id = Step + 1` (1-based), `Step = -1` oznacza brak | `KM_ResExporter.pas:385-389`, `KM_ResInterpolation.pas:97` |
| Sprite'ów w `Units.rxx` (z obrazem) | **8 696** (id 1..9270; m.in. id 18 puste) | Glob `Export\Units.rxx\3_NNNN.png` = 8696 plików |
| Sprite'y bez referencji w żadnej tabeli czytanej przez Remake | **1 022** (11,8 %) | `Export\UnitAnim\_Unused\` (sek. 7) |
| Sprite'y z referencją | **7 674** (88,2 %): 7 610 z tabel + 64 myśli (zahardkodowane) | wyliczenie: 8696 - 1022; 64 z `KM_ResUnits.pas:184-186` |
| Maksymalne id w `Units.rxx` | 9270 | `Export\Units.rxx\3_9270.png` istnieje, brak 9271+ (próba glob) |
| Machiny oblężnicze | sloty 28 i 29 `unit.dat` mają pełne dane animacji i statystyk; zakres id 8001..9270 | sek. 2.1, 3.3, 7 |

Wniosek: **7 674 sprite'y dostają nazwę z tabel**, 1 022 wymaga decyzji (nazwa `_unreferenced`, albo nazwa po sparsowaniu pomijanych slotów machin oblężniczych).

## 2. Binarny układ `unit.dat` (Internal, ale wiążący dla importera)

Little-endian, `packed`, bez nagłówka, bez markerów. Czytane jako jedna sekwencja (`KM_ResUnits.pas:699-705`).

| Offset | Rozmiar | Zawartość |
|---|---|---|
| 0 | 15 680 | `SerfCarry[ware 0..27][dir 0..7]` = 28 × 8 × 70 B (`:104,699`). Indeks wiersza: `TKMWareType` od `wtTrunk` do `wtFish` (`KM_ResTypes.pas:29-30`), czyli wartość enuma minus 1 |
| 15 680 + i × 7 898 | 7 898 | rekord jednostki o indeksie pliku `i` (0..40) |

Rekord jednostki (7 898 B = 22 + 7 840 + 36, zgodne z `:16-40,275-280`):

| Offset w rekordzie | Rozmiar | Pole |
|---|---|---|
| 0 | 22 | `TKMUnitSpecLegacy`: `i16` HitPoints, Attack, AttackHorse, x4, Defence, Speed, x7, Sight; `i8` x9, x10; `i16` CanWalkOut, x11 (`:16-29`). Statystyki, nie sprite'y |
| 22 | 7 840 | `TKMUnitSprite = array [TKMUnitActionType, dirN..dirNW] of TKMAnimLoop` = 14 × 8 × 70 (`:31`). Kolejność: akcja zewnętrznie, kierunek wewnętrznie |
| 7 862 | 36 | `TKMUnitSprite2 = array[1..18] of i16`, komentarz "Sound indices vs sprite ID" (`:40`). Remake czyta, ale nigdzie nie używa (`grep fUnitSprite2`: tylko `:49,279`). Internal, pomijamy |

Wpis `TKMAnimLoop` (`KM_CommonTypes.pas:71-75`):

| Offset | Typ | Pole | Znaczenie |
|---|---|---|---|
| 0 | `i16[30]` | `Step` | indeksy sprite'ów 0-based; `-1` = nieużywany krok |
| 60 | `i16` | `Count` | liczba klatek pętli, 0..30 |
| 62 | `i32` | `MoveX` | przesunięcie px; **używane tylko dla `SerfCarry`** (`KM_RenderPool.pas:1105-1106`). Dla animacji jednostek renderer go nie czyta (`grep \.MoveX`: wyłącznie domy, drzewa, carry) |
| 66 | `i32` | `MoveY` | jw. |

Adres wpisu: `rec_base + 22 + (akcja × 8 + kierunek) × 70`; dla carry: `(ware_idx × 8 + kierunek) × 70`.

Animacja istnieje, gdy `Step[0] != -1` (Pascal: `Step[1] <> -1`, `KM_ResExporter.pas:385-389`). Brak animacji w pliku to `Count = 1` z `Step[0] = -1`, nie `Count = 0`. Eksporter bierze `Count` klatek, krok daje `spriteID = Step+1`, a `spriteID == 0` jest pomijany.

Dziury `-1` w środku pętli (`k < Count`) występują tylko w pętlach drwala (5), hodowcy (10) i rolnika (8). Inne wartości ujemne `Step` nie występują.

### 2.1 Wartości statystyk i liczba klatek `walk`

Pomiar czytnikiem dla każdego slotu (sek. 3.3). Pola: HP, atak (w nawiasie atak konny, `attackHorse`), obrona, prędkość, wzrok. Poprawki Remake'a po wczytaniu (`PatchUnitSpec`) są w [unit-placement.md](unit-placement.md).

| Slot | Typ | HP | Atak | Obrona | Prędkość | Wzrok |
|---|---|---|---|---|---|---|
| 0–12 | obywatele (bez `recruit`) | 2 | 0 | 1 | 24 | 4 |
| 13 | `recruit` | 2 | 161 | 1 | 24 | 4 |
| 14 | `militia` | 3 | 35 | 1 | 24 | 9 |
| 15 | `axe_fighter` | 3 | 35 | 2 | 24 | 9 |
| 16 | `sword_fighter` | 3 | 55 | 3 | 24 | 9 |
| 17 | `bowman` | 1 | 60 | 2 | 24 | 9 |
| 18 | `crossbowman` | 1 | 120 | 3 | 24 | 9 |
| 19 | `lance_carrier` | 3 | 25 (konno 55) | 2 | 24 | 9 |
| 20 | `pikeman` | 3 | 35 (konno 80) | 3 | 24 | 9 |
| 21 | `scout` | 4 | 35 | 2 | 39 | 9 |
| 22 | `knight` | 4 | 55 | 3 | 39 | 9 |
| 23 | `barbarian` | 4 | 75 | 2 | 24 | 9 |
| 24 | `rebel` | 3 | 25 (konno 60) | 1 | 24 | 9 |
| 25 | `rogue` | 1 | 60 | 1 | 24 | 9 |
| 26 | `warrior` | 4 | 75 | 2 | 24 | 9 |
| 27 | `vagabond` | 4 | 40 | 1 | 39 | 9 |
| 28 | `siege_28` | 2 | 180 (konno 55) | 2 | 12 | 9 |
| 29 | `siege_29` | 2 | 180 (konno 80) | 2 | 12 | 9 |
| 30 | `wolf` | 4 | 40 | 3 | 39 | 1 |
| 31 | `fish` | 2 | 0 | 0 | 40 | 1 |
| 32 | `watersnake` | 2 | 0 | 0 | 24 | 1 |
| 33 | `seastar` | 1 | 0 | 0 | 2 | 1 |
| 34 | `crab` | 1 | 0 | 0 | 8 | 1 |
| 35 | `waterflower` | 1 | 0 | 0 | 2 | 1 |
| 36 | `waterleaf` | 1 | 0 | 0 | 2 | 1 |
| 37 | `duck` | 1 | 0 (konno 6) | 1 | 6 | 1 |
| 38–40 | placeholdery | 0 | 0 | 0 | 0 | 1 |

- `canWalkOut = 1` tylko dla slotów 0, 1, 4, 8, 9, 10 (`serf`, `woodcutter`, `farmer`, `fisher`, `builder`, `stonemason`). W pozostałych slotach pole nie jest 1.
- Liczba klatek `walk` (`Count`):
  - 8: obywatele (0–13), `wolf` (30), `seastar` (33), większość wojska (TODO: zestawienie per slot dla reszty wojska);
  - 6: `scout` (21), `knight` (22), `vagabond` (27), `fish` (31), `watersnake` (32), `waterflower` (35), `waterleaf` (36);
  - 4: `crab` (34); 1: `duck` (37); 20: machiny (28, 29).

## 3. Enumy i kolejności

### 3.1 Kierunki (indeks w tabeli 0..7)

`TKMDirection = (dirNA, dirN, dirNE, dirE, dirSE, dirS, dirSW, dirW, dirNW)` (`src/common/KM_Points.pas:8`); tabela używa tylko `dirN..dirNW`, więc indeks pliku = `Ord(dir) - 1`.

| idx | Nazwa w schemacie | Remake | `UNIT_STILL_FRAMES` (poza stojącym `uaWalk`) |
|---|---|---|---|
| 0 | `n` | dirN | 3 |
| 1 | `ne` | dirNE | 2 |
| 2 | `e` | dirE | 2 |
| 3 | `se` | dirSE | 1 |
| 4 | `s` | dirS | 6 |
| 5 | `sw` | dirSW | 7 |
| 6 | `w` | dirW | 6 |
| 7 | `nw` | dirNW | 6 |

`UNIT_STILL_FRAMES: array [TKMDirection] of Byte = (0,3,2,2,1,6,7,6,6)` (`KM_ResUnits.pas:181`), indeks 0 to dirNA. Stoi się klatką `Step[still mod Count]` animacji `uaWalk` (`KM_RenderPool.pas:1125,1165`). **Observable:** poza ruchem jednostka stoi w pozie tej klatki.

**Rozbieżność do rozstrzygnięcia (unverified):** komentarz w `src/units/KM_UnitWorkPlan.pas:266` mówi "Cutting uses DirNW,DirSW,DirSE,DirNE (1,3,5,7) of uaWork", co pasowałoby do porządku przeciwnego do ruchu wskazówek zegara w oryginale (N, NW, W, SW, S, SE, E, NE), a nie N, NE, E, SE... Loader Remake czyta tablicę bezpośrednio w kolejności `dirN..dirNW` (`:31,278`) i gra wygląda poprawnie, więc przyjmujemy kolejność enuma. Importer ma to potwierdzić wizualnie (sek. 9, pkt 1).

### 3.2 Akcje (indeks w rekordzie 0..13)

`TKMUnitActionType = (uaWalk = 120, uaWork, uaSpec, uaDie, uaWork1, uaWork2, uaWorkEnd, uaEat, uaWalkArm, uaWalkTool, uaWalkBooty, uaWalkTool2, uaWalkBooty2, uaUnknown)` (`KM_Defaults.pas:731-734`). Wartość 120 to tylko offset enuma; indeks w pliku = `Ord - 120`. Nazwy stringowe `UNIT_ACT_STR` (`:740-743`) są nazwami folderów w eksporcie Remake.

| idx | Remake | Nazwa w schemacie | Rola (z kodu) |
|---|---|---|---|
| 0 | uaWalk | `walk` | chód i poza stojąca (wszystkie jednostki) |
| 1 | uaWork | `work` | główna praca / cios; patrz sek. 5 |
| 2 | uaSpec | `special` | szturm wojsk wręcz (`KM_UnitActionStormAttack.pas:146`), pocisk dla łuczników/procarzy/rekruta (`KM_RenderPool.pas:1015-1018`), stadium ryby (`KM_Units.pas:1182-1195`) |
| 3 | uaDie | `die` | śmierć |
| 4 | uaWork1 | `work1` | wariant pracy 1 (kopanie, siew, zarzucanie wędki) |
| 5 | uaWork2 | `work2` | wariant pracy 2 (układanie, winogrona, łowienie) |
| 6 | uaWorkEnd | `work_end` | **żaden kod go nie używa** (`grep uaWorkEnd`: tylko definicja). W pliku dane tylko u rybaka (slot 8): 8 pętli, id 7075..7313 |
| 7 | uaEat | `eat` | jedzenie w karczmie (`KM_HouseInn.pas:171`). `count` 30 u każdego obywatela (sloty 0..13); id różnią się między kierunkami, ok. 40 różnych id na jednostkę |
| 8 | uaWalkArm | `walk_arm` | nakładka rąk serfa (`KM_Units.pas:891`); **flaga grupy wojska** (`KM_RenderPool.pas:1171`) |
| 9 | uaWalkTool | `walk_tool` | chód z narzędziem / ładunkiem, zależnie od jednostki |
| 10 | uaWalkBooty | `walk_booty` | chód z łupem |
| 11 | uaWalkTool2 | `walk_tool2` | jw., wariant 2 |
| 12 | uaWalkBooty2 | `walk_booty2` | jw., wariant 2 |
| 13 | uaUnknown | `unknown` | slot 14. w tabeli. Kod używa `uaUnknown` jako "brak" (`KM_Units.pas:1184`, `KM_UnitVisual.pas:70`). Interpolacja i renderer go nie obejmują (`UNIT_ACT_MAX = uaWalkBooty2`, `KM_Defaults.pas:739`). W pliku brak danych w każdym slocie. |

### 3.3 Sloty jednostek w pliku

`UNIT_ID_TO_TYPE: array[0..40]` (`KM_ResUnits.pas:146-157`). Slot = indeks rekordu w pliku (`:701-705`). Kolejność jest też kolejnością `TKMUnitType` (`KM_Defaults.pas:616-630`) z wyjątkiem machin oblężniczych.

| Slot | Typ Remake | Katalog w schemacie | Uwagi |
|---|---|---|---|
| 0..13 | utSerf, utWoodcutter, utMiner, utAnimalBreeder, utFarmer, utCarpenter, utBaker, utButcher, utFisher, utBuilder, utStonemason, utSmith, utMetallurgist, utRecruit | `serf`, `woodcutter`, `miner`, `animal_breeder`, `farmer`, `carpenter`, `baker`, `butcher`, `fisher`, `builder`, `stonemason`, `smith`, `metallurgist`, `recruit` | obywatele |
| 14..23 | utMilitia, utAxeFighter, utSwordFighter, utBowman, utCrossbowman, utLanceCarrier, utPikeman, utScout, utKnight, utBarbarian | `militia`, `axe_fighter`, `sword_fighter`, `bowman`, `crossbowman`, `lance_carrier`, `pikeman`, `scout`, `knight`, `barbarian` | wojska TSK |
| 24..27 | utRebel, utRogue, utWarrior, utVagabond | `rebel`, `rogue`, `warrior`, `vagabond` | wojska TPR |
| 28, 29 | (pomijane, `utNone`) | `siege_28`, `siege_29` (tymczasowo) | komentarz `{utCatapult,utBallista}` (`:153`). Remake je przeskakuje (`:704-705`). Dane: sek. 2.1, 7 |
| 30..37 | utWolf, utFish, utWatersnake, utSeastar, utCrab, utWaterflower, utWaterleaf, utDuck | `wolf`, `fish`, `watersnake`, `seastar`, `crab`, `waterflower`, `waterleaf`, `duck` | zwierzęta |
| 38..40 | (pomijane, `utNone`) | `slot_38..40` | puste: same placeholdery (sek. 2.1) |

`UNIT_TYPE_TO_ID` (`:159-165`) to odwrotność. **Uwaga:** Remake nazywa foldery eksportu po angielskim tekście GUI (`KM_ResExporter.pas:394`; `TX_UNITS_NAMES__29 + id`, `KM_ResUnits.pas:486-497`), więc w eksporcie jest np. `Fisherman`, `Animal breeder`, a budowniczy bywa `Laborer` (`asset-inventory.md` §2). Nasz schemat używa stałych identyfikatorów z enuma, żeby nie zależeć od lokalizacji.

### 3.4 Towary dla `SerfCarry` (28 wierszy)

Kolejność `wtTrunk..wtFish` (`KM_ResTypes.pas:12-30`), indeks 0..27:

| idx | nazwa | idx | nazwa | idx | nazwa | idx | nazwa |
|---|---|---|---|---|---|---|---|
| 0 | `trunk` | 7 | `gold` | 14 | `pig` | 21 | `sword` |
| 1 | `stone` | 8 | `wine` | 15 | `skin` | 22 | `lance` |
| 2 | `timber` | 9 | `corn` | 16 | `wooden_shield` | 23 | `pike` |
| 3 | `iron_ore` | 10 | `bread` | 17 | `iron_shield` | 24 | `bow` |
| 4 | `gold_ore` | 11 | `flour` | 18 | `leather_armor` | 25 | `crossbow` |
| 5 | `coal` | 12 | `leather` | 19 | `iron_armor` | 26 | `horse` |
| 6 | `iron` | 13 | `sausage` | 20 | `axe` | 27 | `fish` |

Każda z 224 pętli `SerfCarry` (28 × 8) ma `count` 8, tyle samo co `serf/walk` (sek. 2.1).

### 3.5 Myśli (`TKMUnitThought`)

`(thNone, thEat, thHome, thBuild, thStone, thWood, thDeath, thQuest, thDismiss)` (`KM_Defaults.pas:710`).

## 4. Sprite'y zahardkodowane poza tabelami

### 4.1 Myśli (dymki) = jedyny blok sprite'ów jednostek bez wpisu w `unit.dat`

`UNIT_THOUGHT_BOUNDS: array [TKMUnitThought,1..2] of Word` (`KM_ResUnits.pas:184-186`) podaje zakresy **0-based**, włącznie. Id w RXX = wartość + 1 (`KM_ResExporter.pas:453-456`; potwierdza `KM_ResSprites.pas:326`: `InRange(aID, 6251, 6322)`).

| Myśl | Znaczenie (z kodu) | Zakres 0-based | **Id w RXX (1-based)** | Katalog w schemacie |
|---|---|---|---|---|
| thEat | zgłodniały (`KM_UnitWarrior.pas:1101`) | 6250..6257 | 6251..6258 | `units/thoughts/eat/NN` |
| thHome | idzie do domu / bezdomny (nazwa) | 6258..6265 | 6259..6266 | `units/thoughts/home/NN` |
| thBuild | czeka na budulec (nazwa) | 6266..6273 | 6267..6274 | `units/thoughts/build/NN` |
| thStone | czeka na kamień (`KM_UnitTaskBuild.pas:258`) | 6274..6281 | 6275..6282 | `units/thoughts/stone/NN` |
| thWood | czeka na drewno (`KM_UnitTaskBuild.pas:405,415`) | 6282..6289 | 6283..6290 | `units/thoughts/wood/NN` |
| thDeath | umiera z głodu (`KM_UnitWarrior.pas:1101` komentarz) | 6290..6297 | 6291..6298 | `units/thoughts/death/NN` |
| thQuest | cel skryptowy / zadanie (nazwa, unverified) | 6298..6305 | 6299..6306 | `units/thoughts/quest/NN` |
| (luka) | nieużywane | 6306..6313 | **6307..6314** | `_unreferenced` (8 szt., widoczne w `_Unused`) |
| thDismiss | zwolniony (nazwa) | 6314..6321 | 6315..6322 | `units/thoughts/dismiss/NN` |

`NN` = 00..07 w kolejności rosnącego id. Razem 64 sprite'y.

**Observable:** animacja myśli bez interpolacji gra **wstecz**: `result = bounds2 + 1 - step`, `step = 1..7` (`KM_ResInterpolation.pas:116-129`), czyli używane są tylko pierwsze 7 klatek (id `b1+1..b2` w 0-based+1, tj. 7 z 8), odtwarzane od końca. Ósma klatka (najwyższy id bloku) jest używana tylko przez tabelę interpolacji (unverified). Wyświetlanie: dymek rysowany 1,5 kafla nad stopami jednostki (`KM_RenderPool.pas:1135`, `-1.5`), z offsetem warstwy `THOUGHT_X_OFFSET = 0.02` (`KM_ResUnits.pas:194`).

### 4.2 Pozostałe literały

| Co | Gdzie | Uwagi |
|---|---|---|
| `UNIT_STILL_FRAMES` | `KM_ResUnits.pas:181` | indeks klatki w `walk`, nie id sprite'a |
| Pociski | `KM_RenderPool.pas:1014-1021` | **nie** literały id: bierze `uaSpec` łucznika (strzała), kuszownika (bełt), rogue (kamień z procy), rekruta (kamień z wieży). Pozycja klatki z procentu lotu (`UnitActionByPercent`, `KM_ResInterpolation.pas:101-109`) |
| Flagi grup wojska | `KM_RenderPool.pas:1140-1181` | `uaWalkArm` jednostki-chorążego, 8 kierunków, indeks klatki = tick grupy. Tabele offsetów flagi `FlagXOffset/FlagYOffset` (`:1144-1154`) to liczby px per typ grupy i kierunek (dane gry, **Observable**, nie sprite'y) |
| Ikony jednostek w GUI | `KM_ResUnits.pas:381-405` | to RX GUI (141+, 47+, 55+, 70, 521+), **poza `Units.rxx`** |

Przeszukanie `src` po `rxUnits` (Grep) pokazuje użycie wyłącznie w `KM_RenderPool` (jednostki, pociski, myśli, flagi, carry), `KM_ResInterpolation`, `KM_ResExporter`, `KM_ResSprites*`. Brak innych literałów id z `Units.rxx`.

## 5. Role semantyczne akcji (tabela rola × jednostka)

Generyczne nazwy akcji (sek. 3.2) są nazwami **katalogów**. Rolę (co to widać w grze) trzyma osobny plik metadanych, żeby nazwy katalogów nie zależały od interpretacji. Dwie klasy wyjątków zmieniają katalog (sek. 6, kroki 5-6): pociski i flagi.

Zestaw akcji obsługiwanych przez jednostkę: `UNIT_SUPPOSTED_ACTIONS` (`KM_ResUnits.pas:285-316`). Kolejność wierszy = enum.

| Jednostka | Akcje (Remake) | Role (**Observable** tam, gdzie z kodu) |
|---|---|---|
| serf | walk, die, eat, walk_arm | `walk_arm` = puste ręce nałożone na `walk` (`KM_Units.pas:888-891`); gdy niesie towar: warstwa `carry/<ware>` zamiast `walk_arm` (`:889`) |
| woodcutter | walk, work, die, work1, eat..walk_tool2 | ścinka: do drzewa `walk_booty`, `work` (kierunki NW, SW, SE, NE wg komentarza, sek. 3.1), z drzewa `walk_tool2` (`KM_UnitWorkPlan.pas:268`); sadzenie: `walk_tool` -> `work` (tylko dirN) -> `walk` (`:271`). `work1` w zestawie, bez znanego użycia |
| miner, animal_breeder, carpenter, baker, butcher, smith, metallurgist | walk, die, eat | tylko poruszanie się (praca wewnątrz domu) |
| farmer | walk, work, die..walk_booty2 | zboże: `walk_tool` -> `work` -> `walk_booty` (`:357`); siew: `walk` -> `work1` -> `walk` (`:359`); winnica: `walk_tool2` -> `work2` -> `walk_booty2`, **animacja zbierania zdefiniowana tylko dla dirN** (`:370`) |
| fisher | walk, work, die, work1..walk_booty | łowienie: `walk` -> `work2` -> `walk_tool` (`:495`); `work1` = zarzucanie wędki (`KM_UnitTaskMining.pas:279`) |
| builder | walk, work, die, eat, work1, work2 | `work1` kopanie (`KM_UnitTaskBuild.pas:244-257,391-404`), `work2` układanie/wyrównywanie (`:266-279,419`), `work` młotek przy budowie domu (`:873,883,996,1001`) |
| stonemason | walk, work, die, work1, eat..walk_booty | wydobycie: `walk` -> `work` -> `walk_tool` (`KM_UnitWorkPlan.pas:506`). `work1` bez znanego użycia |
| recruit | walk, special, die, eat | `special` = kamień rzucany z wieży (`KM_RenderPool.pas:1018`) |
| militia, axe_fighter, sword_fighter, barbarian, warrior | walk, work, special, die, eat (+ `walk_arm` = flaga) | `special` = szturm (`KM_UnitActionStormAttack.pas:146`) |
| bowman, crossbowman, rogue | walk, work, special, die, eat (+ flaga) | `special` = **pocisk** (strzała, bełt, kamień z procy) w 8 kierunkach |
| lance_carrier, pikeman, scout, knight, rebel, vagabond | walk, work, die, eat (+ flaga) | bez `special` |
| wolf, watersnake, seastar, crab, waterflower, waterleaf, duck | walk | tylko `walk` (`:315`); unverified, czy tabela ma też inne akcje |
| fish | walk, work, special, die, work1 | **stadium zależne od liczby ryb**: >8 `work1`, 1-2 `walk`, 3-4 `work`, 5-6 `special`, 7-8 `die`, 0 `unknown` (brak sprite'a) (`KM_Units.pas:1182-1195`); domyślnie 10 ryb (`KM_ResUnits.pas:197`) |
| siege_28, siege_29 (sloty 28, 29) | walk, work, special, die, walk_arm | Remake ich nie ładuje, więc rola z kodu nie istnieje. `walk_arm` 5005..5036 to ta sama akcja, co flagi wojska (sek. 3.2). Zakresy: sek. 7 |

Uwaga: nazwy `walk_tool/booty` są historyczne i mylące (np. u drwala "booty" służy do dojścia do drzewa). Nie wyprowadzamy ich z nazw, tylko z użycia w `WalkStyle(loc, walkTo, work, cycles, delay, walkFrom, script)` (`KM_UnitWorkPlan.pas:268-271,357-370,495,506`). Znaczenie obrazu (co niesie postać) wymaga oglądu (sek. 9, pkt 3).

## 6. Algorytm mapowania krok po kroku

Wejścia: `unit.dat`, `Units.rxx` (liczba sprite'ów N, flagi, wymiary), opcjonalnie `interp.dat` i `Units.rxa`.
Wyjścia: (a) plik `.png` na sprite z unikalną nazwą, (b) manifest animacji, (c) lista aliasów, (d) raport pokrycia.

1. **Walidacja.** Rozmiar `unit.dat` == 339 498 B (inaczej błąd). Odczytaj `SerfCarry[28][8]`, potem 41 rekordów (stałe offsety, sek. 2). Odczytaj Units.rxx (flagi sprite'ów, rozmiary). Zapamiętaj `N` = liczba id.
2. **Referencje.** Przejdź po wszystkich `AnimLoop`: dla każdego `Count` w 0..30, dla k < Count: `id = Step[k] + 1`. Pomiń `Step[k] == -1` (id 0). Walidacja: `id <= N`, flaga sprite'a = 1. Jeśli id wskazuje pusty sprite (flaga 0), wpisz do manifestu jako `empty` i zaloguj. `Count > 30` albo `Count < 0` = błąd. Animacja z `Step[0] == -1` jest pusta (nie zapisuj). Nie sprawdzaj `Count == 0` jako znacznika braku (sek. 2).
3. **Kolejność przejścia (deterministyczna)** wyznacza, kto jest "pierwszym właścicielem" sprite'a: (a) myśli, (b) `SerfCarry` wg towaru, kierunku, kroku, (c) sloty 0..40, akcje 0..13, kierunki 0..7, kroki 0..Count-1. Nie zależy od hashów.
4. **Myśli** (sek. 4.1): id 6251..6322 minus 6307..6314 dostają `units/thoughts/<myśl>/NN.png` jako pierwsze. 6307..6314 idą do `_unreferenced`.
5. **Wyjątki pociskowe:** `bowman.special` -> `units/projectiles/arrow/<dir>/NN`, `crossbowman.special` -> `projectiles/bolt`, `rogue.special` -> `projectiles/sling_stone`, `recruit.special` -> `projectiles/tower_rock` (`KM_RenderPool.pas:1015-1018`).
6. **Wyjątek flagowy:** dla slotów 14..27 akcja `walk_arm` -> `units/flags/<unit>/<dir>/NN` (flaga grupy, `KM_RenderPool.pas:1171`). Obraz ma maskę koloru gracza.
7. **Carry:** `SerfCarry[w][d]`, krok k -> `units/serf/carry/<ware>/<dir>/NN`. `MoveX/MoveY` carry zapisz w manifeście (jedyne używane przez renderer, `KM_RenderPool.pas:1105-1106`).
8. **Reszta tabel:** dla `(slot, akcja, kierunek, krok)` nazwa kandydująca `units/<unit>/<action>/<dir>/NN.png`, gdzie `NN` = **0-based** indeks kroku, 2 cyfry (zgodnie z `UNIT_STILL_FRAMES` 0-based i przykładem ADR `walk/n/03`). Pierwsza referencja do id nadaje nazwę; kolejne trafiają do manifestu jako alias.
9. **Duplikaty (aliasy).** Ten sam id często występuje: w wielu krokach jednej pętli (np. powrót do klatki spoczynkowej), w wielu kierunkach (np. `eat`: ok. 40 różnych id na jednostkę, sek. 3.2), między jednostkami (Militia/`walk` zawiera m.in. id 1670..1700, 4040, 4660, `asset-inventory.md` §3). Reguła: **jeden plik = jedna nazwa**; manifest animacji zawiera listę nazw plików per `(unit, action, dir)` z powtórzeniami. Alias nie tworzy kopii obrazu.
10. **Manifest animacji** (wyjście): per `(unit, action, dir)`: `count`, lista nazw (długość `count`), `still_frame` (tylko `walk`, wg `UNIT_STILL_FRAMES`), `move_x/move_y` tylko dla carry. Pusty wpis = brak tabeli dla danego kierunku (np. drwal sadzi tylko dirN, winnica tylko dirN).
11. **Sprite'y niereferencjonowane:** każdy id z obrazem, który nie dostał nazwy -> `units/_unreferenced/NNNN.png` (4 cyfry, id RXX 1-based). Podgrupy sugerowane: `_unreferenced/siege_candidate/` dla 8001..9270, jeśli importer nie czyta slotów 28, 29 (sek. 7), i `_unreferenced/misc/` dla reszty.
12. **Maski koloru drużyny i piwot:** nazwa pliku dotyczy obrazu i maski (`NN.png`, `NN.mask.png`), piwot i `SizeNoShadow` w pliku sąsiednim lub w manifeście sprite'ów, nie w tym dokumencie (patrz `data-formats.md` §2).
13. **Raport pokrycia:** policz (a) id z obrazem, (b) id z nazwą z tabel, (c) id z nazwą myśli, (d) `_unreferenced`, (e) wpisy `empty`, (f) liczbę aliasów. Oczekiwane (sek. 1): a = 8 696, b + c = 7 674 (b = 7 610, c = 64), d = 1 022 przy odczycie tylko slotów używanych przez Remake (sloty 28, 29 pominięte, sek. 7).
14. **Test oracle:** eksport Remake (`Export\UnitAnim\<Nazwa>\<ua*>\`) jest zbiorem prawdy dla pary (unit, akcja). Dla każdego id: unit + akcja z naszej nazwy musi zgadzać się z folderem eksportu. Wyjątki: pociski (folder bowmana `uaSpec`), flagi (`uaWalkArm` wojska), carry (`Serf\Delivery\<wt*>`), myśli (`Thoughts\`).

## 7. Sprite'y bez referencji (1 022)

Źródło: `Export\UnitAnim\_Unused\` (generuje go `ExportUnitAnim` z flagą `aExportUnused`, `KM_ResExporter.pas:459-470`). Remake liczy "used" z tablic animacji (po wszystkich `TKMUnitType`, `KM_ResExporter.pas:407-415`), carry (`:417-448`) i myśli (`:450-457`).

| Zakres id (1-based) | Ile | Maski drużyny | Co to (z oglądu / domysł) |
|---|---|---|---|
| 987..994 | 8 | nie | nieznane (unverified) |
| 1338..1345 | 8 | tak | nieznane, kolorowane (unverified) |
| 2304..2308 | 5 | nie | nieznane |
| 2456..2462 | 7 | nie | nieznane |
| 6016 | 1 | tak | nieznane |
| 6307..6314 | 8 | nie | luka między myślami (sek. 4.1) |
| 7070, 7102, 7166, 7197 | 4 | 7197 tak | pojedyncze, nieznane |
| 8001..9270 | 981 | tak | **machiny oblężnicze**: sloty 28 i 29 (sek. 2.1, zakresy niżej). Kołowe maszyny z czerwoną maską drużyny (oglądem 8001, 8026, 8101). Remake pomija te sloty (`KM_ResUnits.pas:704-705`) |

Razem 41 + 981 = 1 022. Żaden z nich nie jest użyty przez Remake, więc **Observable:** gracz Remake ich nie widzi.

Zakresy id machin z `unit.dat` (`min..max`; klatek jest mniej niż id w zakresie, więc klatki nie tworzą ciągłego bloku):

| Slot | Akcja | Klatek | Zakres id |
|---|---|---|---|
| 28 | walk | 20 | 8226..8420 |
| 28 | work | 30 | 8001..8221 |
| 28 | special | 5 | 9266..9270 |
| 28 | die | 30 | 8626..8820 |
| 29 | walk | 20 | 8426..8620 |
| 29 | work | 30 | 8826..9020 |
| 29 | special | 5 | 9226..9233 |
| 29 | die | 30 | 9026..9220 |

Obie machiny używają `walk_arm` 5005..5036 (ta sama flaga co wojsko). Sloty 38–40 są puste.

**Decyzja do podjęcia przez architekta:** czy importer ma czytać sloty 28, 29 i nadawać nazwy (`units/siege_*`), czy eksportować te sprite'y do `_unreferenced`. CLAUDE.md: nie dodajemy treści wymagającej nowej grafiki. Ta grafika jest oryginalna, ale Remake jej nie używa, więc jej użycie byłoby nową mechaniką (odstępstwem do `deviations.md`).

## 8. Interpolacja (id >= 10000, Units.rxa): tylko wymiar problemu

`interp.dat` (`KM_ResInterpolation.pas:57-73`) zawiera dla jednostek `[utSerf..utDuck (36)][uaWalk..uaWalkBooty2 (13)][8 dirów][30 kroków][8 podkroków] = i32` oraz carry `[28][8][30][8]` i myśli `[9][30][8]` (`:12-15`). Wartość to id sprite'a w `.rxa`. Gdy interpolacja jest wyłączona albo sprite jest pusty, używane jest `Step+1` z `unit.dat` (`:93-97`). Propozycja nazwy (poza zakresem tego dokumentu): `units/<unit>/<action>/<dir>/NN.iK.png`, K = 0..7. Czy podkrok 0 == klatka bazowa: unverified. **Internal:** warstwa HD to dodatek Remake, nie część gry bazowej.

## 9. Otwarte punkty dla importera

1. **Orientacja kierunków (wizualnie):** pomiar potwierdza, że `serf/walk` ma 8 klatek w każdym z 8 kierunków, id 65..128 (zgodnie z założeniem o kolejnych blokach). Otwarte: który blok to który kierunek. Dla `serf/walk` sprawdź, czy blok `e` pokazuje postać zwróconą w prawo, a `w` w lewo; sprawdź bloki `n`, `s`. Zbiór oracle: `Export\UnitAnim\Serf\uaWalk\3_0065..3_0128` (64 pliki). Założenie: `n`=65..72, `ne`=73..80, `e`=81..88 itd. (**unverified**). Oglądy 3_0065, 3_0081, 3_0113 (rozmiar ~40 px) nie rozstrzygają kierunku.
3. **Co niesie postać w `walk_tool/booty*`:** obejrzeć po jednej klatce (woodcutter, farmer, fisher, stonemason) i uzupełnić metadane ról (sek. 5).
8. **Weryfikacja liczb:** 8 696 sprite'ów to wynik Glob, nie odczyt licznika RXX. Importer powinien porównać z `Count` i flagami w `Units.rxx`.

## 10. Źródła (skrót)

- `src/res/KM_ResUnits.pas`: `:16-40` rekordy, `:104,699-705` loader, `:146-165` sloty, `:181` still frames, `:184-186` myśli, `:283-316` obsługiwane akcje, `:381-405` ikony GUI.
- `src/common/KM_CommonTypes.pas:71-75` (`TKMAnimLoop`); `src/common/KM_Defaults.pas:616-630,710,731-743` (enumy); `src/common/KM_Points.pas:8` (kierunki); `src/res/KM_ResTypes.pas:12-30` (towary).
- `src/res/KM_ResExporter.pas:365-479` (eksport `UnitAnim`, myśli, `_Unused`).
- `src/render/KM_RenderPool.pas:1011-1181` (pociski, jednostka, carry, myśl, flaga).
- `src/res/KM_ResInterpolation.pas:12-150`; `src/res/KM_ResSprites.pas:324-331`.
- `src/units/KM_Units.pas:489-526,866-895,1182-1195`; `src/units/KM_UnitWorkPlan.pas:262-271,350-373,495,506`; `src/units/tasks/KM_UnitTaskBuild.pas:238-421,873-1001`; `src/units/KM_UnitGroup.pas:2289-2339`.
- Pomiar `unit.dat` (repo): `src/data/include/kr/data/unit_dat.hpp` (`data::readUnitDat`), `tests/data/units_kam_remake_test.cpp`.
- Eksport: `D:\Gry\KaM Remake Beta r16397\Export\{Units.rxx,UnitAnim\_Unused}`.
