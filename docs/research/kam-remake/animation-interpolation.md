# Wygładzanie animacji (interpolated animations) w KaM Remake

Skróty ścieżek: `Ref\` = `D:\Projekty\kam_remake_ref\src\`, `Utils\` = `D:\Projekty\kam_remake_ref\Utils\`. Tagi: **[O]** obserwowalne, **[I]** wewnętrzne (jak robi to Remake).
Powiązane (nie powtarzam): układ RXA w [data-formats.md](data-formats.md) (sekcja "Treść RXA"), `interp.dat` tamże, wymiar problemu w [sprites-units.md](sprites-units.md) §8.

## Q1. Nazwa opcji, wartość domyślna, miejsce odczytu

| Co | Wartość | Źródło |
|---|---|---|
| Etykieta w UI (EN) | **"HD animations"** (tekst 1526), podpowiedź "Increase number of frames used in animations" (1528) [O] | `D:\Gry\KaM Remake Beta r16397\data\text\text.eng.libx:1473-1475`; `KM_TextIDs.inc` (w repo Remake, root) `TX_MENU_OPTIONS_LERP_ANIMS = 1526`, `TX_SETTINGS_LERP_ANIMS_HINT = 1528` |
| Opcja nadrzędna | **"HD movements"** (1516), podpowiedź "Increase units and projectiles movement resolution" (1518) [O] | `KM_TextIDs.inc` `TX_MENU_OPTIONS_LERP_RENDER = 1516`, `TX_SETTINGS_LERP_RENDER_HINT = 1518` |
| Pole w ustawieniach | `GFX.InterpolatedRender` (movements) i `GFX.InterpolatedAnimations` (animations) [I] | `Ref\settings\KM_GameSettings.pas:21-29` |
| Zależność [O] | Opcja "HD animations" jest efektywna tylko przy włączonym "HD movements": getter zwraca `InterpolatedRender and fInterpolatedAnimations` | `KM_GameSettings.pas:273-276` |
| UI [O] | Checkbox "HD animations" jest nieaktywny (`Enabled = False`), gdy "HD movements" wyłączone | `Ref\gui\pages_common\KM_GUICommonOptions.pas:294-300,582-584,659-662` (panel GFX, y = 30 i 50) |
| Wartość domyślna [O] | **obie `False`** (`AsBoolean(False)`) | `KM_GameSettings.pas:492-493` |
| Plik ustawień [I] | węzeł XML `Game / GameCommon / Tweaks`, atrybuty `InterpolatedRender`, `InterpolatedAnimations` | `KM_GameSettings.pas:348,427,490-493,681-684` |
| Dodatkowy warunek zasobów [O] | Klatki pośrednie są w `.rxa`, a `.rxa` ładuje się tylko przy `GFX.AlphaShadows` (domyślnie `True`). Bez `.rxa` sprite'y pośrednie nie istnieją i działa fallback (Q3) | `KM_GameSettings.pas:406`; `Ref\res\KM_ResSprites.pas:1968-1976` |

Wniosek [O]: dwa niezależne przełączniki. "HD movements" = wygładzony ruch (pozycja jednostek i pocisków, render opóźniony o jeden tick). "HD animations" = dodatkowo 8 podklatek na krok animacji. Obie domyślnie wyłączone, więc "klasyczny" wygląd = 1 sprite na krok.

## Q2. Źródło klatek pośrednich

**Pliki [O/I]** (instalacja r16397, potwierdzone Globem w `D:\Gry\KaM Remake Beta r16397\data\`):

| Plik | Rola |
|---|---|
| `data\defines\interp.dat` | tabela: (typ animacji, krok, podkrok) -> id sprite'a |
| `data\sprites\Units.rxa`, `Houses.rxa`, `Trees.rxa` | atlasy ze **wszystkimi** sprite'ami danego RX (z miękkimi cieniami, jak `_a.rxx`) **plus doklejone sprite'y interpolowane** |
| `data\sprites\GUI.rxa` | istnieje, ale bez sprite'ów interpolowanych (`KM_RXXPacker.pas:203-204`) |
| `Tileset` | brak `.rxa` (`KM_RXXPacker.pas:149` pakuje `.rxa` tylko dla Houses, Units, GUI, Trees) |

Ładowanie `interp.dat` raz przy starcie zasobów: `Ref\res\KM_Resource.pas:248-252` (ścieżka `data\defines\interp.dat`). Brak pliku = cichy brak interpolacji (`KM_ResInterpolation.pas:51`).

**Format `interp.dat`** (`Ref\res\KM_ResInterpolation.pas:8-18,47-77`) [I], little-endian i32, bez nagłówka globalnego; sekcje kolejno, każda poprzedzona znacznikiem ASCII (spacje wchodzą w znacznik):

| # | Znacznik (bajty) | Tablica | Wymiary | Liczba i32 |
|---|---|---|---|---|
| 1 | `UnitAction` (10) | `[UNIT_MIN..UNIT_MAX][UNIT_ACT_MIN..UNIT_ACT_MAX][dirN..dirNW]` | `utSerf..utDuck`, `uaWalk..uaWalkBooty2`, 8 kierunków | n * 240 |
| 2 | `SerfCarry ` (10) | `[WARE_MIN..WARE_MAX][dirN..dirNW]` | `wtTrunk..wtFish`, 8 kier. | n * 240 |
| 3 | `UnitThoughts  ` (14) | `[thNone..thDismiss]` | 9 myśli | 9 * 240 |
| 4 | `Trees ` (6) | `[0..255]` | `OBJECTS_CNT = 255` (`Ref\res\KM_ResMapElements.pas:49`) | 256 * 240 |
| 5 | `Houses` (6) | `[HOUSE_MIN..HOUSE_MAX][TKMHouseActionType]` | `htArmorSmithy..htWoodcutters` x akcje domu | n * 240 |
| 6 | `Beasts` (6) | `[1..3][1..5][1..3]` | 1 = Swine, 2 = Stables, 3 = Market; zwierzę 1..5; wiek 1..3 | 45 * 240 |

Pojedynczy wpis `TKMInterpolation = array[1..30, 0..7] of Integer` (`:12`): 30 kroków x 8 podkroków = 240 i32 = 960 B. Autor generatora asertuje rozmiar każdej sekcji (`AnimInterpForm.pas:1126,1155,1180,1207,1236`). Liczby elementów enumów (dokładne wymiary) do zweryfikowania czytnikiem C++ (sekcja 1 z `sprites-units.md` §8 podaje 36 x 13 x 8 i 28 x 8).

**Znaczenie komórki `[krok k][podkrok s]`** (zapis: `Utils\AnimInterp\AnimInterpForm.pas:399-540,351-358`) [I]:
- `s = 0`: id **oryginalnego** sprite'a kroku k (1-based, czyli `unit.dat Step + 1`).
- `s = 1..7`: id sprite'ów **pośrednich** między krokiem k a k+1 (zawijanie na końcu pętli: `Step[(k mod Count)+1]`, `:438`). Czyli 7 klatek pośrednich na parę kolejnych klatek, razem 8 podkroków (`INTERPOLATION_MULTIPLIER = 8`, `:102`).
- Wartość `-1` = brak (kroki > `Count`, animacje puste/nieobsługiwane, `WriteEmptyAnim :351-358`).
- Gdy krok k i k+1 mają ten sam sprite, wszystkie 8 komórek = ten sam id (`:453-458`), bez nowych sprite'ów.
- Deduplikacja: ta sama para (A, B) w pamięci podręcznej -> te same id, a para odwrócona (B, A) -> id w odwrotnej kolejności (`:462-483`). Nowe id przydzielane rosnąco od `fPicOffset`, po 7 na parę (`:485-497`).
- **Animacje "wolne"** (kolejne kroki powtarzają ten sam sprite co 2/3/4 ticki, `GetAnimPace :144-149`): tylko drzewa (pace 2..4) i `htButchers/haIdle` (`:939-944,991-995`). Interpolacja obejmuje cały odstęp: blok `8*pace` komórek w płaskiej tablicy `[krok][podkrok]` zaczyna się od oryginału, reszta (`8*pace - 1`) to klatki pośrednie (`InterpolateAnimSlow :543-646`). Odczyt jest taki sam (indeks `[krok][podkrok]`), więc czytnik nie musi o tym wiedzieć.
- Zegar szkoły (`htSchool`, `haWork1..haWork5`) celowo NIE jest interpolowany: wszystkie 8 komórek = oryginał (`:967-975`).

**Skąd bierze się grafika klatek pośrednich** [I]:
1. **Offline, narzędziem `Utils\AnimInterp`** (Delphi, ręcznie uruchamiane, `AnimInterp.dpr`). Dla każdej pary kolejnych klatek eksportuje PNG (osobno warstwa bazowa, cień, maska koloru drużyny; `ExportImageForInterp`, `AnimInterpForm.pas:282-347`), wywołuje zewnętrzną sieć **DAIN** (`DAINAPP.exe`, interpolacja klatek wideo, `-in 8`, `GetDainParams :192-217`) i tnie wynik. Kod DAIN nie jest w repo (`fFolderDain = 'DAIN_APP Alpha 1.0\'`, `:170`).
2. Dla jednostek niosących coś (`uaWalkArm/Tool/Booty`, `SerfCarry`) i domów generator interpoluje względem klatki bazowej (tło = stały sprite), potem kadruje do wspólnych granic pary (`ProcessInterpImage :731-840`, `ProcessUnit :866-872`, `ProcessHouseAction :977-997`).
3. Wynik per klatka: `<RX#>_<id>.png` (RGBA, cień w kanale alfa: tło czarne z alfą z maski cienia, bazowy sprite nałożony), opcjonalnie `<RX#>_<id>m.png` (maska koloru drużyny) i `<RX#>_<id>.txt` (6 liczb: pivot X, pivot Y oraz 4 przesunięcia `SizeNoShadow`) (`:824-836`). `RX# = Ord(TRXType)+1`.
4. Ścieżka wynikowa `SpriteInterp\Output\<RX#>\` **nie jest w repo Remake'a** (Glob `**/SpriteInterp*` pusty), więc PNG-i nie są dostępne poza gotowymi `.rxa`. `interp.dat` generator zapisuje do `data\defines\interp.dat` (`:1094`).
5. `Utils\RXXPacker` w pakowaniu `.rxa` dokleja PNG-i z folderu: nazwy `X_nnnn.png`, `nnnn` = id sprite'a, dowolna długość (`Ref\res\KM_ResSprites.pas:1023-1105`, `KM_RXXPacker.pas:201-223`), "cienie już zmiękczone" (`aSoftenShadows = False`). Zapis: `SaveToRXAFile` (`Ref\res\KM_ResSpritesEdit.pas:717-782`).

**Zakresy id (offset startowy generatora)** [I]: Units od **9300**, Trees od **260**, Houses od **2100** (`AnimInterpForm.pas:1050-1052,1073,1081,1088`). Jednostki, myśli, SerfCarry dzielą jeden licznik id w rxUnits (kolejność: UnitAction, SerfCarry, UnitThoughts). Beasts i Houses dzielą licznik w rxHouses. Wcześniejszy research podaje "id >= 10000" i liczbę 63198+10173+2869 sprite'ów w eksporcie (`original-assets.md:46`, niezweryfikowane tu): importer nie powinien zakładać stałej granicy, tylko "id > liczba sprite'ów w `.rxx`" (unverified, które z dwóch jest prawdą dla r16397).

**W runtime** nic nie jest generowane: render tylko wybiera gotowy sprite z tabeli [I].

## Q3. Wybór klatki między tickami

**Czas** [I]. `TKMGame.Render` (`Ref\game\KM_Game.pas:1540-1549`):
```
tickLag  = clamp(1 - TimeSince(lastUpdateState) / GameTickInterval, 0, 1)   (jeśli InterpolatedRender)
TickFrac = 1 - tickLag  =  elapsed / tickInterval   (0 tuż po ticku, 1 tuż przed kolejnym)
```
Bez `InterpolatedRender`: `tickLag = 0` (stan bieżący), a `TickFrac` = 1.0, ale opcja animacji jest wtedy i tak wyłączona (Q1).

**Wzór podklatki** (identyczny we wszystkich 7 funkcjach `TKMResInterpolation`, `KM_ResInterpolation.pas:80-219`) [O]:
```
step    = animStep mod Count + 1                      // 1..Count
subStep = clamp(floor(8 * stepFrac), 0, 7)
id      = table[ ...., step, subStep ]
jeśli opcja wyłączona  LUB id <= 0  LUB id > RXData.Count  LUB Size[id].X == 0:
        id = anim.Step[step] + 1                      // klasyczna klatka
```
- Fallback jest **per podklatka**: brakujący/pusty sprite pośredni = pokazujemy oryginał kroku, nie poprzednią podklatkę (`:93-97`).
- Widoczny efekt [O]: w obrębie jednego ticku sprite zmienia się 8 razy równomiernie, od klatki kroku k (frac 0) do prawie klatki k+1 (podkrok 7 = frac >= 0.875); pełna klatka k+1 pojawia się na początku następnego ticku.
- Myśli (thought bubbles) bez interpolacji idą **wstecz**: `id = UNIT_THOUGHT_BOUNDS[th,2] + 1 - step` (`:127-128`), granice w `Ref\res\KM_ResUnits.pas:184-186`.
- Drzewa: gdy animacja nie jest pętlą (`aLoop = False`, np. ścinanie) i to ostatni krok, `subStep = 0` (brak interpolacji "po" końcu, `:162-165`).
- Pociski: `UnitActionByPercent` (`:101-109`): `fracStep = min(percent,1) * (Count-1)`, krok = `Trunc`, ułamek = `Frac`. Strzała = animacja `utBowman/uaSpec`, bełt = `utCrossbowman/uaSpec`, kamień procy = `utRogue/uaSpec`, kamień wieży = `utRecruit/uaSpec` (`Ref\render\KM_RenderPool.pas:1015-1018`).

**Skąd `AnimStep` i `StepFrac` dla jednostek** (`Ref\units\KM_UnitVisual.pas:90-167`, wołane przez `GetLerp(tickLag)` w `Ref\units\KM_Units.pas:500,876,1029,1144`, `KM_UnitWarrior.pas:1139`) [O/I]:
- Render jednostki jest **opóźniony o 1 tick**: pozycja `PositionF` i poślizg `Slide` = `Lerp(curr, prev, tickLag)` (`:111-113`). Przy `tickLag = 1` pokazywany jest `prev`, przy 0 `curr`.
- Dla ruchu: kierunek, akcja i `AnimStep` brane z `fPrev` (nie zaczyna nowej akcji/kierunku, póki poprzednia się nie skończy, `:148-152`), `AnimFraction = 1 - tickLag = TickFrac` (`:128`).
- Jednostka, która dopiero ruszyła (`fPrevPrev.Pos == fPrev.Pos`): akcja i kierunek z `curr`, `AnimStep = curr.AnimStep - 1` (cofnięcie z zawinięciem do `Count-1`), też `AnimFraction = TickFrac` (`:131-145`).
- Stoi w miejscu: `AnimFraction = TickFrac` tylko gdy `curr.Action == prev.Action`, `curr.Dir == prev.Dir` i `curr.AnimStep - prev.AnimStep == 1`; inaczej **0** (czyli pełna oryginalna klatka, `:161-164`).
- Gdy `tickLag = 0` (np. brak lagu): stan `curr`, `AnimFraction = 0` (`:115-121`).
- **Pozycja jest interpolowana niezależnie** od opcji animacji (zależy tylko od "HD movements"): z `GetLerp`. Przy "HD movements" wyłączonym wszystko = `curr`, bez opóźnienia.

**Obiekty terenu i domy** używają `gTerrain.AnimStep` (bieżący tick, **bez** opóźnienia) i `TickFrac` bezpośrednio (`KM_RenderPool.pas:611,641,855,987,1132`):
- Domy: akcje ciągłe (`CONTINUOUS_ANIMS`, dym/ogień/flagi) od `gTerrain.AnimStep`; pozostałe od `aAnimStepPrev`, tylko gdy `aAnimStep = aAnimStepPrev + 1` (inaczej brak interpolacji, unika złego zapętlenia, `:855-862`). `WorkAnimStepPrev` nie jest zapisywany w save (`Ref\houses\KM_Houses.pas:210`).
- Rysowanie: sprite pośredni jest zwykłym sprite'em w `rxUnits/rxHouses/rxTrees` z własnym pivotem i rozmiarem (dla jednostek też `SizeNoShadow`), więc offsety liczy się z jego własnych `Pivot/Size` (`KM_RenderPool.pas:1052-1054`). Stopy/"ziemia" jednostki liczone z `id0` = klatka stojąca `UNIT_STILL_FRAMES[dir]` (`:1048,1054`), nie z bieżącej podklatki.

## Q4. Zakres: co ma klatki pośrednie

Źródło: listy i reguły w generatorze (`AnimInterpForm.pas:109-142` `UNIT_SUPPORTED_ANIMS`, `:843-1032`).

| Grupa | Interpolowane | Wyłączone / uwagi |
|---|---|---|
| **Jednostki cywilne** (Serf..Recruit) | `uaWalk`, `uaDie` (tło białe, bez prostych cieni), `uaEat`; dla zawodów `uaWork`, `uaWork1/2`, `uaWalkTool/Tool2/Booty/Booty2` zależnie od zawodu (np. Worker: Walk, Work, Die, Work1, Work2, Eat) | `uaWorkEnd` i `uaSpec` poza listą poza Recruit/łucznikami; Recruit: Walk, Spec, Die, Eat |
| **Serf niosący towar** | `SerfCarry` dla każdego towaru `wtTrunk..wtFish` x 8 kierunków | Tło = chód serfa (`ProcessSerfCarry :876-893`) |
| **Wojsko** (Militia..Warrior) | `uaWalk`, `uaWork` (atak), `uaSpec` (jednostki dystansowe), `uaDie`, `uaWalkArm` (flaga) | Flagi: bez tła bazowego (`UseBase` tylko dla cywilów, `:866-867`) |
| **Zwierzęta** | wilk: `uaWalk`; ryby (`utFish`): `uaWalk..uaWork1`; pozostałe zwierzęta: `uaWalk` | -- |
| **Myśli** | 8 typów `thEat..thDismiss` (bez `thNone`), cień uproszczony nie jest używany | `:896-920` |
| **Pociski** | strzała, bełt, kamień procy, kamień wieży (sprite'y z `uaSpec` odpowiednich jednostek) | `KM_RenderPool.pas:1015-1018` |
| **Drzewa i obiekty animowane** (`mapelem` z `Anim.Count > 1`) | wszystkie obiekty `0..255` z animacją, w tym zboże i winorośl (4 obiekty na kafel, `RenderMapElement4 :631-645`) | tylko `Trees.rxa`; kafle terenu (woda, lawa) w ogóle nie używają `TickFrac` |
| **Domy** | wszystkie akcje `TKMHouseActionType`: `haWork1..5`, `haSmoke`, `haFlagpole`, `haIdle`, `haFlag1..3`, `haFire1..8` itd., o ile `Count > 1` | Wyjątek: zegar szkoły `htSchool` + `haWork1..5`. Bez tła bazowego (`useBase = False`) dla: ArmorWorkshop, Stables, WatchTower, Fishermans, Woodcutters, Tannery (`:988-989`). Dym i ogień: prostsza alfa (`simpleAlpha`) |
| **Zwierzęta w domach** | Swine, Stables (5 zwierząt x 3 wieki), Market (3 zwierzęta, tylko wiek 1) | `:1001-1032` |
| **GUI, kafle terenu, mapy, ekran menu** | nie | `KM_RXXPacker.pas:203-204` (GUI bez sprite'ów interpolowanych) |

**Co dzieje się bez klatek pośrednich** [O]: pokazywany jest sprite kroku z `unit.dat` / `houses.dat` / `mapelem.dat` przez fallback (Q3). Efekt: animacja identyczna jak w oryginale, a zmiana klatki na granicy ticków. Dotyczy: animacji z `Count <= 1`, akcji nieobsłużonych przez generator, brakującego `.rxa`, wyłączonego `AlphaShadows`.

## Q5. Propozycja dla nas (krótko)

**Cel [O]:** opcja "wygładzone animacje" ma pokazywać w obrębie ticku 8 równomiernych podklatek (floor(8 * alpha)) zamiast skokowej zmiany klatki, tak jak w Remake'u. Domyślnie wyłączona w Remake; ADR-0003 pkt 6 dziś pomija `.rxa`, więc decyzja o dodaniu jest zmianą ADR (sprawa dla architekta, nie robię jej tutaj). Ta grafika jest oryginalna dla Remake'a, nie nowa treść poza zasobami z instalacji, ale to dodatek Remake'a, nie gry bazowej: odstępstwo widoczne dla gracza = D3.

**Importer [I]:**
1. Wczytać `data\defines\interp.dat` (6 sekcji, znaczniki, `i32[30][8]`), wymiary z zakresów enumów w naszych danych (jednostki, akcje, towary, myśli, obiekty, domy i akcje domów, zwierzęta domów), potwierdzone rozmiarem pliku (dokumentacja podaje ok. 4,6 MB, `data-formats.md:27`).
2. Wczytać `Units.rxa`, `Houses.rxa`, `Trees.rxa` (zlib; Count + Flag + Size/Pivot/SizeNoShadow/HasMask, potem atlasy Base i Mask; układ w `data-formats.md`). Rozpakować atlasy do osobnych sprite'ów (po `SpriteID`, `Origin`, `Size`), wyodrębnić tylko id spoza `.rxx` (id > Count `.rxx`) i nazwać je np. `units/.../NN.iK.png` (K = 1..7; K = 0 to klatka bazowa, więc osobnego pliku nie trzeba).
3. Zapisać w danych gry przetłumaczoną tabelę: `(typ, indeksy) -> nazwa sprite'a lub brak`, bez Remake'owych id. Sprite'y pośrednie idą tym samym pipeline'em co reszta grafiki (atlas, maska koloru drużyny w osobnym kanale/atlasie, pivot, `SizeNoShadow` dla jednostek).
4. Uwaga na format pikseli: maski w RXA to `0x00FFFFFF | mask << 24`; baza RGBA8 z miękkim cieniem w alfa (jak `_a.rxx`) [I].
5. Wielkość: dziesiątki tysięcy dodatkowych sprite'ów (według `original-assets.md:46`: 63198 + 10173 + 2869); atlasy potrzebują planu pamięci (wydajność: ładować leniwie lub tylko przy włączonej opcji).

**Render [O/I]:**
- Wejście: `alpha = elapsed / tickInterval` z pętli renderującej (ułamek ticku, nie część stanu symulacji, więc zgodne z regułą determinizmu), `subStep = min(7, floor(8 * alpha))`.
- Wybór sprite'a: `table[typ][step = animStep mod Count][subStep]`, z fallbackiem per podklatka do klatki podstawowej, gdy brak sprite'a pośredniego.
- Jednostki: aby zachować spójność z Remake'iem, `animStep` brany jak w `GetLerp` (stan opóźniony o tick, reguły `AnimFraction`: tylko gdy się porusza albo ta sama akcja/kierunek i krok `+1`, inaczej 0; rozruch: krok `-1`). Nasz snapshot pozycji już interpoluje między tickami, więc wystarczy dołożyć pary (stan poprzedni, bieżący) dla akcji, kierunku i kroku (unverified, czy mamy to w snapshocie).
- Drzewa, domy, zwierzęta domowe: bez opóźnienia, `animStep` z licznika globalnego i bieżący `alpha`; domy z regułą `aAnimStep = prev + 1`.
- Ruch pocisków i myśli analogicznie (flight percent -> klatka + ułamek).

**Propozycja wdrożenia** (status: propozycja w backlogu (`docs/backlog.md`), bez decyzji):
- Wymaga zmiany [ADR-0003](../../decisions/0003-asset-pipeline.md) pkt 6, który dziś pomija `.rxa` (otwarte pytanie 6).
- Render: klatka poprzedniego ticku i podklatka `floor(8·alpha)`, fallback na klatkę oryginału.
- Kolejność: wycinek po W6 (ruch); najpierw zamknąć otwarte pytania 1 i 2 (granice id, układ `interp.dat`).

## Otwarte pytania

1. Dokładne ID graniczne `.rxx`/`.rxa` w r16397 (czy interpolowane zaczynają się od 9300/260/2100, czy od 10000): wymaga odczytu liczników, binaria poza moimi możliwościami.
2. Dokładny rozmiar `interp.dat` i liczby elementów enumów (36 jednostek? 29 domów? liczba `TKMHouseActionType`): potwierdzi czytnik C++ (suma wymiarów musi zgadzać się z rozmiarem pliku).
3. Czy `Units.rxa` zawiera 1:1 wszystkie sprite'y bazowe (jak `Units_a.rxx`); logika `SaveToRXAFile` (`KM_ResSpritesEdit.pas:730,739`) na to wskazuje, ale nie sprawdzono bajtów (unverified).
4. Padding atlasu (`MakeGFX_BinPacking(tfRGBA8, 1, ...)`, `KM_ResSpritesEdit.pas:730`): 1 px, czy zapisany Origin wskazuje na sprite wewnątrz paddingu (unverified).
5. Czy nasz snapshot jednostek zachowuje akcję, kierunek i `animStep` poprzedniego ticku (potrzebne do reguł `GetLerp`).
6. Decyzja produktowa/ADR: czy dodajemy tę opcję (zmiana pkt. 6 w ADR-0003) i czy domyślnie włączona (Remake: wyłączona).
