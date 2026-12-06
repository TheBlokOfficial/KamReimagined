# Rysowanie jednostek stojących i idących (flaga grupy, zwierzęta) w KaM Remake

Zakres: jednostka na mapie w trybie gry (stoi, idzie, zwierzę, ryba) i flaga grupy wojska. Poza zakresem: walka, śmierć, wejście/wyjście z domu (tylko wzmianka), pociski. Mapowanie sprite'ów jednostek i enumy: `sprites-units.md` §3-§5 (nie powtarzam). Klucz sortowania domów i obiektów: `house-render.md` §2, `map-objects-render.md` §3. Cienie i maski: `house-render.md` §4-§5, `map-objects-render.md` §4.

Skróty: `Ref` = `D:\Projekty\kam_remake_ref\src\`; `RP` = `Ref\render\KM_RenderPool.pas`; `U` = `Ref\units\KM_Units.pas`; `UG` = `Ref\units\KM_UnitGroup.pas`; `UV` = `Ref\units\KM_UnitVisual.pas`; `RU` = `Ref\res\KM_ResUnits.pas`. **[O]** Observable, **[I]** Internal. Jednostki: sprite px `/40` = kafle (`CELL_SIZE_PX = 40`, `Ref\common\KM_Defaults.pas:13`), wysokość terenu `/33.333` (`CELL_HEIGHT_DIV`, `KM_Defaults.pas:14`).

## 1. Ścieżka rysowania i kolejność warstw

**Ścieżka w grze [I]:** `gHands.Paint` (`RP:342`) -> dla każdej ręki 0..n-1: `TKMHandCommon.Paint` rysuje jednostki ręki (`Ref\hands\KM_Hand.pas:311-314`), potem `TKMHand.Paint` rysuje grupy (flagi) (`KM_Hand.pas:2246`), potem domy (`:2249`); na końcu `PlayerAnimals.Paint` (`Ref\hands\KM_HandsCollection.pas:1371-1379`). Wszystko do jednej `fRenderList` (ta sama co obiekty mapy i domy). Kolejność dodania ma znaczenie tylko przy remisie klucza (sort stabilny, `RP:2031`).
`RenderUnit` / `AddUnitWithDefaultArm` (`RP:1733-1743`, `:1184-1192`) to ścieżka poza światem gry (podgląd, edytor map, kursor): ciało `uaWalk` + `uaWalkArm`, bez flagi. Nie jest potrzebna do świata gry.

**Filtr widoczności [I]:** jednostka jest rysowana, gdy `PositionF` leży w prostokącie widoku powiększonym o 2 kafle (`MARGIN = 2`, `Ref\units\KM_UnitsCollection.pas:394-411`); grupa: `fMembers[0].PositionF` (nosiciel flagi) w prostokącie +2 (`UG:2680-2693`). Martwe pomijane.

**Jednostki w domu [O]:** pomijane. `TKMSettledUnit.Paint`, `TKMUnitWorker.Paint`, `TKMUnitWarrior.Paint` kończą się na `if not fVisible` (`U:497`, `:1027`, `Ref\units\KM_UnitWarrior.pas:1138`); serf też, chyba że `SHOW_UNITS_IN_HOUSE` (debug) (`U:873`). `fVisible` ustawia `GoInOut`: `Visible := fHouse=nil or destroyed or fStep>0` (`Ref\units\actions\KM_UnitActionGoInOut.pas:444`), czyli jednostka znika w drzwiach i pojawia się przy wyjściu. Zwierzęta nie mają tego testu (`U:1135-1160`), są zawsze widoczne. Flaga grupy: pomijana, gdy nosiciel `not Visible` lub umiera (`UG:2319-2320`).

**Warstwy jednostki (kolejność dodania = kolejność rysowania po sortowaniu, dzieci tuż po rodzicu) [O]:**

| # | Warstwa | Kiedy | Lista | Linia |
|---|---|---|---|---|
| 1 | Korpus: `UnitAnim[act, dir]` | zawsze | rodzic (`NewInst=True`, własny klucz) | `RP:1047-1062` |
| 2 | Ręce: `uaWalkArm` (serf bez ładunku; robotnik z narzędziem: `uaWalkArm..uaWalkBooty2`) | serf `Carry = wtNone`; cywile zależnie od akcji | dziecko (`NewInst=False`) | `U:512-513`, `:519-520`, `:891` |
| 2' | Ładunek serfa: `SerfCarry[ware, dir]` (zamiast rąk) | serf `Carry <> wtNone`, nie w `TaskDie` | dziecko | `RP:1092-1108`, `U:886-891` |
| 3 | Flaga grupy (tylko nosiciel = pierwszy członek) | grupa żywa, nosiciel widoczny | **osobny rodzic** (własny klucz) | `RP:1140-1181`, `UG:2338` |
| 4 | Myśl (dymek) | `fThought <> thNone` | osobny rodzic, klucz +0.02 | `RP:1111-1137` |

Wojsko (`TKMUnitWarrior.Paint`) rysuje tylko korpus (jedno `AddUnit`) i myśl, bez rąk (`Ref\units\KM_UnitWarrior.pas:1145-1148`). Dzieci kopiują `Feet` ostatniego wpisu listy (`RP:2138`), więc ręce/ładunek dziedziczą klucz korpusu [I]. Zwierzę: jedno `AddUnit` z kolorem `$FFFFFFFF` (`U:1159`).
`UID` w `AddSpriteG` służy tylko do zaznaczania myszą (`UID * Byte(not act in [uaDie, uaEat])`, `U:506`); dla zwierząt `UID` tylko w edytorze (`U:1159`). Nie dotyczy renderu [I].

## 2. Pozycja na ekranie

**Pozycja ułamkowa [O/I].** `PositionF` = pozycja symulacji w układzie 1-based (kafel (X,Y) ma `PositionF = (X,Y)` na środku logicznym). Ruch: co tick `PositionF += sign * min(dystans, pozostało)` na osiach (`Ref\units\actions\KM_UnitActionWalkTo.pas:1313-1321`, zwierzęta analogicznie `KM_UnitActionSteer.pas:198-206`). Dystans na tick: `1/StepsPerTile` (prosto), `1/StepsPerTileDiag` (po skosie), `StepsPerTile = Round(1/Speed)`, `StepsPerTileDiag = Round(1.41/Speed)`, `Speed = unit.dat Speed / 240` (`RU:439`, `:446-447`, `:602-603`). Przy typowym `Speed = 0.1` to 10 ticków na kafel, 14 po skosie [O].

**Pozycja rysowania (paint pos) [O]:**

```
pX = PositionF.X + UNIT_OFF_X + SlideX     UNIT_OFF_X = -0.5   (RU:188)
pY = PositionF.Y + UNIT_OFF_Y + SlideY     UNIT_OFF_Y = -0.4   (RU:189)
```
(`U:503-504`, `:879-880`, `:1148-1149`, `Ref\units\KM_UnitWarrior.pas:1142-1143`). Czyli stopy stoją poziomo na środku kafla, 0.1 kafla poniżej jego środka (kafel 1-based (X,Y) zajmuje w świecie `[X-1,X] x [Y-1,Y]`, środek `(X-0.5, Y-0.5)`). `SlideX/Y`: boczne przesunięcie przy wymianie miejsc dwóch jednostek (`IsExchanging`, tabela `SLIDE_LOOKUP`, `U:2352-2380`) i dojście do drzwi domu (`GoInOut`); poza zakresem pierwszego kroku (0 dla stojących i zwykłego marszu) [O].

**Rogi sprite'a (`RP:1052-1054`) [O]**, `id` = klatka, `Pivot`/`Size` ze sprite'a `Units.rxx`:

| Wartość | Wzór |
|---|---|
| `cornerX` (lewy brzeg) | `pX + Pivot[id].X / 40` |
| `cornerY` (dolny brzeg quada) | `RenderFlatToHeight(pX, pY) + (Pivot[id].Y + Size[id].Y) / 40` |
| Quad | lewy dolny róg `(RoundToTilePixel(cornerX), RoundToTilePixel(cornerY))`, szerokość `W/40`, w górę o `H/40` (`RP:1207-1222`); `RoundToTilePixel(v) = Round(v*40)/40` (`Ref\utils\KM_Utils.pas:40-43`, za `house-render.md` §1) |

Zatem sprite jest zakotwiczony pivotem (lewy górny róg = `pX + Pivot.X/40`, `terenY + Pivot.Y/40`). Konwencja `Pivot` jak w domach (`house-render.md` §1) [O].

**Wysokość terenu [O/I].** `RenderFlatToHeight(x, y)` (`Ref\terrain\KM_Terrain.pas:5126-5140`): dwuliniowa interpolacja `RenderHeight` czterech wierzchołków otaczających punkt:
`Xc = clamp(Trunc(x), 0, MapX-1)`, `Yc` analogicznie; wierzchołki `LandExt[Yc+1, Xc+1]` (lewy górny), `[Yc+1, min(Xc+2,MapX)]`, `[min(Yc+2,MapY), Xc+1]`, `[min(Yc+2,MapY), min(Xc+2,MapX)]` (indeksy 1-based, wierzchołek `Land[j,i]` leży w świecie w `(i-1, j-1)`); interpolacja `Mix(x1,x2,t) = x1*t + x2*(1-t)` (`Ref\utils\KromUtils.pas:345-348`), wynik `y - h / 33.333`. Czyli sprite jest podnoszony o wysokość terenu **w punkcie stóp** (pX, pY), z ułamkiem `Frac(pX)`, `Frac(pY)`. To inaczej niż dom (jedna próbka z wierzchołka kafla, `house-render.md` §1) a tak samo jak obiekty mapy (`map-objects-render.md` §1). `RenderHeight` = `Height`, chyba że warstwa `mlFlatTerrain` (`house-render.md` §1). Wysokość nie wchodzi do klucza sortowania.

**Przesunięcia per jednostka [O]:** brak własnych tabel offsetów poza `Pivot` sprite'a i `A.MoveX/MoveY` ładunku serfa (`RP:1105-1106`: `cornerX = pX + (Pivot.X + MoveX)/40`, `cornerY = FlatToHeight + (Pivot.Y + Size.Y + MoveY)/40`, `MoveX/MoveY` z `SerfCarry[ware, dir]` w `unit.dat`, `sprites-units.md` §2/§3.4). Zwierzęta i ryby: te same wzory.

## 3. Klucz sortowania

**Wzór [O]** (`RP:1048`, `:1054`, `:1060`):
```
id0     = klatka akcji `act` (bieżącej!) kierunku `dir` o indeksie UNIT_STILL_FRAMES[dir], bez interpolacji
Feet.Y  = pY + (Pivot[id0].Y + Size[id0].Y) / 40         pY = PositionF.Y - 0.4 + SlideY
Feet.X  = pX                                             (sort go nie używa)
```
Klucz jest **stały względem animacji** (zawsze klatka stojąca bieżącej akcji, nie bieżąca klatka marszu), **bez wysokości terenu**, z ułamkową pozycją (rośnie płynnie przy marszu). Sort: jeden stabilny merge sort po `Feet.Y` rosnąco, remis `<=` zachowuje kolejność dodania (`RP:1997-2086`, `:2031`; `map-objects-render.md` §3). Dzieci (ręce, ładunek) nie mają klucza, idą za rodzicem (`RP:2213-2220`).

**Porównanie [O]:**

| Typ | `Feet.Y` | Źródło |
|---|---|---|
| Jednostka | `PositionF.Y - 0.4 + (Pivot[idStill].Y + Size[idStill].Y)/40` | `RP:1054` |
| Obiekt mapy | `(Y-1) + (Pivot0.Y + Size0.Y)/40` | `map-objects-render.md` §3 |
| Dom | `Loc.Y + max(...)/40 - 1.5` | `house-render.md` §2 |
| Flaga grupy | klucz nosiciela `∓ 0.01` (§5) | `RP:1168`, `UG:2300-2306` |
| Myśl | klucz jednostki `+ 0.02` | `RP:1128-1130` |

Jednostka stoi na kaflu o `PositionF.Y = Y`: jej stopy w świecie `Y - 0.4`, a `(Pivot.Y + Size.Y)/40` jest zwykle bliskie 0..0.2 (pivot sprite'a względem punktu stóp; wartości w RXX, nie weryfikowałem: unverified). Jednostka jest więc rysowana przed (pod) obiektem lub domem z większym `Feet.Y`, po (nad) tym z mniejszym. Bez wartości `Pivot` nie da się podać progów liczbowych (do weryfikacji przez czytnik C++). Dla zachowania identycznego wyglądu wystarczy odtworzyć wzory dosłownie na tych samych danych.

## 4. Animacja

**Klatka [O]:** bez interpolacji (nasz przypadek): `frame = UnitAnim[act, dir].Step[ AnimStep mod Count + 1 ] + 1` (id sprite'a 1-based w `Units.rxx`; `Step[]` 0-based w `unit.dat`) (`Ref\res\KM_ResInterpolation.pas:86-97`, wariant "brak sprite'a interpolacji"). `Count` = długość pętli akcji dla kierunku. Wersja Remake z interpolacją wybiera sprite z `Units.rxa` (id >= 10000, dodatek Remake, nie oryginał; `sprites-units.md` §8), pomijamy [I].

**`AnimStep` jest per jednostka** (`U:142`, int, zapisywany w save `U:2547`). Kiedy rośnie (zawsze `+1` na tick wykonania akcji):

| Stan | Zmiana `AnimStep` | Linia |
|---|---|---|
| Marsz (`WalkTo`) | `Inc` co tick kroku | `KM_UnitActionWalkTo.pas:1323` |
| Zwierzę (`Steer`) | `Inc` co tick (stale w ruchu) | `KM_UnitActionSteer.pas:208` |
| Stanie w miejscu (`Stay`, `StayStill=True`), np. wojsko w spoczynku | `AnimStep := StillFrame` co tick (stała klatka) | `KM_UnitActionStay.pas:111-115` |
| `Stay` z animacją (praca w miejscu) | `Inc` | `KM_UnitActionStay.pas:104-110` |
| Start akcji | `SetAction(a, step)` ustawia `AnimStep := step` | `U:1778-1780` |
| Stworzenie jednostki | `UNIT_STILL_FRAMES[dir]` (żeby nie zmieniały klatki równocześnie) | `U:1255` |

**Klatka stojąca [O]:** `UNIT_STILL_FRAMES: array [dirNA..dirNW] of Byte = (0,3,2,2,1,6,7,6,6)` (`RU:181`; wartości per kierunek w tabeli `sprites-units.md` §3.1). `SetActionStay(t, uaWalk)` z `StayStill=True` (domyślne) wymusza `StillFrame = Step = UNIT_STILL_FRAMES[Direction]` (`U:1806-1814`). Wojsko bez rozkazu: `SetActionStay(50, uaWalk)` w `UpdateState` (`Ref\units\KM_UnitWarrior.pas:1126`), a powtarzane co 50 ticków. **Wojsko i cywile w spoczynku nie animują się** (brak przestępowania): wyświetlana klatka = `Step[still mod Count + 1]` animacji `uaWalk` [O]. Wyjątek: `Stay` z `StayStill=False` i akcją pracy (np. drwal): animuje `Count` klatek pętli (`KM_UnitActionStay.pas:103-110`), poza zakresem.

**Marsz [O]:** pętla klatek `uaWalk[dir]`, jedna klatka na tick, długość pętli `Count` z `unit.dat`. Przy zmianie akcji `AnimStep` bywa zachowany dla płynności (`WalkTo`: zapis/odtworzenie `animStep`, `KM_UnitActionWalkTo.pas:598-636`; `AbandonWalk`: "use current anim step", `U:1997`).

**Zwierzęta [O]:** `Steer` nie ma klatki spoczynkowej; zwierzę stoi tylko gdy utknęło (`fStuckFor`), wtedy `AnimStep` nie rośnie (`KM_UnitActionSteer.pas:164-172` powrót przed `Inc`). Akcja do rysowania = `V.Action` (`GetPaintActionType` zwraca `aAct`, `U:1128-1131`), zwykle `uaWalk`. Kierunek zmienia się przy wyborze następnego kafla (`:179`), losowo z preferencją sąsiednich kierunków (`:116-125`; to logika symulacji).

**Ryby (stadium) [O]:** akcja do rysowania zależy od liczby ryb w ławicy `fFishCount` (start 10, `UNIT_FISH_COUNT_DEFAULT`, `RU:197`): `>8 -> uaWork1`; `7-8 -> uaDie`; `5-6 -> uaSpec`; `3-4 -> uaWork`; `1-2 -> uaWalk` (`U:1182-1201`). Zmniejsza się przy łowieniu (`ReduceFish`, `U:1204-1210`); przy 0 ryba ginie. Pozycja i klatka jak zwierzę (te same `Steer`). Klatka stojąca/ID0 do klucza: `UNIT_STILL_FRAMES[dir]` w animacji **tej akcji**. W edytorze zawsze domyślne stadium (`RP:1186-1187`).

## 5. Flaga grupy

**Kto nosi [O]:** pierwszy członek grupy `fMembers[0]` (`UG:513-518`); rysowana tylko jedna flaga na grupę (`UG:2289-2339`). Gdy nosiciel ginie/niewidoczny - brak flagi (`:2319-2320`). Sama jednostka-nosiciel rysuje się normalnie (jako każde wojsko).

**Sprite i licznik klatek [O]:** flaga to animacja `uaWalkArm` **typu jednostki nosiciela** i **kierunku nosiciela** (`V.Dir`): `idFlag = UnitAnim[type, uaWalkArm, dir]` klatka `FlagAnim mod Count + 1` (`RP:1171`, `ResInterpolation:86-97`). Licznik `FlagAnim` = `fTicker` grupy (zwykły `Inc` raz na tick w `TKMUnitGroup.UpdateState`, `UG:2262`; start 0; zapisywany w save `UG:459`); w edytorze `gTerrain.AnimStep` (`UG:2322-2323`). Czyli flaga animuje się 1 klatka/tick, a faza zależy od wieku grupy, nie od pozycji; grupy utworzone o różnych tickach machają w różnej fazie [O]. Początek `fTicker` = 0 (unverified: brak jawnej inicjalizacji w konstruktorze, domyślne zerowanie pól klasy Delphi).

**Pozycja flagi [O]** (`RP:1140-1181`, `UG:2298-2307`):
```
(pX, pY) = paint pos nosiciela (wzór §2) ; pY += -0.01 jeśli kierunek in {SE,S,SW,W} (flaga ZA jednostką), +0.01 w pozostałych (N,NE,E,NW; flaga PRZED jednostką)
g        = UNIT_TO_GROUP_TYPE[typ nosiciela]
flagX    = pX + (Pivot[idFlag].X + FlagXOffset[g, dir]) / 40 - 0.5
flagY    = RenderFlatToHeight(pX, pY) + (Pivot[idFlag].Y + FlagYOffset[g, dir] + Size[idFlag].Y) / 40 - 2.25
ground   = pY + (Pivot[id0].Y + Size[id0].Y) / 40        (id0 = klatka stojąca bieżącej akcji nosiciela)
AddSpriteG(rxUnits, idFlag, 0, flagX, flagY, pX, ground, FlagColor)
```
`FLAG_X_OFFSET = 0.01` (nazwa myląca, przesunięcie w Y) (`RU:193`). `IsFlagRenderBeforeUnit(dir) = dir in [SE, S, SW, W]` (`UG:2032-2035`).

**Tabele przesunięć w pikselach** (`RP:1144-1154`), kolumny w kolejności `TKMDirection`: `NA, N, NE, E, SE, S, SW, W, NW` (`Ref\common\KM_Points.pas:8`):

| Grupa | | NA | N | NE | E | SE | S | SW | W | NW |
|---|---|---|---|---|---|---|---|---|---|---|
| Melee | X | 0 | 10 | -1 | 2 | 1 | -6 | -10 | 4 | 13 |
| Melee | Y | 0 | 28 | 30 | 30 | 26 | 25 | 24 | 25 | 27 |
| AntiHorse | X | 0 | 6 | 5 | 7 | -3 | -10 | -4 | 10 | 9 |
| AntiHorse | Y | 0 | 23 | 25 | 25 | 21 | 20 | 19 | 20 | 22 |
| Ranged | X | 0 | 8 | 6 | 6 | -6 | -8 | -3 | 8 | 6 |
| Ranged | Y | 0 | 28 | 30 | 30 | 26 | 25 | 24 | 25 | 27 |
| Mounted | X | 0 | 6 | 2 | 3 | -5 | -10 | -8 | 5 | 6 |
| Mounted | Y | 0 | 4 | 16 | 16 | 4 | 5 | 2 | 3 | 4 |

Typ jednostki -> grupa (`Ref\common\KM_Defaults.pas:685-698`): Melee = Militia, AxeFighter, SwordFighter, Barbarian, Warrior; Ranged = Bowman, Crossbowman, Rogue; AntiHorse = LanceCarrier, Pikeman, Rebel; Mounted = Scout, Knight, Vagabond. (`FlagYOffset` dla Mounted jest mały, bo sprite jeźdźca jest wyższy, a `Pivot.Y` flagi liczy się od innej bazy: wyjaśnienie unverified.)

**Kolejność względem jednostki [O]:** flaga ma własny klucz = klucz jednostki `∓ 0.01`, więc dla `SE, S, SW, W` jest rysowana tuż przed korpusem (zasłonięta przez niego), dla `N, NE, E, NW` tuż po (na wierzchu). Myśl ma `+ 0.02`, więc zawsze nad flagą (`RP:1130`, `RU:194`). Inne jednostki/obiekty o kluczu między nimi praktycznie nie występują (różnica 0.01 kafla).

**Kolor flagi [O]:** `gHands[FlagBearer.Owner].GameFlagColor` (`UG:2061`); zaznaczona grupa (`gMySpectator.Selected = Self`) dostaje podświetlenie: czarny-szary `$FF404040`, jeśli suma RGB bazowego > `$240`, w przeciwnym razie biały `$FFFFFFFF` (`UG:2058-2068`). Podświetlenie zaznaczenia nie jest potrzebne na start. `GameFlagColor` zależy od trybu kolorów graczy (`house-render.md` §4).

## 6. Kolor drużyny i cień

- **Kolor drużyny [O]:** `RX_INFO[rxUnits].TeamColors = True` (`Ref\res\KM_ResTypes.pas:324`); w odróżnieniu od domów **bez ograniczenia `id > 400`** (tylko dla `rxHouses`, `Ref\res\KM_ResSpritesEdit.pas:149-152`): każdy piksel palety o indeksie 24..30 (paleta domyślna, `Palette <> pallin`) staje się maską (alfa wg indeksu: 24,30 -> `$60`; 25,29 -> `$90`; 26,28 -> `$C0`; 27 -> `$FF`) i bazowym szarym (`<27` ciemny, `>=27` jasny) (`:156-166`). Nakładanie jak w domach: drugi quad `Alt` z kolorem wierzchołka = kolor drużyny (`RP:1226-1237`; `house-render.md` §4). Każda klatka ciała/rąk/flagi jednostki dostaje `GameFlagColor` właściciela (`U:511-520`, `:884-891`, `UnitWarrior:1145`); ładunek serfa i ręce także (`RP:1107`, `:1062`). Czy dana klatka ma maskę, wynika z danych (`HasMask`, `Mask`), nie z typu animacji [I].
- **Zwierzęta i ryby [O]:** brak właściciela (`HAND_ANIMAL`), kolor `$FFFFFFFF` (`U:1159`). Biały kolor z alfą 255 przy masce dałby białe piksele, więc sprite'y zwierząt najpewniej nie mają pikseli 24..30 (unverified; czytnik C++ powinien sprawdzić `HasMask` dla zwierząt). Dla pewności kolor nakładki dla zwierząt = „brak nakładki” jest wierną implementacją tylko, jeśli maski nie ma.
- **Cień [O/I]:** jak w domach: sprite w `Units_a.rxx` (te same id co `Units.rxx`) ma cień jako półprzezroczyste piksele wewnątrz quada; `ssOnlyShadow` (soft shadows, offline), poza dymkami myśli `6251-6322` (`ssWhole`) i animacjami śmierci (`Ref\res\KM_ResSprites.pas:324-334`, `RXXPacker`; `map-objects-render.md` §4). Tekstura RGBA8 przy `AlphaShadows` (`KM_ResSprites.pas:1300-1301`). Cień nie jest osobnym przebiegiem; kolejność = kolejność sprite'a [O]. W `AddSpriteG` obliczany jest `SizeNoShadow`/`SelectionRect` wyłącznie do zaznaczania myszą (`RP:2109-2125`, Internal).

## 7. Interpolacja Remake'a (tylko kontekst, Internal)

| Co | Zachowanie | Linia |
|---|---|---|
| Stan wizualny | `TKMUnitVisual`: `fCurr`, `fPrev`, `fPrevPrev`; `UpdateState` przesuwa co tick | `UV:170-175` |
| Pozycja i slide | `Lerp(fCurr, fPrev, aLag)` (lag 0 = stan bieżący) | `UV:111-113` |
| Kierunek i akcja | w trakcie ticka trzymane z `fPrev` ("nie zmieniaj, dopóki poprzednia nie skończona"); wyjątek: jednostka, która dopiero ruszyła (`fPrevPrev.Pos = fPrev.Pos`) bierze `fCurr.Dir/Action` i cofa `AnimStep` o 1 | `UV:115-165` |
| Animacja | tylko `AnimFraction = 1 - lag` wybiera podklatkę sprite'a interpolacji (`INTERP_LEVEL`); jeśli sprite brak lub wyłączone w ustawieniach, klatka całkowita | `UV:128`, `ResInterpolation:89-97` |
| Brak interpolacji | `AnimStep`, klucz sortowania `id0` (frakcja 0), pivot/rozmiary z klatki całkowitej | `RP:1047-1054` |

Wniosek dla nas (zgodnie z założeniem briefu: pozycje prev/curr, animacje bez interpolacji): interpolować należy `PositionF` (i slide); `Dir`/`Action` brać z tego samego stanu co `AnimStep`, a przy rozbieżności wybrać spójnie (`fPrev` w ruchu = opóźnienie o 1 tick względem symulacji, zgodnie z Remake). Dokładne `aTickLag` -> frakcja ticka: nie zbadane (unverified; `RP:285`, `Ref\game\KM_GameParams.pas:233-235`).

## 8. Rzeczy niewymagane na start (tylko odwołania)

| Element | Gdzie |
|---|---|
| Zaznaczenie jednostki/grupy, podświetlenie | `RP:1781-1853` (`TryRenderUnitOrGroup`), `UG:2058-2068`, `RP:2109-2125` (`SelectionRect`) |
| Pasek HP / stan | `Ref\gui` (nie badane) |
| Myśli (dymki) | `RP:1111-1137`, `RU:184-186` (zakresy `6250..6321`), `sprites-units.md` §3.5/§4.1 |
| Pociski (strzały, bełty, kamienie) | `RP:1005-1036`, `Ref\KM_Projectiles.pas:362` |
| Ładunek serfa | `RP:1092-1108` |
| Jedzenie w karczmie (`AddHouseEater`) | `RP:1073-1089` |
| Wejście/wyjście z domu, slide w drzwiach | `KM_UnitActionGoInOut.pas:338-444`, `UV:98-109` |
| Wymiana miejsc (slide) | `U:2318-2380` |
| Walka, szturm, śmierć | `KM_UnitActionFight.pas`, `KM_UnitActionStormAttack.pas`, `U:506` |
| Wirtualni członkowie grupy w edytorze map | `UG:2325-2333` |
| Debug: `SHOW_UNIT_MOVEMENT`, `SHOW_TILE_UNIT`, `SHOW_GROUP_MEMBERS_POS` | `RP:1064-1069`, `U:2698-2702`, `UG:2341-2343` |
| Warstwa wyłączania jednostek (`mlUnits`) | `KM_Hand.pas:313`, `:2245` |

## 9. Minimalny zakres pierwszego kroku

Cel: stojące jednostki, grupy z flagą, zwierzęta (w tym ryby) jak w Remake, w jednej liście sprite'ów z domami i obiektami.

**Per jednostka symulacja musi dostarczyć rendererowi:**

| Pole | Typ (stałoprzecinkowy) | Uwagi |
|---|---|---|
| `type` | id typu jednostki | wybór `UnitAnim`, grupy flagi, danych `unit.dat` |
| `pos` (curr, prev) | pozycja ułamkowa 1-based, np. ułamek kafla w 1/N (N dzielne przez 40 i 240) | interpolowana renderem; `pX/pY` liczy renderer ze wzoru §2; stojące: curr = prev |
| `dir` | `dirN..dirNW` (1..8) | także dla flagi |
| `action` | `uaWalk` dla stojących/idących; dla ryby `uaWalk/uaWork/uaSpec/uaDie/uaWork1` wg `fishCount` | wyznacza `UnitAnim[act, dir]` i `id0` |
| `animStep` | licznik klatek całkowity | stojący: `UNIT_STILL_FRAMES[dir]` (nie zmienia się); idący i zwierzę: +1 na tick; ustawiany przy starcie akcji |
| `visible` | bool | `false` = w domu, pomijać |
| `owner colour` | kolor drużyny lub „brak” (zwierzęta) | dla zwierząt kolor nakładki biały/brak |
| `slide` | dla idących: (0,0) | wymiana miejsc/drzwi poza pierwszym krokiem |

**Per grupa wojska:** `flagBearer` (pierwszy członek, jego pola jak wyżej), `flagTicker` (licznik ticków grupy, +1 na tick, zapisywany), flaga ma kolor właściciela; typ nosiciela daje grupę (Melee/AntiHorse/Ranged/Mounted).

**Co liczy renderer z danych gry (nie z symulacji):** `Pivot`/`Size` sprite'ów z `Units.rxx`, `UnitAnim` z `unit.dat` (`Count`, `Step[]`), `RenderHeight` wierzchołków, klucz sortowania §3, pozycje §2 i §5, tabele §5, maski/cienie z `_a`/RXX.

**Kolejność dodania do listy** (przy remisie): per ręka: jednostki, grupy (flagi), domy; zwierzęta na końcu (wiele rąk: ręka 0..n-1). Dla jednej jednostki: korpus -> dzieci. Dla grupy: flaga jako osobny wpis z kluczem nosiciela `∓ 0.01`.

**Luki / unverified (do sprawdzenia przez czytnik C++ lub następną sesję):**
1. Wartości `Pivot`/`Size` sprite'ów jednostek i progi względem domów (§3).
2. Czy sprite'y zwierząt mają maskę drużyny (§6).
3. Początkowa wartość `fTicker` grupy i faza flagi po wczytaniu misji (§5).
4. Dokładny `aTickLag` i przebieg `GetLerp` poza ruchem (§7).
5. Czy animacja stojąca `uaWalk` ma `Count` > ... i czy `UnitAnim[uaWalkArm]` wojska istnieje dla wszystkich 14 typów wojska (`sprites-units.md` §5).
6. Przestępowanie wojska w oryginale KaM (poza Remake): nie badane; w Remake brak (`KM_UnitActionStay.pas:111-115`).

## Uzupełnienia (O1–O6)

Skróty: `RP` = `Ref\render\KM_RenderPool.pas`, `RI` = `Ref\res\KM_ResInterpolation.pas`. Odpowiedzi na pytania O3 i O6 z przeglądu units §12 (w historii gita) (O1, O2, O5, pełne O6: `unit-placement.md`, Uzupełnienia).

### O3. Co rysuje renderer, gdy id klatki = 0 (`Step = -1`)

**Nic [O].** `TKMRenderPool.AddUnit` liczy `id := Interpolation.UnitAction(...)` i natychmiast `if id <= 0 then Exit;` (`RP:1047-1049`); sprite 0 nie jest rysowany ani zastępowany innym. To samo dla: `AddHouseEater` (`RP:1079-1080`), `AddUnitCarry` (`RP:1100-1102`) i flagi grupy `AddUnitFlag` (`RP:1171-1172`, flaga pominięta, jednostka nie).
- Skąd 0: `UnitAction` zwraca `A.Step[step] + 1` (`RI:97`), gdy interpolowany sprite jest niedostępny; `Step = -1` daje więc `0`. Ten fallback włącza się także przy wyłączonej interpolacji lub gdy sprite ma szerokość 0 (`RI:94-97`). `step = aStep mod Count + 1` (`RI:88`), więc indeks jest zawsze w 1..Count.
- `AddUnitThought` nie ma tego zabezpieczenia (`RP:1111-1136`, brak `Exit` przy `id <= 0`); dotyczy tylko myśli, nie jednostek ani flag.
- Dla rekonstrukcji: klatka o wartości -1 w `unit.dat` oznacza „brak sprite'a w tej klatce” i ma być pomijana (jednostka niewidoczna w tej klatce, bez błędu); cień i inne warstwy tej jednostki liczone są osobno (unverified, czy cień ma własne pomijanie).
- Uwaga: `id0` (stojąca klatka do wyliczenia `ground`) liczone jest przed wyjściem (`RP:1048`) i też może być 0; po `Exit` nie jest używane. Gdyby `id>0`, a `id0=0`, `Pivot[0]/Size[0]` dałyby `ground` z indeksu 0 (unverified, czy ten przypadek występuje w danych).

### O6 (odwołanie). Faza flagi w pierwszej klatce

`fTicker` grupy startuje od 0 i rośnie o 1 na tick (`UG:19, 2262`), więc `FlagAnim=0` -> klatka 1 pętli `uaWalkArm` w pierwszej klatce gry; szczegóły i źródła w `unit-placement.md`, sekcja „Uzupełnienia (O1–O6)”, punkt O6. Zamyka lukę nr 3 powyżej (stan: zweryfikowane z kodu, bez testu w grze).
