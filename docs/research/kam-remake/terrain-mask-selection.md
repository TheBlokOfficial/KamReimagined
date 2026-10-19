# Wybór wyglądu kafla z 4 rodzajów rogów (Combo vs warstwy masek)

Uzupełnia [terrain.md](terrain.md) §3 (nie powtarza streszczenia). Referencja: `D:\Projekty\kam_remake_ref`, skrót `P` = `src/terrain/KM_TerrainPainter.pas`, `T` = `src/res/KM_ResTilesetTypes.pas`, `TT` = `src/terrain/KM_TerrainTypes.pas`.
Tagi: **[Obs]** = obserwowalne (wygląd/reguła), **[Int]** = wewnętrzne Remake'a.

## 0. Najważniejsze ustalenia

1. **Dwie niezależne ścieżki, dwie różne kolejności rogów [Obs].** `RebuildTile` (Combo) czyta wierzchołki jako A=TL, B=TR, C=**BL**, D=**BR** (`P:697-700`). `GetMaskType` (warstwy) czyta rogi jako A=TL, B=TR, C=**BR**, D=**BL** (`P:912-917`, komentarz "A B / D C"). Indeks rogu warstwy: 0=TL, 1=TR, 2=BR, 3=BL (`P:877-880`).
2. **Combo służy do przejść "1 para rodzajów", warstwy do wszystkiego, co Combo nie pokrywa [Obs].** Wybór zależy od pędzla edytora (`fBrushMask`): maska = `mkNone` → tylko Combo; maska ≠ `mkNone` → przejścia (nodes<4) rysują wyłącznie warstwy (`P:767`, `P:1508-1509`).
3. **`MaskKind` to parametr pędzla (przycisk w edytorze), nie coś wyliczanego.** Pięć wartości Soft1/Soft2/Soft3/Straight/Gradient, domyślnie `mkNone` (`P:1460`, `T:40`, `KM_GUIMapEdTerrainBrushes.pas:29,129-141`).
4. **Bajt `Corners` ma 1 bit na róg (nie 2): bit0=TL, bit1=TR, bit2=BR, bit3=BL, `$F` = cały kafel** (`TT:236-239,227-230`). Poprawka do założenia z briefu.
5. **Losowość jest wyłącznie czasu edycji.** Wariant i obrót kafla jednolitego są losowane przy malowaniu i zapisywane w mapie; symulacja ich nie potrzebuje. Obrót jednolitego kafla jest losowy ZAWSZE (nawet bez opcji "random tiles"), wariant tylko z opcją (`P:466-470,656-670,755-759`).
6. **Kafle z `Combo` mają semantykę "rodzaj wyższy wg enuma" (`ter1`) i liczbę jego rogów** (nodes = 1, 2, 3), a nie "róg/połowa/trzy rogi" w abstrakcji; 5/6 to przekątne (§2).

## 1. Enumy i stałe

### 1.1 `TKMTerrainKind` (indeks = numer w enumie, `T:54-85`)

| 0 Custom | 1 Grass | 2 Moss | 3 PaleGrass | 4 CoastSand | 5 GrassSand1 | 6 GrassSand2 | 7 GrassSand3 | 8 Sand | 9 GrassDirt | 10 Dirt | 11 CobbleStone | 12 GrassyWater | 13 Swamp | 14 Ice |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 15 SnowOnGrass | 16 SnowOnDirt | 17 Snow | 18 DeepSnow | 19 Stone | 20 GoldMount | 21 IronMount | 22 Abyss | 23 Gravel | 24 Coal | 25 Gold | 26 Iron | 27 Water | 28 FastWater | 29 Lava |

### 1.2 `TER_KIND_ORDER` (`T:111-118`) = kolejność warstw; mniejsza wartość = niżej (warstwa bazowa pierwsza)

| Rodzaj | Wartość | | Rodzaj | Wartość |
|---|---|---|---|---|
| Water (27) | **-4** | | Custom..CobbleStone (0..11) | 0..11 (= indeks enuma) |
| FastWater (28) | **-3** | | Swamp (13) | 13 |
| Ice (14) | **-2** | | SnowOnGrass..Iron (15..26) | 15..26 (= indeks enuma) |
| GrassyWater (12) | **-1** | | Lava (29) | 29 |

Kolejność rosnąca: Water, FastWater, Ice, GrassyWater, Custom, Grass, Moss, ..., CobbleStone, Swamp, SnowOnGrass, ..., Iron, Lava. Wartości są unikalne, więc dwa różne rodzaje nie remisują.
**[Obs] Woda "zawsze w bazie" wynika z ujemnych wartości, ale komentarz w kodzie wymienia tylko wodę; Ice (-2) też zawsze jest pod resztą** (`T:113-117`). Zaskakujące, ale to zachowanie oryginału Remake'a.
`BASE_TERRAIN` (kafel pełny danego rodzaju, `T:120-121`): Custom 0, Grass 0, Moss 8, PaleGrass 17, CoastSand 32, GrassSand1 26, GrassSand2 27, GrassSand3 28, Sand 29, GrassDirt 34, Dirt 35, Cobble 215, GrassyWater 48, Swamp 40, Ice 44, SnowOnGrass 315, SnowOnDirt 47, Snow 46, DeepSnow 45, Stone 132, GoldMount 159, IronMount 164, Abyss 245, Gravel 20, Coal 155, Gold 147, Iron 151, Water 192, FastWater 209, Lava 7.

### 1.3 Maski (`T:15-40,126-127`)

| `TKMTileMaskType` | Układ rogów | Warstw (`TILE_MASKS_LAYERS_CNT`) | Kształt użytej maski (`TILE_MASKS_FOR_LAYERS`, `T:136-178`, kolumny Main / Extra) |
|---|---|---|---|
| tmtNone | AA/AA | 1 | brak |
| tmt2Straight | AA/BB | 2 | Main=maska "Straight2" |
| tmt2Diagonal | AA/BA (3+1, nakładka = 3 rogi) | 2 | Main=maska "Diagonal" |
| tmt2Corner | AB/BB (3+1, nakładka = 1 róg) | 2 | Main=maska "Corner" |
| tmt2Opposite | AB/BA | 2 | Main=maska "Opposite" |
| tmt3Straight | AA/CD (jedna para sąsiednich) | 3 | Main=maska "Corner", Extra=maska "Straight2" |
| tmt3Opposite | AB/DA (jedna para przeciwległych) | 3 | Main=maska "Corner", Extra=maska "Opposite" |
| tmt4Square | AB/DC (4 różne) | 4 | Main=maska "Corner", Extra=-1 (brak) |

`TILE_MASKS_FOR_LAYERS[Kind][Type][SubType]`: dla Soft1 wartości 4949/4950/4951/4952 (Straight/Diagonal/Corner/Opposite); Soft2 4959-4962; Soft3 4969-4972; Straight 4979-4982; Gradient 4989-4992; Extra 3Straight = maska Straight (np. 4949), 3Opposite = maska Opposite (4952) (`T:140-178`). Sprajty generuje inny moduł (poza zakresem). `mkGradient` jest jedynym użytym jako alfa, reszta jako maski pikselowe (`T:132-133`).
Nazwy masek w sensie geometrycznym: nakładka "Corner" pokrywa 1 róg, "Diagonal" 3 rogi, "Straight" 2 sąsiednie, "Opposite" 2 przeciwległe.

### 1.4 Equality pairs (`T:210-218`)
Tylko dwie (pary złota/żelaza z górą są wykomentowane): **Water=FastWater**, **SnowOnGrass=SnowOnDirt**. Użycie:
- `HasCollision` (`P:1265-1282`): kolizja = rodzaje różne i para nie jest na liście equality. Tylko tu decyduje czy w ogóle budować warstwy.
- `EqualTKinds` przy głosowaniu wierzchołka (`P:551-553`, `P:608`): wykrywa "wszystkie równe".
- **Samo `GetMaskType` i `RebuildTile` NIE znają equality**: porównują `=` na enumie (`P:921-1094`, `P:709-724`). Dla Water/FastWater na jednym kaflu powstaje więc normalne przejście.

## 2. Ścieżka Combo: `RebuildTile` (`P:679-775`) pseudokod

Wejście: rodzaje czterech wierzchołków **A=(X,Y) TL, B=(X+1,Y) TR, C=(X,Y+1) BL, D=(X+1,Y+1) BR** (`P:697-700`). Wskazane kolejne `if` NADPISUJĄ poprzednie (kolejność jest istotna, `P:704-724`).

```
rot=0; nodes=1; ter1=ter2=Custom
if A==B or C==D:  ter1=A; ter2=C; nodes=2; rot = (A<C) ? 2 : 0         # poziomo: A u góry, C na dole
if A==C or B==D:  ter1=A; ter2=B; nodes=2; rot = (A<B) ? 1 : 3         # pionowo: A z lewej, B z prawej
if A==D:          ter1=A; ter2=B; nodes=5; rot=1                        # przekątna "\"
if B==C:          ter1=A; ter2=B; nodes=6; rot=0                        # przekątna "/"
if A==B and C==D: ter1=A; ter2=C; nodes=2; rot = (A<C) ? 2 : 0
if A==C and B==D: ter1=A; ter2=B; nodes=2; rot = (A<B) ? 1 : 3
if B==C and C==D: ter1=C; ter2=A; nodes=3; rot = (C<A) ? 3 : 1          # sam TL inny
if A==C and C==D: ter1=A; ter2=B; nodes=3; rot = (A<B) ? 0 : 2          # sam TR inny
if A==B and B==D: ter1=A; ter2=C; nodes=3; rot = (A<C) ? 2 : 0          # sam BL inny
if A==B and B==C: ter1=A; ter2=D; nodes=3; rot = (A<D) ? 1 : 3          # sam BR inny
if A==B==C==D:    ter1=ter2=A;    nodes=4; rot=0
if ter1 < ter2:   swap(ter1,ter2)                                       # ter1 = wyższy wg enuma (tabela wypełniona do połowy)
                  if nodes in 1..3: nodes = 4 - nodes                   # nodes = liczba rogów WYŻSZEGO rodzaju
                  if nodes in 5..6: rot = 1                             # także dla "/" (nadpisuje rot=0), P:732-735
if nodes < 4:
    if Combo[ter1,ter2,nodes] < 0: rot = (rot+2) % 4                    # ujemne = obrót 180
    if ter1 == Lava:               rot = (rot+1) % 4                    # lawa +90
T = nodes<4 ? |GetCombo(ter1,ter2,nodes)| : nodes==4 ? |GetCombo(ter1,ter2,1)| : |GetCombo(ter1,ter2,3)|   # przekątne -> indeks 3
if ter1 == ter2:  T = PickRandomTile(ter1); rot = KaMRandom(4)          # kafle jednolite, losowy obrót ZAWSZE
found = (GetCombo != 0) lub para (Grass,Grass) lub któryś Custom          # P:296-306
write only if found and (nodes==4 or brushMask==mkNone):
    BaseLayer.Terrain=T; BaseLayer.Corners=$F; LayersCnt=0; BaseLayer.Rotation = rot % 4
```

Znaczenie wyniku:
- **[Obs] Indeks `nodes` w tabeli (1/2/3) = liczba rogów wyższego rodzaju (`ter1`)** na tym kaflu: 1 = jeden róg wyższego, 2 = połowa, 3 = trzy rogi wyższego. Wynika z `nodes := 4 - nodes` po zamianie (`P:733`) i z tego, że `nodes=3` przed zamianą oznacza trzy rogi `ter1` (`P:719-722`). Komentarz nad tabelą (`P:136-139`, "3 - one corner") jest wprowadzający w błąd; ustalenie z kodu algorytmu, orientacji bitmapy samych kafli nie weryfikowałem (unverified).
- **[Obs] Znaczenie `rot` (0..3, w prawo = zgodnie z zegarem):** połowa: rot0 = wyższy u góry, rot1 = po prawej, rot2 = na dole, rot3 = po lewej. Jeden róg wyższego: rot0 = TR, rot1 = BR, rot2 = BL, rot3 = TL. Trzy rogi wyższego: rot0 = brak BL, rot1 = brak TL, rot2 = brak TR, rot3 = brak BR (wyprowadzone z `P:719-722`; unverified wizualnie).
- **[Obs] Przekątne (nodes 5/6):** zachowany jest tylko `A` i `B`; róg `C` (dla "\") i `D` (dla "/") są ignorowane, a przejście rysowane kaflem "3 rogi" z `rot=1` po zamianie albo `rot=1` ("\") / `0` ("/") bez zamiany. Przy przekątnej obrót ujemny i Lawa NIE są stosowane (`P:739-747` tylko `nodes<4`).
- **[Obs] Układy bez równych par** (4 różne rodzaje; przy A≠B, C≠D, A≠C, B≠D, A≠D, B≠C): zostaje `ter1=ter2=Custom`, `nodes=1` → ścieżka "jednolity" → T=0, losowy obrót; efektywnie nie rysuje nic sensownego (`P:706,755-759`, `GetRandomTile` zwraca |Combo[Custom,Custom,1]|=0). Nietypowe, tu raczej nieosiągalne w grze.
- Gdy dwie z czterech par są równe w sposób niejednoznaczny (np. A==B, C≠D): wybiera układ "połowa" i gubi D (`P:709`). To główne źródło "gubienia" czwartego rogu w Combo.
- **[Int]** Gdy `Combo` zwraca 0 (brak wpisu, `found=false`): kafel zostaje bez zmian, chyba że maska ≠ `mkNone` (wtedy i tak nie jest ruszany przez Combo; przejście dorysuje `MagicBrush`) (`P:767`).
- Cache `LandTerKind.Tiles` (`P:762-766`, `Tiles := ter1*ter2*(4-nodes)`) zapobiega ponownemu losowaniu kafla tego samego układu. **[Int]**.

### 2.1 Wybór wariantu kafla jednolitego (`GetRandomTile`, `P:656-670`; `PickRandomTile` `P:460-469`)

```
T = |Combo[k,k,1]|                      # kafel główny (= BASE_TERRAIN[k], zob. §1.2)
if skipRandom (opcja "random tiles" wyłączona) or RandomTiling[k,0]==0: return T
if k in [Stone..IronMount (19..21)] or k in [Coal..Iron (24..26)]:
        T = RandomTiling[k][ KaMRandom(N) + 1 ]       # zawsze losowy, równomiernie po liście (powtórzenia = wagi)
else if KaMRandom(6) == 1:                            # 1/6
        T = RandomTiling[k][ KaMRandom(N) + 1 ]
```
`N = RandomTiling[k,0]`. Prawdopodobieństwo wariantu z listy dla "zwykłych" rodzajów: 1/6 × (powtórzenia/N); kafel główny w 5/6 + brak w liście. Obrót zawsze `KaMRandom(4)` po wyborze kafla (`P:757-758`, w `BrushTerrainTile` analogicznie `P:429-430`).
**RNG [Int]:** `KaMRandom(aMax)` = `Trunc(KaMRandom()*aMax)` na własnym generatorze gry (`KM_CommonUtils.pas:1486-1491`); w edytorze dzielony z grą. Dla nowego silnika wystarczy dowolny deterministyczny RNG, bo wynik trafia do mapy (kafle zapisane), nie do symulacji.

`RandomTiling` (`P:177-207`), format: `[liczba N, wariant1..N]`, wagi przez powtórzenia. Rodzaje pominięte = N=0 (bez wariantów): Custom, GrassSand1-3, GrassDirt, Cobble, GrassyWater, Ice, SnowOnGrass, SnowOnDirt, Snow, DeepSnow, Abyss, Gravel, FastWater, Lava.

| Rodzaj | N | Lista (waga = liczba powtórzeń) | Tryb |
|---|---|---|---|
| Grass | 15 | 1,1,1,2,2,2,3,3,3,5,5,5,11,13,14 (tile 1,2,3,5 po 3/15; 11,13,14 po 1/15) | 1/6 |
| Moss | 1 | 9 | 1/6 |
| PaleGrass | 1 | 16 | 1/6 |
| CoastSand | 2 | 31,33 | 1/6 |
| Sand | 1 | 30 | 1/6 |
| Dirt | 2 | 36,37 | 1/6 |
| Swamp | 3 | 41,42,43 | 1/6 |
| Water | 2 | 193,193 (efektywnie jedno) | 1/6 |
| Stone | 8 | 129,130,131,132,134,135,136,137 | zawsze (równomiernie) |
| GoldMount | 5 | 156,157,158,159,201 (komentarz `{?}` w kodzie) | zawsze |
| IronMount | 5 | 160,161,162,163,164 | zawsze |
| Coal | 11 | 152,153,154,154,154,155,155,155,155,263,263 | zawsze |
| Gold | 12 | 144,145,146,146,146,147,147,147,147,307,307,307 | zawsze |
| Iron | 13 | 148,149,150,150,151,151,151,151,259,259,260,260,260 | zawsze |

Uwaga: warianty Grass 0 (kafel główny) NIE ma na liście; główny pojawia się przy braku wylosowania 1/6. Wiersz Gravel w `RandomTiling` (`P:201`) jest zerowy, mimo że `RandomObjects` ma tam dane.

## 3. Ścieżka warstw: `MagicBrush` + `GetMaskType` (`P:1162-1377`, `P:905-1143`)

### 3.1 Kiedy warstwy a kiedy Combo [Obs]

| Warunek | Zachowanie |
|---|---|
| Pędzel bez maski (`fBrushMask = mkNone`) | `DoApplyBrush`: ustaw rodzaje wierzchołków → `RebuildMap` (Combo). `MagicBrush` nie jest wołany (`P:1488-1509`). Brak wpisu Combo = kafel bez zmian. |
| Pędzel z maską (`fBrushMask ≠ mkNone`) | Po `RebuildMap` wołany `UseMagicBrush` na tym samym obszarze (+1 kafel wokół) (`P:1508-1509`). W `RebuildTile` Combo zapisuje się TYLKO dla kafli jednolitych (`nodes=4`) (`P:767`); przejścia robią warstwy. |
| "Magic brush" (osobny przycisk) | `ApplyBrush`: `fReplaceLayers=True`, `MagicBrush` bezpośrednio, bez Combo (`P:1476-1482`). Zmienia też rodzaj maski w istniejących warstwach (`P:1359-1374`). |
| `fReplaceLayers` i maska `mkNone` | Czyści warstwy (`LayersCnt=0`, `BaseLayer.SetAllCorners`) (`P:1362-1365`). |
| `mkNone` i `not fReplaceLayers` | `MagicBrush` kończy się natychmiast (`P:1350`). |

Warunki pomijania kafla w `MagicBrush` (`P:1295-1309,1348`): kafel `IsCustom` (chyba że "override custom"); któryś z 4 rogów (po wierzchołkach `LandTerKind`) jest `tkCustom` (chyba że override); któryś róg "wokół" to `tkCustom`. Warstwy budowane są dopiero gdy istnieje kolizja: choć w jednym rogu `own ≠ around` wg `HasCollision` (`P:1311-1319`).

### 3.2 Skąd 4 rodzaje rogów (wejście `GetMaskType`) [Int, ale wynik Obs]
Wejściem jest `aroundTerKinds[0..3]` (`P:1305`), NIE rodzaje kafla:
- Dla rogu c kafel bierze 3 sąsiednie kafle dotykające tego wierzchołka (w obrębie mapy), z każdego jego róg dotykający wierzchołka (`P:1173-1221`).
- Głosowanie: jeśli dwa z trzech równe → ten rodzaj; jeśli wszystkie różne → rodzaj z kafla przekątnego; jeśli nic → "nie znaleziono" (`P:1229-1242`). Brakujący róg dostaje rodzaj rogu następnego (`(i+1) mod 4`) (`P:1259-1262`).
- Uwaga **[Int]**: na krawędzi mapy tablica `TerKinds[0..2]` bywa nie w pełni zainicjowana, a porównania sięgają `[1],[2]` (`P:1181,1229-1234`). Zachowanie na brzegu nieokreślone (unverified); w nowym silniku przy dual-grid problem nie występuje.
- Rodzaj rogu kafla (pojedynczy kafel z istniejącej treści): `BaseLayer.Corner[i]` → `Tileset[Terrain].TerKinds[(i+4-Rotation) mod 4]`, inaczej z warstwy, której bit rogu jest ustawiony (`P:891-900`).

### 3.3 `GetMaskType(A=c[0],B=c[1],C=c[2],D=c[3])` — pseudokod (`P:905-1143`)
Rogi: A=TL, B=TR, C=BR, D=BL (`P:912-917`). `o(x)` = `TER_KIND_ORDER[x]`. Wynik: lista warstw `L[0..]` (L[0]=baza) oraz `MaskType`. Pola warstwy: `TerKind`, `Rotation` (0..3), `Corners` (zbiór), `SubType` (Main, w 3-kierunkowych Extra dla pary); zainicjowane zerami/Main (`P:1322-1325`).
Reguła rotacji nakładki: **1 róg k → rotation k**; **3 rogi z brakującym rogiem m → rotation (m+2) mod 4**; **2 sąsiednie rogi {r, r+1} → rotation r (3 dla {3,0})**; **2 przeciwległe {r, r+2} → rotation r**. Baza ma rotację 0 (`P:1329`).

| # | Warunek (kolejność sprawdzania) | Jeśli | Warstwa 0 (baza) | Warstwa 1 (nakładka) | MaskType |
|---|---|---|---|---|---|
| 0 | A=B=C=D (`P:921`) | | A, rogi {0,1,2,3} | brak | tmtNone |
| 1 | A=B=C, D inny (`P:932`) | o(B)<o(D) | B {0,1,2} | D rot 3 {3} | tmt2Corner |
| | | inaczej | D {3} | B rot 1 {0,1,2} | tmt2Diagonal |
| 2 | A=B=D, C inny (`P:956`) | o(A)<o(C) | A {0,1,3} | C rot 2 {2} | tmt2Corner |
| | | inaczej | C {2} | A rot 0 {0,1,3} | tmt2Diagonal |
| 3 | B=C=D, A inny (`P:980`) | o(A)<o(C) | A {0} | C rot 2 {1,2,3} | tmt2Diagonal |
| | | inaczej | C {1,2,3} | A rot 0 {0} | tmt2Corner |
| 4 | A=C=D, B inny (`P:1004`) | o(D)<o(B) | D {0,2,3} | B rot 1 {1} | tmt2Corner |
| | | inaczej | B {1} | D rot 3 {0,2,3} | tmt2Diagonal |
| 5 | A=B i C=D (`P:1028`) | o(A)<o(C) | A {0,1} | C rot 2 {2,3} | tmt2Straight |
| | | inaczej | C {2,3} | A rot 0 {0,1} | tmt2Straight |
| 6 | A=D i B=C (`P:1051`) | o(A)<o(B) | A {0,3} | B rot 1 {1,2} | tmt2Straight |
| | | inaczej | B {1,2} | A rot 3 {0,3} | tmt2Straight |
| 7 | A=C i B=D (`P:1075`) | o(A)<o(B) | A {0,2} | B rot 1 {1,3} | tmt2Opposite |
| | | inaczej | B {1,3} | A rot 0 {0,2} | tmt2Opposite |

(Reguła rotacji powyżej jest zgodna ze wszystkimi wierszami; wyprowadzona z tabeli, nie występuje jako wzór w kodzie.)

**Pozostałe układy (3 lub 4 różne rodzaje), `P:1096-1142`:**
1. `cornerI = [0,1,2,3]`; sortowanie rosnące po `o(c[cornerI[i]])` przez wymianę: `for I in 0..3: for J in I..3: if o(c[ci[I]]) > o(c[ci[J]]) swap(ci[I],ci[J])` — niestabilne, kolejność remisów (równe rodzaje) zależy od tej pętli, ale wpływa tylko na to, który z dwóch równych rogów jest "pierwszy" i jest uwzględniona w regule rotacji poniżej, więc wynik nie zależy od niej.
2. Dla `I = 0..3`: jeśli `I=0` lub rodzaj ≠ poprzedniego w kolejności → nowa warstwa `L[J++]` z `TerKind`, `Rotation = ci[I]`, `Corners = {ci[I]}`, Main. Inaczej (para równych rodzajów): na `L[J-1]`:
   - `Rotation = 3`, jeśli rogi {0,3}; w przeciwnym razie `min(ci[I], ci[I-1])`;
   - `SubType = Extra`; `Corners += ci[I]`;
   - `MaskType = tmt3Opposite`, jeśli `|ci[I]-ci[I-1]| = 2` (rogi {0,2} lub {1,3}), inaczej `tmt3Straight`.
3. `J=3` → zwróć (3Straight/3Opposite ustawione w pętli); `J=4` → `tmt4Square`; inaczej wyjątek.
Rotacje pary: {0,1}→0, {1,2}→1, {2,3}→2, {0,3}→3 (zgodne z regułą "sąsiednie {r,r+1}→r"), {0,2}→0, {1,3}→1.
Warstwy w liście są już uporządkowane rosnąco po `o()`. W 3-/4-kierunkowych baza bierze jedną nakładkę o rotacji = indeks rogu (maska "Corner" na rogu k).

### 3.4 Budowa kafla z warstw (`P:1326-1340`) [Obs/Int]

```
BaseLayer.Terrain = BASE_TERRAIN[L[0].TerKind]; BaseLayer.Rotation = 0
BaseLayer.Corners = L[0].Corners
LayersCnt = TILE_MASKS_LAYERS_CNT[MaskType] - 1             # 0..3
for i in 1..LayersCnt:
    Layer[i-1].Terrain  = GenTerrainTransitions[ L[i].TerKind, MaskKind, MaskType, L[i].SubType ]   # wygenerowany sprajt (poza zakresem)
    Layer[i-1].Rotation = L[i].Rotation
    Layer[i-1].Corners  = L[i].Corners                       # bity 0..3, jeden bit na róg
if tile HasLayers: BlendingLvl = fBlendingLvl                # P:1356-1357
```
- **MaskKind** = parametr pędzla (`fBrushMask`), jedna wartość na całą operację; domyślnie `mkNone` (`P:1460`). Brak automatycznego wyboru.
- **BlendingLvl**: 0..15 (`TERRAIN_MAX_BLENDING_LEVEL=15`), domyślnie `(15+1) div 2 = 8` (`KM_Defaults.pas:363-364`); suwak pędzla, zapisywany tylko dla kafli z warstwami; używany przez render (poza zakresem).
- Warstwa 0 (`BaseLayer`) może mieć rogi {0..3} tylko w tmtNone. Maksymalnie 1 baza + 3 warstwy = 4 rodzaje na kaflu (`TKMTerrainTileBasic.Layer: array[0..2]`, `TT:77-79`).

### 3.5 Woda i kolejność
Woda nie ma specjalnej gałęzi w `GetMaskType`: "zawsze baza" wynika wyłącznie z `TER_KIND_ORDER` (Water -4, FastWater -3, Ice -2, GrassyWater -1), czyli te rodzaje zawsze są `L[0]` jeśli występują (`T:111-118`). Para Water+FastWater nie liczy się jako kolizja przy decyzji "czy budować warstwy" (§1.4), ale już na kaflu mieszanym tak.

## 4. Tabela Combo w formie sparse (do pliku danych)

Źródło: `P:140-171` (wiersz = rodzaj wyższy `ter1`, indeks wiersza = numer enuma; linia wiersza = `142 + numer`, np. Moss `P:144`, Water `P:169`, FastWater `P:170`, Lava `P:171`). Kolumna = `ter2` (niższy). Wartość `[n1,n2,n3]`: kafel dla `nodes` = 1, 2, 3 (liczba rogów rodzaju WIĘKSZEGO, §2). **Znak minus = obrót 180° (`rot += 2`).** Lawa dodatkowo `rot += 1`, nie zależnie od znaku (`P:739-747`). Wartość 0 = brak kafla (`found=false`) (`P:296-306`). Wszystkie pozostałe komórki tabeli = `[0,0,0]` (wiersze Custom i Grass całkowicie zerowe). Przepisane ręcznie z odczytu, do weryfikacji mechanicznej (diff z `Combo` w `P`).

Przekątne (`nodes` 5/6) używają `n3`. Komórki "diagonalne" `ter1=ter2` (kafel jednolity) mają `[b,b,b]` i używane jest tylko `n1`.

| ter1 (wiersz) | ter2 → `[n1,n2,n3]` |
|---|---|
| Moss (2) | Grass [-19,-18,9]; Moss [8,8,8] |
| PaleGrass (3) | Grass [66,67,68]; PaleGrass [17,17,17] |
| CoastSand (4) | Grass [69,70,71]; CoastSand [32,32,32] |
| GrassSand1 (5) | Grass [72,73,74]; GrassSand1 [26,26,26] |
| GrassSand2 (6) | CoastSand [102,103,104]; GrassSand1 [75,76,77]; GrassSand2 [27,27,27] |
| GrassSand3 (7) | Grass [93,94,95]; CoastSand [319,320,321]; GrassSand2 [78,79,80]; GrassSand3 [28,28,28] |
| Sand (8) | CoastSand [99,100,101]; GrassSand2 [81,82,83]; GrassSand3 [81,82,83]; Sand [29,29,29] |
| GrassDirt (9) | Grass [84,85,86]; PaleGrass [-98,-97,-96]; GrassDirt [34,34,34] |
| Dirt (10) | Grass [56,57,58]; CoastSand [-113,-112,-111]; GrassDirt [87,88,89]; Dirt [35,35,35] |
| Cobblestone (11) | Dirt [38,39,215]; Cobblestone [215,215,215] |
| GrassyWater (12) | Grass [120,121,122]; GrassyWater [48,48,48] |
| Swamp (13) | Grass [90,91,92]; Swamp [40,40,40] |
| Ice (14) | Ice [44,44,44] |
| SnowOnGrass (15) | Grass [316,317,318]; Dirt [247,64,65]; SnowOnGrass [315,315,315] |
| SnowOnDirt (16) | Dirt [247,64,65]; SnowOnGrass [312,313,314]; SnowOnDirt [47,47,47] |
| Snow (17) | Ice [44,-4,-10]; SnowOnDirt [220,212,213]; Snow [46,46,46] |
| DeepSnow (18) | Snow [203,204,205]; DeepSnow [45,45,45] |
| StoneMount (19) | Grass [274,139,138]; CoastSand [273,269,268]; Sand [273,269,268]; Dirt [282,278,277]; SnowOnDirt [298,294,293]; Snow [290,286,285]; StoneMount [132,132,132] |
| GoldMount (20) | Grass [180,172,176]; CoastSand [181,173,177]; GrassSand2 [182,174,178]; GrassDirt [351,352,353]; Dirt [183,175,179]; SnowOnDirt [49,171,51]; Snow [261,262,306]; StoneMount [340,341,342]; GoldMount [159,159,159] |
| IronMount (21) | Grass [188,168,184]; CoastSand [189,169,185]; GrassSand2 [190,170,186]; GrassDirt [354,355,356]; Dirt [191,167,187]; SnowOnDirt [256,257,258]; Snow [52,166,54]; StoneMount [331,332,333]; GoldMount [322,323,324]; IronMount [164,164,164] |
| Abyss (22) | GoldMount [346,347,348]; IronMount [-53,-50,-165]; Abyss [245,0,0] |
| Gravel (23) | CoastSand [-113,-112,-111]; Dirt [21,21,20]; Cobblestone [-38,-39,-38]; SnowOnDirt [-65,-64,-247]; GoldMount [-179,-175,-183]; IronMount [-187,-167,-191]; Gravel [20,20,20] |
| Coal (24) | Grass [56,57,58]; CoastSand [-113,-112,-111]; GrassDirt [87,88,89]; Dirt [152,153,154]; SnowOnDirt [-65,-64,-247]; GoldMount [-179,-175,-183]; IronMount [-187,-167,-191]; Coal [155,0,0] |
| Gold (25) | jak GoldMount (20) dla Grass, CoastSand, GrassSand2, GrassDirt, Dirt, SnowOnDirt, Snow; plus StoneMount [343,344,345]; GoldMount [144,145,146]; Abyss [-348,-347,-346]; Gravel [183,175,179]; Coal [183,175,179]; Gold [147,0,0] |
| Iron (26) | jak IronMount (21) dla Grass, CoastSand, GrassSand2, GrassDirt, Dirt, SnowOnDirt, Snow; plus StoneMount [334,335,336]; IronMount [328,329,330]; Abyss [165,50,53]; Gravel [191,167,187]; Coal [191,167,187]; Gold [325,326,327]; Iron [151,0,0] |
| Water (27) | Grass [123,-125,127]; CoastSand [116,-117,118]; GrassSand2 [-243,-242,-241]; Dirt [-107,-106,-105]; Cobblestone [-107,-106,-105]; GrassyWater [114,115,119]; Ice [-22,-12,-23]; StoneMount [-143,-200,-236]; GoldMount [-237,-200,-236]; IronMount [-239,-200,-236]; Abyss [245,0,0]; Coal [-107,-106,-105]; Gold [-237,-200,-236]; Iron [-239,-200,-236]; Water [192,0,0] |
| FastWater (28) | wszystko jak Water, z wyjątkiem: Water [192,192,209]; FastWater [209,0,0] |
| Lava (29) | GoldMount [-15,7,7]; IronMount [-300,7,7]; Lava [7,7,7] |

Skróty "jak GoldMount/IronMount" odnoszą się dokładnie do wartości z wierszy GoldMount (`P:162`) i IronMount (`P:163`) w kolumnach Grass..Snow; wiersze Gold `P:167` i Iron `P:168` są identyczne w tych kolumnach (zweryfikowane przy odczycie; liczby w kolumnie powyżej).
Uwagi wartościowe:
- Dla Gold/Iron kolumna GoldMount/IronMount to `[144..146]`/`[328..330]` (nie `[159]`/`[164]`); wartość 0 w komórce (Iron×GoldMount, Gold×IronMount) = brak.
- **Wpisy częściowe** (`n2=n3=0`): Abyss×Abyss, Water×Abyss `[245,0,0]`, FastWater×FastWater `[209,0,0]`, Water×Water, Coal×Coal, Gold×Gold, Iron×Iron. Dla nodes≠1 → `found=false`. Water×Abyss: 1 róg wody daje zwykły kafel Abyss (245).
- Przy `Combo[ter1,ter2,nodes] < 0` korekta 180° jest doliczona przed `T = Abs(...)` (`P:742-743,750`).
- Rzeczywista liczba rodzajów z kaflami przejść > 0 w tabeli ≈ 90 komórek par (liczba z liczenia ręcznego, orientacyjnie).

## 5. Reguła decyzyjna dla nowej implementacji (dual-grid)

Sugerowany mechaniczny odpowiednik, gdyby miał wiernie odtwarzać wygląd Remake'a z 4 rodzajów rogów (kolejność rogów: Combo A,B,C,D = TL,TR,BL,BR; warstwy A,B,C,D = TL,TR,BR,BL):

1. Sprowadź rogi do układu z §2 (Combo). Jeśli układ ∈ {1 rodzaj, "połowa", "1 róg", "3 rogi", przekątne}, oraz `Combo[ter1,ter2,nodes]` ≠ 0 → kafel + `rot` z §2 (z 180° dla minusa, +90° dla lawy).
2. Jeśli Combo nie pokrywa pary albo układ ma 3-4 różne rodzaje → warstwy z §3.3 z wybranym `MaskKind` (parametr stylu, domyślnie np. Soft1 – wybór produktowy, w oryginale to wybór autora mapy) i `BlendingLvl` (8 domyślnie).
3. Kafel jednolity: wariant z §2.1, obrót losowy; wartości zapisywane w mapie.
4. Woda/Ice/GrassyWater: kolejność wymusza je jako bazę (§1.2); nie dodawać osobnej reguły.

## 6. Luki i pytania otwarte

- Orientacja bitmap kafli Combo (czy "rot0, jeden róg = TR" naprawdę odpowiada obrazkom) wyprowadzona z kodu; wymaga sprawdzenia na wyeksportowanych kaflach (unverified).
- Domyślna wartość opcji "random tiles" w GUI (`fRandomizeTiling`) nie sprawdzona (`KM_GUIMapEdTerrainBrushes.pas` poza budżetem odczytu).
- Zachowanie `GetCornerTerKind` przy brzegu mapy (niezainicjowane `TerKinds[1..2]`) niejednoznaczne (`P:1181,1229-1234`).
- Kolejność `TILE_MASKS_FOR_LAYERS` (Soft1 = "Softest") a nazwy `mkSoft1..3`: komentarze w `T:139-179` ("Softest/Soft/Soft2/Hard/Gradient") nie pasują 1:1 do enuma `mkSoft1,mkSoft2,mkSoft3,mkStraight,mkGradient`; mapowanie wg pozycji (`T:136-137`), nie nazw.
- Kafle 3-rodzajowe 357..596 (Remake) nie występują w `Combo` (`P:140-171`); zakres użycia nieznany.
