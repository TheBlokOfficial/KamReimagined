# Rysowanie gotowego domu na mapie (KaM Remake)

Zakres: dom ukończony, bez UI, budowy, śniegu, ognia. Format `houses.dat`, `AnimLoop`, korpus, dym, flagi: `sprites-houses.md` §1, §3, §4.1-4.5. Stopa, sort, `_a.rxx`, kolejność listy: `map-objects-render.md` §3, §4 (nie powtarzam).
Skróty: `Ref` = `D:\Projekty\kam_remake_ref\src\`; `RP` = `Ref\render\KM_RenderPool.pas`; `H` = `Ref\houses\KM_Houses.pas`. **[O]** Observable, **[I]** Internal. Jednostki: piksele sprite'a `/40` = kafle (`CELL_SIZE_PX = 40`), wysokość terenu `/33.333` (`CELL_HEIGHT_DIV`), czyli 1.2 px na jednostkę bajtu.

## 1. Kotwica i pozycja korpusu [O]

`Loc` = `H.fPosition` = pozycja domu z mapy/skryptu. To dolny prawy kafel obrysu 4x4: pętle odsłaniania używają `Position.X + K - 4`, `Position.Y + I - 4` dla `K,I = 1..4` (`H:691-694`). Wejście (`Entrance`) to osobny punkt: `Position.X + EntranceOffsetX`, `Position.Y` (`H:405-406`). Render używa **Position, nie Entrance** (`H:2418-2423` przekazuje `fPosition`).

Wzory (`RP:767-776`, `RP:760-824`), `Pivot`/`Size` ze sprite'a `Houses.rxx`, `id = StonePic + 1`:

| Wartość | Wzór | Linia |
|---|---|---|
| Lewy górny róg X | `Loc.X - 1 + Pivot[id].X / 40` | `RP:769` |
| Dolna krawędź Y | `Loc.Y - 1 + (Pivot[id].Y + Size[id].Y) / 40 - Hgt` | `RP:774-775` |
| `Hgt` | `LandExt[Loc.Y + 1, Loc.X].RenderHeight / 33.333` | `RP:775` |
| Animacja domu | jak wyżej, ale `Pivot.X + A.MoveX`, `Pivot.Y + A.MoveY` | `RP:865-867` |
| Quad | lewy dolny róg `(RoundToTilePixel(x), RoundToTilePixel(y))`, szerokość `pxWidth/40`, w górę o `pxHeight/40`; `RoundToTilePixel(v) = Round(v*40)/40` (Delphi `Round` = zaokrąglanie bankowe) | `RP:1207-1222`, `Ref\utils\KM_Utils.pas:40-43` |

- **Wysokość [O]:** indeks `LandExt[Y+1, X]` (1-based) to wierzchołek rysowany w `(X-1, Y - h)`, czyli **lewy dolny wierzchołek kafla Position** (potwierdza `Ref\render\KM_RenderAux.pas:114-117`: lewy dolny róg kafla `(pX,pY)` = `LandExt[pY+1,pX]`). Kotwica obrazu jest więc w `(Loc.X-1, Loc.Y-1)` (lewy górny róg kafla), a wysokość z wierzchołka o jeden wiersz niżej. To jest jedna próbka, bez interpolacji bilinearnej (inaczej niż obiekty mapy: `map-objects-render.md` §1).
- **Per sprite czy raz na dom [I]:** każdy sprite (korpus, towary, animacje) wylicza wysokość osobno, ale zawsze z tej samej komórki `LandExt[Loc.Y+1, Loc.X]`, więc efekt: jedna wartość na dom, wszystkie warstwy są przesunięte identycznie [O]. Wysokość wchodzi tylko do pozycji rysowania, **nie** do klucza sortowania.
- `RenderHeight` = `Height` (chyba że warstwa `mlFlatTerrain`: `HEIGHT_DEFAULT`) (`Ref\terrain\KM_TerrainTypes.pas:311-317`, za `map-objects-render.md` §1).
- Przycinanie [I]: dom jest rysowany, gdy `Position` leży w prostokącie widoku powiększonym o 3 kafle (`BIG_HOUSE_MARGIN`), pomijane `IsDestroyed` (`Ref\houses\KM_HouseCollection.pas:458-471`).

## 2. Klucz sortowania [O/I]

- Klucz (`Feet.Y`) dla korpusu: `Loc.Y + max(Pivot[picWood].Y + Size[picWood].Y, Pivot[picStone].Y + Size[picStone].Y) / 40 - 1.5` (`RP:788-792`). Wartość stała dla domu: **bez wysokości terenu**, niezależna od animacji. `Feet.X` (`gX`) liczone, ale sort go nie używa (`RP:2008-2011`, `:2031`).
- Porównanie: obiekty mapy i jednostki używają `Feet.Y = pozycja + (Pivot.Y + Size.Y)/40` (spód sprite'a), zob. `map-objects-render.md` §3. Dom ma korektę `-1.5` kafla względem spodu własnego sprite'a, bo `Loc.Y` to dolny wiersz obrysu, a kotwica sprite'a jest o 1 wyżej (`-1` w `CornerY`). Efekt [O]: jednostka lub drzewo stojące o ok. 0.5 kafla poniżej spodu sprite'a domu jest rysowane przed domem (za nim w kolejności), wyżej: pod nim. Dokładne progi wymagają wartości `Pivot` (patrz §7).
- **Wszystkie warstwy domu dzielą jeden klucz** [I]: tylko korpus jest `NewInst=True` (`AddSpriteG`, `RP:2090-2105`); towary i animacje są dziećmi (`AddSprite`, `NewInst=False`), kopiują `Feet` poprzedniego wpisu (`RP:2138`) i są rysowane bezpośrednio po korpusie przed następnym rodzicem (`RP:2213-2220`). Sort stabilny, remis `<=` zachowuje kolejność dodania (`RP:2031`).
- Kolejność dodania warstw [O] (`H:2413-2424`): (1) korpus StonePic, (2) towary wejściowe slot 1..4, (3) towary wyjściowe (lub dla warsztatów pula 20), (4) animacje w kolejności enum akcji: Work1..5, Smoke, Flagpole, Idle, Flag1..3, Fire1..8 (`RP:848-849`, enum `Ref\common\KM_Defaults.pas:764-768`). Późniejszy rysuje się na wcześniejszym. Wyjątki: Swine farm i Stables, Inn (`Ref\houses\KM_HouseSwineStable.pas:95-113`, `KM_HouseInn.pas:174`), rynek (`RP:952-973`): inne wywołania w tych klasach, poza zakresem.

## 3. Które animacje, licznik, tempo

### 3.1 Stan -> zestaw podakcji [O]

`CurrentAction.SubAction` to zbiór. Przejścia (`H:697-698`, `H:2447-2458`, `H:2461-2467`):

| Stan | Zestaw rysowany |
|---|---|
| Dom po aktywacji (`Activate`), **bez robotnika** (np. postawiony skryptem bez jednostki), `hstEmpty` | **Flagpole, Flag1, Flag2, Flag3** (`H:697-698`); brak Idle, brak Work, brak Smoke |
| Robotnik w środku, bezczynny (`hstIdle`) | Flagpole, Flag1-3 + **Idle**; usuwa Work1..5 i Smoke (`H:2451-2454`, enum Work1..5, Smoke kolejne) |
| Praca (`hstWork`) | Flagpole, Flag1-3 + **Work N** (jedna z Work1..5, `SubActionWork` czyści poprzednie) + **Smoke** (dodawany w górnej pętli górnika `Ref\units\tasks\KM_UnitTaskMining.pas:342-357`); Idle usunięty (`H:2455`) |
| Robotnik wyszedł / głodny (`hstEmpty`) | Idle usunięty (`H:2456`); Flagpole i Flagi zostają; ewentualny Work/Smoke zostaje do czasu `hstIdle` (wyjście robi `SetState(hstIdle)` potem `hstEmpty`: `Ref\units\KM_Units.pas:593-594`, czyli Work i Smoke znikają) |

Animacja o `Count = 0` jest pomijana (`RP:852`); dom bez danej animacji (np. Tannery Flag3, `sprites-houses.md` §4.5) po prostu jej nie rysuje. Dym dodają wyłącznie domy produkcyjne z `TaskMining`; część domów (szkoła, wieża) używa `SubActionWork` bez dymu (`KM_UnitTaskSelfTrain.pas:83-100`, `KM_UnitTaskThrowRock.pas:84-85`).

### 3.2 Licznik i tempo

| Animacja | Licznik | Klatka | Linia |
|---|---|---|---|
| Smoke, Flagpole, Flag1-3, Fire (`CONTINUOUS_ANIMS`) | **globalny** `gTerrain.AnimStep` (+1 na tick gry; 100 ms przy x1), bez fazy per dom: wszystkie domy zsynchronizowane | `Step[AnimStep mod Count + 1] + 1` | `RP:836-841,854-855`; `Ref\res\KM_ResInterpolation.pas:177-193` |
| Work1-5, Idle | licznik **domu** `WorkAnimStep` (+1 na tick, od 0) | `Step[Prev mod Count + 1] + 1` gdy `Step = Prev + 1` (normalnie), inaczej `Step[Step mod Count + 1] + 1` | `RP:857-862`; `H:2188-2190` |

- `WorkAnimStep` startuje od 0 (nowy obiekt) i rośnie tylko, gdy dom jest ukończony (`UpdateState` wychodzi przed `IncAnimStep` dla nieukończonych: `H:2343-2362,2391`). `SubActionWork` zeruje `WorkAnimStep` i `WorkAnimStepPrev` przy każdym przełączeniu Work N (`H:2465-2466`), więc każdy Work startuje od klatki 1. Idle nie jest zerowane przy wejściu w Idle: faza Idle = ticki od ostatniego zerowania [O, niezweryfikowane dla nowego domu, bo konstruktor pola nie sprawdzony].
- Opóźnienie o 1 tick [O]: normalny przypadek `aAnimStep = aAnimStepPrev + 1` wybiera klatkę z `Prev`, więc wyświetlana klatka to `Step[(WorkAnimStep - 1) mod Count + 1]` (dwa kolejne ticki pokazują klatkę 1 zaraz po zerowaniu). Dla zgodności na poziomie klatki trzeba to powtórzyć, w przeciwnym razie przesunięcie 1 tick (100 ms).
- Interpolacja (`InterpolatedAnimations`) domyślnie wyłączona; ignorować (`map-objects-render.md` §2).
- `FlagAnimStep` (`H:2188`) służy tylko odsłanianiu i dźwiękom, nie rysunkowi animacji domu (poza rynkiem/stajnią: `KM_HouseSwineStable.pas:106`).
- Flagi są w `Houses.rxx` jako animacje o własnych `Step` z `houses.dat` (ten sam `AnimLoop`); brak osobnego kodu falowania flag.

## 4. Kolor drużyny [O/I]

- Źródło koloru: `gHands[Owner].GameFlagColor` (`H:2423`). `TKMHand.GetGameFlagColor` zwraca `fFlagColor` lub zależnie od ustawienia `PlayersColorMode`: `pcmAllyEnemy` (swój / sojusznik / wróg kolorem z ustawień), `pcmTeams` (kolor drużyny) (`Ref\hands\KM_Hand.pas:1020-1036`). Domyślny tryb: patrz §7.
- **Które sprite'y:** kolor dostają tylko dzieci z `AddHouseWork` (przekazują `aFlagColor`, `RP:872`). Korpus, towary, śnieg, stosy budowy idą z `aTeam = $0` (`RP:815`, `:897`), a kolor `$0` ma alfa 0, więc maska nic nie rysuje (`RP:1229`). Maskę mają tylko sprite'y, w których piksel palety ma indeks 24..30, **tylko dla `id > 400`**, i tylko gdy paleta sprite'a to nie `pallin` (`Ref\res\KM_ResSpritesEdit.pas:149-152`). W praktyce: Flag1-3 (ids ok. 1159-1208) i ewentualne elementy animacji. Czy konkretny sprite ma maskę, wynika z danych (`Mask` w RXX, `HasMask`), nie z typu animacji [I].
- **Piksele [O]:** baza z paleto-indeksu 24..30 jest rysowana jako stały szary: `24..26 -> $FF101010` (ciemny), `27..30 -> $FFFFFFFF` (biały) (`KM_ResSpritesEdit.pas:156-159`, `Ref\res\KM_ResTypes.pas:290-291`). Maska (alfa) wg indeksu: `24,30 -> $60`, `25,29 -> $90`, `26,28 -> $C0`, `27 -> $FF` (`:161-166`). Czyli środek flagi (27) w pełni kolor drużyny, brzegi (24, 30) 38%.
- **Nakładanie [I, wynik O]:** dwa quady w tej samej pozycji (`RP:1210-1237`). (1) tekstura bazowa z białym wierzchołkiem, blend `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` (`Ref\render\KM_Render.pas:120-121`). (2) tekstura `Alt` = białe RGB z alfą = maska (`KM_ResSprites.pas:1407`), wierzchołek `glColor4ubv(team)`: wynik `dst = team.rgb * m + dst * (1 - m)`, `m = mask/255 * team.a/255`. To działa na tekstach rysowanych już w ramce; **CPU/shadera nie ma**, to stały potok OpenGL (fixed function). Po nałożeniu następuje zwykły FOW.
- Teksturę `Alt` mają tylko sprite'y z `HasMask` (`KM_ResSprites.pas:1541`). Sprite bez maski rysowany tylko raz.

## 5. Cienie [O/I]

- Domy używają tego samego mechanizmu co drzewa: `Houses_a.rxx` / `Houses.rxa`, ładowane przy `AlphaShadows = True` (domyślnie) (`KM_ResSprites.pas:1968-1980`; `map-objects-render.md` §4). Cień to półprzezroczyste piksele w quadzie sprite'a, nie osobny pass; kolejność = kolejność sprite'a.
- **Różnice względem drzew [O]:** (a) Dym (ids 889-892) i płomienie (1615-1638) są zmiękczane **w całości** (`ssWhole`: konwersja także koloru, nie tylko cienia), reszta domów jak drzewa `ssOnlyShadow` (`KM_ResSprites.pas:318-323`, `KM_RXXPacker.pas:151-156`). (b) Dla domów przed zapisem `_a` robione są: `AdjoinHouseMasks`, `GrowHouseMasks`, `RemoveSnowHouseShadows`, `RemoveMarketWaresShadows` (`KM_RXXPacker.pas:117-127`); maska budowy jest powiększona o 1 px, żeby rozmyty cień nie wyciekał. (c) Wersja `Houses_a.rxx` nadal ma tę samą numerację co `Houses.rxx` (`SoftenShadowsRange(1, Count)`: `:193`).
- Dla importera: dom bez `_a` ma czarny cień-szachownicę jak w oryginale (`map-objects-render.md` §4).

## 6. Światło terenu [O]

Dom **nie** dostaje oświetlenia terenu: sprite rysowany z białym wierzchołkiem (`RP:1213`), cieniowanie wzgórz dotyczy tylko kafli (`map-objects-render.md` §6). Jedyny wpływ terenu to przesunięcie pionowe z §1.

## 7. Luki / niezweryfikowane

- Wartości `Pivot`/`MoveX/Y` per dom wymagają pliku RXX (nie czytałem binariów); zakres progu sortowania (`-1.5`) trzeba sprawdzić na kilku domach.
- Domyślny `PlayersColorMode` i `PlayerColorSelf/Ally/Enemy`: nie sprawdzone (`gGameSettings`); u nas brak koloru drużyny, więc maska może iść w kolor stały.
- Czy `WorkAnimStep` jest 0 przy wczytaniu domu postawionego skryptem (inicjalizacja pola): niezweryfikowane (zwykła inicjalizacja Delphi = 0).
- Maski/kolor w korpusach `id > 400` (ryzyko z `sprites-houses.md` §4.1): korpus renderowany z `$0`, więc nie koloruje się nigdy, nawet jeśli ma `Mask`.

## 8. Pseudokod „rysuj gotowy dom”

```
drawHouse(house):  // house.pos = Position (dolny prawy kafel obrysu)
  hgt   = vertexHeight[pos.y + 1][pos.x] / 33.333            // lewy dolny wierzchołek kafla pos, bez interpolacji
  place = (pic, moveX, moveY) -> (pos.x - 1 + (pic.pivotX + moveX)/40,
                                  pos.y - 1 + (pic.pivotY + moveY + pic.h)/40 - hgt)   // zaokr. do 1/40
  body  = houses.stonePic + 1
  key   = pos.y + max(woodPic.pivotY + woodPic.h, body.pivotY + body.h)/40 - 1.5
  list.addParent(key, body, place(body,0,0), team = none)
  for slot in 1..4: if wareIn[slot] > 0:  list.addChild(supplyIn[slot][min(n,5)], place(.,0,0))   // armor smithy/workshop: sloty 1<->2
  for wares out:  list.addChild(supplyOut[...], place(.,0,0))     // warsztat: 5 miejsc na wyjście; inne: stos min(n,5)
  actions = {Flagpole, Flag1, Flag2, Flag3}                         // zawsze po aktywacji
  if state == Idle: actions += {Idle}
  if state == Work: actions += {WorkN, Smoke}
  for act in order(Work1..5, Smoke, Flagpole, Idle, Flag1..3, Fire1..8):
    if act in actions and anim[act].count > 0:
      if act in {Smoke, Flagpole, Flag1..3, Fire*}: f = globalTick mod count
      else:                                         f = max(house.workStep - 1, 0) mod count
      pic = anim[act].step[f] + 1
      list.addChild(pic, place(pic, anim[act].moveX, anim[act].moveY), team = ownerColor)   // maska: dst = c*m + dst*(1-m)
// render: stabilny sort rodziców po key rosnąco, dzieci zaraz po rodzicu; blend SRC_ALPHA, ONE_MINUS_SRC_ALPHA
```
