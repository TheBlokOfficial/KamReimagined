# Konwersja kafli na rodzaje wierzchołków: `GenerateAddnData` i chunk `ADDN/TILE`

Referencja: `D:\Projekty\kam_remake_ref`. Skróty plików: `TP` = `src/terrain/KM_TerrainPainter.pas`,
`RTT` = `src/res/KM_ResTilesetTypes.pas`, `T` = `src/terrain/KM_Terrain.pas`.
Rozszerza podsumowanie z [terrain.md](terrain.md) (linie 93-103). Wszystkie twierdzenia sprawdzone w kodzie, chyba że oznaczono „niezweryfikowane".

Tagi: **[Obs]** obserwowalne (wynik widoczny w edytorze/zapisie mapy), **[Int]** wewnętrzne Remake'a.

## 1. Krótko

- **[Obs]** Algorytm zamienia siatkę kafli (`BaseLayer.Terrain` + `BaseLayer.Rotation`) na siatkę rodzajów terenu per wierzchołek (`TKMTerrainKind`, 30 wartości 0..29). Używany tylko, gdy mapa nie ma chunka `ADDN/TILE` (`TP:2116-2120`).
- **[Obs]** Wejście to wyłącznie warstwa bazowa. Warstwy masek (`Layers`, `Corners`) nie są czytane w całej funkcji `TP:1820-2005` (w ciele jest tylko `BaseLayer.Terrain` i `BaseLayer.Rotation`: `TP:1877,1881,1888,1896,1908,1910,...`).
- **[Obs]** Wynik jest funkcją deterministyczną (brak losowości), zależną od kolejności przebiegu. Remisy dokładności wygrywa **ostatni zapis** (`TP:1846`, patrz §3).
- **[Obs]** Chunk `ADDN/TILE` ma `X*Y` bajtów (nie `(X+1)*(Y+1)`), gdzie X,Y to wymiary z nagłówka mapy (= liczba wierzchołków, patrz §5).

## 2. Dane wejściowe

| Dane | Źródło | Uwagi |
|---|---|---|
| `TKMTerrainKind` | `RTT:54-85` | 0 Custom, 1 Grass, 2 Moss, 3 PaleGrass, 4 CoastSand, 5 GrassSand1, 6 GrassSand2, 7 GrassSand3, 8 Sand, 9 GrassDirt, 10 Dirt, 11 CobbleStone, 12 GrassyWater, 13 Swamp, 14 Ice, 15 SnowOnGrass, 16 SnowOnDirt, 17 Snow, 18 DeepSnow, 19 Stone, 20 GoldMount, 21 IronMount, 22 Abyss, 23 Gravel, 24 Coal, 25 Gold, 26 Iron, 27 Water, 28 FastWater, 29 Lava |
| `Combo[T, T2, 1..3]` | `TP:140-172`, `SmallInt` | 30x30x3, indeks = wartość enuma. Wartość = id kafla; **ujemna = „odwróć przed użyciem"** (rotacja +2). 0 = brak kafla. Kolumna/wiersz `Custom` i wiersz `Grass` są puste (zera). |
| `RandomTiling[T, 0..15]` | `TP:177-208`, `Word` | `[0]` = liczba wariantów N, `[1..N]` = id kafli. Niezerowe wiersze w tabeli niżej. |
| `SPECIAL_TILES` | `TP:1822-1823`, 29 wartości | patrz §6 |
| `OTHER_WATER_TILES` | `TP:1824` | `{193, 208, 209, 240, 244}` |
| Stałe dokładności | `TP:1826-1831` | `ACC_MAX=5, HIGH=4, MED=3, LOW=2, MIN=1, NONE=0` |

**Tabele `Combo` i `RandomTiling` należy wyciągnąć skryptem z `TP:140-172` i `TP:177-208`** do pliku danych, nie przepisywać ręcznie (30x30x3, ryzyko literówek). Układ kolumn Combo = kolejność enuma (komentarz nagłówka `TP:141`).

**Znaczenie trzeciego indeksu (wg kodu, komentarze `TP:1907,1939,1971`):**
- `Combo[T,T2,1]`: 1 wierzchołek = T, 3 wierzchołki = T2.
- `Combo[T,T2,2]`: połowa T, połowa T2.
- `Combo[T,T2,3]`: 3 wierzchołki = T, 1 wierzchołek = T2.
- `Combo[T,T,1]` = „czysty" kafel głównego rodzaju T (Metoda 1).

Uwaga: komentarz nagłówka tabeli (`TP:136-139`: „1 - no transition, 2 - in half, 3 - one corner") jest mylący i niezgodny z kodem. Autorytatywny jest kod.

`RandomTiling` (niezerowe wiersze, `TP:179-205`):

| T | N | kafle |
|---|---|---|
| Grass | 15 | 1,1,1,2,2,2,3,3,3,5,5,5,11,13,14 |
| Moss | 1 | 9 |
| PaleGrass | 1 | 16 |
| CoastSand | 2 | 31,33 |
| Sand | 1 | 30 |
| Dirt | 2 | 36,37 |
| Swamp | 3 | 41,42,43 |
| Stone | 8 | 129,130,131,132,134,135,136,137 |
| GoldMount | 5 | 156,157,158,159,201 |
| IronMount | 5 | 160,161,162,163,164 |
| Coal | 11 | 152,153,154,154,154,155,155,155,155,263,263 |
| Gold | 12 | 144,145,146,146,146,147,147,147,147,307,307,307 |
| Iron | 13 | 148,149,150,150,151,151,151,151,259,259,260,260,260 |
| Water | 2 | 193,193 |

Pozostałe (w tym Custom, GrassSand1-3, GrassDirt, Cobble, GrassyWater, Ice, Snow*, DeepSnow, Abyss, Gravel, FastWater, Lava) mają N=0.

## 3. Pseudokod `GenerateAddnData` (`TP:1820-2005`)

Wymiary: `MapX`, `MapY` = `gTerrain.MapX/MapY` (liczba wierzchołków, §5). Indeksy 1-based, tablice `[Y][X]`.

```
accuracy[1..MapY][1..MapX] = 0
kind[1..MapY][1..MapX]     = Custom                                  // TP:1865-1872

setVertex(X, Y, T, acc):                                              // TP:1835-1850
    if not TileInMapCoords(X, Y): return        // 1 <= X <= MapX-1 i 1 <= Y <= MapY-1 (T:1140)
    if kind[Y][X] == Stone and T == Grass: return          // Stone nigdy nie jest nadpisany Grassem, niezależnie od dokładności
    if kind[Y][X] == Grass and T == Stone: acc = 5         // Stone na Grass zawsze dostaje dokładność 5
    if acc < accuracy[Y][X]: return                        // remis (==) NADPISUJE
    kind[Y][X] = T; accuracy[Y][X] = acc

setTile(K, I, T, acc):                                                // TP:1852-1858
    setVertex(K,   I,   T, acc)    // TL
    setVertex(K+1, I,   T, acc)    // TR
    setVertex(K,   I+1, T, acc)    // BL
    setVertex(K+1, I+1, T, acc)    // BR

for I in 1..MapY:                  // zewnętrzna: wiersze (Y)               TP:1874-1875
  for K in 1..MapX:                // wewnętrzna: kolumny (X); w tym ostatni wiersz/kolumna
    tile = Land[I][K].BaseLayer.Terrain
    if tile in SPECIAL_TILES:        setTile(K, I, Custom, 5)             // TP:1877-1878
    elif tile in {193,208,209,240,244}: setTile(K, I, Water, 3)           // TP:1881-1882
    else for T in Grass(1)..Lava(29):                                     // TP:1884-1885 (Custom pominięty)
        // Metoda 1: kafel główny
        if tile == abs(Combo[T][T][1]): setTile(K, I, T, 4); break        // TP:1888-1892 - wychodzi z pętli po T
        // Metoda 2: RandomTiling
        for J in 1..RandomTiling[T][0]:                                   // TP:1895-1901 (bez break po trafieniu)
            if tile == RandomTiling[T][J]: setTile(K, I, T, T==Coal ? 1 : 3)
        // Metoda 3: kafle krawędziowe, dokładność 2
        for T2 in Custom(0)..Lava(29):                                    // TP:1905 (łącznie z Custom)
            for k in 1,2,3:                                               // kolejność: k=1, k=2, k=3 (TP:1908,1940,1972)
                if tile == abs(Combo[T][T2][k]):
                    rot = Land[I][K].BaseLayer.Rotation mod 4
                    if Combo[T][T2][k] < 0: rot = (rot + 2) mod 4
                    zapisz 4 wierzchołki wg tabeli rotacji poniżej, acc = 2
```

### Tabela rotacji (która wierzchołki dostają T, a które T2), `TP:1912-2001`

Wierzchołki kafla (K,I): TL=(K,I), TR=(K+1,I), BL=(K,I+1), BR=(K+1,I+1). `T2` = reszta.

| k | znaczenie | rot 0 | rot 1 | rot 2 | rot 3 | linie |
|---|---|---|---|---|---|---|
| 1 | 1 wierzchołek T, 3 T2 | T=TR | T=BR | T=BL | T=TL | 1913-1936 |
| 2 | połowa/połowa | T=TL,TR (góra) | T=TR,BR (prawa) | T=BL,BR (dół) | T=TL,BL (lewa) | 1944-1969 |
| 3 | 3 wierzchołki T, 1 T2 | T2=BL | T2=TL | T2=TR | T2=BR | 1977-2000 |

Kolejność obrotu jest spójna (zgodnie z ruchem wskazówek zegara: TR, BR, BL, TL dla k=1; BL, TL, TR, BR dla k=3). Rotacja ujemna w Combo = +2 (obrót o 180 stopni).

### Rozstrzyganie remisów i kolejność [Obs]

- Pętle: `I` (wiersz) zewnętrznie rosnąco, `K` (kolumna) wewnętrznie rosnąco, potem `T` rosnąco, w nim Metoda 2, potem `T2` rosnąco, w nim `k`=1,2,3.
- Przy równej dokładności **wygrywa ostatni zapis** (`if aAccuracy < accuracy then Exit`, `TP:1846`: równa nie wychodzi). Wierzchołek wspólny dla 4 kafli dostaje więc rodzaj z ostatniego (w kolejności rastra) kafla o najwyższej dokładności. Dla kafla w wierszu I, kolumnie K ostatni piszący wspólny wierzchołek to zwykle kafel prawy-dolny (K,I) względem wierzchołka (K,I), czyli sąsiad o większych indeksach.
- Metoda 1 robi `Break`, ale **wcześniejsze T mogły już zapisać dokładność 2/3 dla tego kafla**. Ich zapisy zostają nadpisane przez 4 (4 > 2,3), chyba że blokuje reguła Stone/Grass.
- Metody 2 i 3 nie przerywają pętli: kafel może zapisać kilku kandydatów różnych T. Dla jednego kafla wygrywa wyższa dokładność, a przy równej późniejszy T / T2 / k.
- Metoda 3 jest zawsze wykonywana także po trafieniu Metody 2 (ten sam kafel, np. kafel 9 = RandomTiling[Moss] i Combo[Moss,Grass,3]); Metoda 3 (acc 2) nie przebije własnych wierzchołków Metody 2 (acc 3).
- Coal: kafle losowe dają 1, więc krawędzie (2) mają pierwszeństwo (`TP:1899`). Dotyczy np. 152-154 (są też w Combo[Coal,Dirt]). Kafel 155 = `Combo[Coal,Coal,1]`, więc Metoda 1 (4).

### Wyjątki Stone/Grass [Obs], `TP:1839-1843`

| Obecny rodzaj w wierzchołku | Zapisywany | Efekt |
|---|---|---|
| Stone | Grass | zapis **pominięty**, nawet przy dokładności 4 lub 5 |
| Grass | Stone | zapis z dokładnością **podniesioną do 5** (przebija wszystko poza kolejnymi 5) |
| Stone | Custom (5, kafel specjalny) | normalny zapis, remis 5 nadpisuje, wierzchołek staje się Custom |
| inne | inne | zwykła reguła dokładności |

Reguła sprawdza **aktualnie zapisany rodzaj**, nie dokładność. Skutek uboczny: wierzchołek raz ustawiony na Stone (nawet z dokładnością 2) nie wróci do Grass od żadnego późniejszego kafla.

### Co zostaje `tkCustom` [Obs]

- Wierzchołki bez żadnego trafienia (kafel nie występuje w Combo/RandomTiling/specjalnych, np. kafle bez przypisanego rodzaju).
- Wierzchołki dotknięte kaflem specjalnym (dokładność 5, o ile żaden późniejszy 5 nie zmieni).
- **Ostatni wiersz i ostatnia kolumna** (Y=MapY, X=MapX): `setVertex` odrzuca je przez `TileInMapCoords` (`T:1140`), więc zawsze pozostają Custom po generacji. Dodatkowo kafle w kolumnie K=MapX-1 / wierszu I=MapY-1 zapisują tylko swoje lewe/górne wierzchołki (prawe/dolne są poza zakresem), a „kafle" z K=MapX lub I=MapY nie zapisują nic (ich wierzchołek (K,I) też jest odrzucony).
- Wniosek: efektywna siatka wierzchołków ma indeksy 1..MapX-1 × 1..MapY-1.

### Własności wyprowadzone z tabel [Obs, wyprowadzone, niezweryfikowane testem]

- `FastWater` (28) nigdy nie jest generowany: kafel 209 trafia do `OTHER_WATER_TILES` (→ Water), a kafel 192 trafia najpierw w Metodzie 1 dla Water (27 < 28, `Break`).
- Kafel o id 0 trafia w Metodę 1 dla Grass (`Combo[Grass,Grass,1] = 0`, `TP:143`) jako pierwszy T, więc daje Grass (4). Zerowe wpisy Combo nie dają fałszywych trafień dla innych kafli, bo `tile = 0` kończy się `Break` przy T=Grass, a wartości niezerowe nie równają się 0.

## 4. Czy używa warstw Remake'a (layers, corners)? [Obs]

Nie. Czyta tylko `Land^[I,K].BaseLayer.Terrain` i `.BaseLayer.Rotation` (`TP:1877,1881,1888,1896,1908,1910,1913-...`). `Layers[]`, `Corners` i maski są pominięte. Dla map z warstwami maski nie wpływają na wynik (regeneracja jest przybliżeniem: „won't be as good as the original", `TP:2115`).

## 5. Format chunka `ADDN/TILE`

### Układ bajtów (`TP:2185-2204` zapis, `TP:2083-2101` odczyt)

| Offset (od początku chunka) | Rozmiar | Zawartość |
|---|---|---|
| 0 | 4 | ASCII `ADDN` |
| 4 | 4 | ASCII `TILE` |
| 8 | 4 | Int32 LE: „chunk size" = `newX * newY` (`TP:2188`). Liczy **tylko dane**, bez tych 4 bajtów szyfru. Przy odczycie ignorowany (`TP:2092`). |
| 12 | 4 | Int32 LE: cypher = 0, nieużywany (`TP:2189`; odczyt ignoruje `TP:2093`) |
| 16 | `X*Y` | bajty, 1 na wierzchołek, kolejność wierszowa: `for I=1..Y { for K=1..X }`, czyli X (kolumna) zmienia się najszybciej |

- **Rozmiar:** `X*Y` bajtów, gdzie X,Y z nagłówka mapy (`newX`, `newY`, `TP:2065,2188,2190-2194`). X,Y to liczba **wierzchołków** (kafli jest X-1 × Y-1: `TileInMapCoords` używa `fMapX-1`, `T:1140`). Nie ma wiersza/kolumny „+1" ponad nagłówek.
- **Wartość bajtu:** indeks `TKMTerrainKind` 0..29 (§2). Odczyt przez `ShortInt`, `GetTerKind` (`TP:320-361`): wartość spoza 0..29 (w tym ujemna) → `tkCustom`. Komentarz `TP:2097`: edytor Kroma zapisywał liczby ujemne dla ręcznie położonych kafli, które po wczytaniu stają się Custom.
- **Zapis (Remake):** `SaveToFile(aFileName, aInsetRect)` (`TP:2149-2210`) pisze `fLandTerKind[ifrom,KFrom].TerKind` (1 bajt). Indeksy są przycinane do `1..Map-1`; jeśli przycięcie zmieniło indeks, zapisuje `Byte(tkGrass)` (`TP:2192-2200`). **Skutek: ostatni wiersz i ostatnia kolumna są zapisywane jako Grass (1)**, nie Custom (przy inset = 0, bo `K = newX` jest przycinane do `MapX-1`). Wiadomość: odczyt/zapis nie jest symetryczny dla tej ramki, a generacja zostawia tam Custom.
- **Rozmiar typu enum:** zapis używa `S.Write(...TerKind, 1)` → 1 bajt (`TP:2202`). `TKMPainterTile` jest `packed record` (`MapEdTypes:52-56`), `Save/Load` do savegame zapisuje `SizeOf(rekord)*MapX` (4 bajty/wierzchołek: TerKind, Tiles SmallInt, HeightAdd; `TP:2124-2140`) i to **jest inny format** niż ADDN (nie mylić).

### Położenie i wykrywanie obecności (`TP:2065-2110`)

1. `LoadMapHeader` (`src/utils/KM_Utils.pas:80-103`): pierwsze Int32 = X; jeśli `0` → format Remake: UnicodeString z rewizją (`"r..."`, `ReadW`), Int32 `mapDataSize`, Int32 X; następnie Int32 Y. Wymiary muszą mieścić się w 1..256 (`MAX_MAP_SIZE`, `src/common/KM_Defaults.pas:11`).
2. `gameRev = 0` ⇒ format KaM (`useKaMFormat`). Pomiń dane terenu: KaM `23*X*Y` bajtów, Remake `mapDataSize` bajtów (`TP:2069-2072`).
3. Tylko w formacie KaM: pomiń stopkę zasobów: rekord 22 bajtów (`x1: Word; Allocated, Qty1, Qty2, x5, Len17: Integer`) + `17*Allocated` bajtów (`TP:2075-2079`).
4. Jeśli `Position < Size` → czytaj 4 bajty; musi być `ADDN`, następnie 4 bajty musi być `TILE` (`TP:2083-2090`). Inne wartości = brak chunka.
5. Chunk uznany za wczytany (`mapEdChunkFound`) dopiero po odczytaniu wszystkich `X*Y` bajtów (`TP:2101`). **Obcięty plik** nie jest jawnie obsługiwany (niezweryfikowane, wynik zależy od `TKMemoryStream.Read`).
6. Brak chunka (koniec pliku, inna sygnatura lub brak `TILE`) → `GenerateAddnData` (`TP:2116-2120`). Przy obecnym chunku `GenerateAddnData` **nie** jest wywoływane, czyli zapisane wartości mają pierwszeństwo przed regeneracją.

### Mapowanie wartości ze starego formatu KaM (`useKaMFormat`, `TP:328-358`)

Gdy `gameRev = 0`, bajt jest numeracją sprzed r9371:

| stare | nowe | stare | nowe | stare | nowe |
|---|---|---|---|---|---|
| 0 | Custom | 10 | GrassSand3 | 20 | IronMount |
| 1 | Grass | 11 | GrassSand2 | 21 | Abyss |
| 2 | Moss | 12 | GrassyWater | 22 | Gravel |
| 3 | PaleGrass | 13 | Swamp | 23 | Water |
| 4 | GrassSand1 | 14 | Ice | 24 | Coal |
| 5 | GrassDirt | 15 | SnowOnDirt | 25 | Gold |
| 6 | CoastSand | 16 | Snow | 26 | Iron |
| 7 | Sand | 17 | DeepSnow | 27 | FastWater |
| 8 | Dirt | 18 | Stone | 28 | Lava |
| 9 | CobbleStone | 19 | GoldMount | inne | Custom |

(Wartość 29 w starym formacie nie ma mapowania → Custom. Zakres sprawdza `InRange(.., 0, 29)`: `TP:323`.)

## 6. Indeksowanie wierzchołków [Obs]

- 1-based: `Land[Y,X]`, `fLandTerKind[Y,X]` dla X=1..MapX, Y=1..MapY (`InitSize` alokuje `Y+1`×`X+1`, indeks 0 nieużywany: `TP:2012`).
- **Wierzchołek (X,Y) to lewy-górny róg kafla (X,Y)**: kafel (K,I) obejmuje wierzchołki (K,I), (K+1,I), (K,I+1), (K+1,I+1) (`TP:1854-1857`). Oś Y rośnie w dół (TL → BL = Y+1, spójne z `rot` w tabeli).
- Ważne: dla kafla (K,I) rodzaj „własny" nie jest wierzchołkiem (K,I) tylko ich zbiorem; w dual-grid wierzchołek rodzaj = kafel dostarczający najwyższej dokładności (remis → później w rastrze).
- Plik na dysku: bajty ADDN ułożone `Y` wierszy po `X` bajtów, wiersz po wierszu od Y=1.

## 7. Kafle specjalne (dokładność 5, zostają Custom), `TP:1822-1823`

29 id (komentarz źródła: „Waterfalls and bridges"):

`24, 25, 194, 198, 199, 202, 206, 207, 214, 216, 217, 218, 219, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 246, 264, 265`

Dla każdego z nich cały kafel (4 wierzchołki) → Custom z dokładnością 5 (`TP:1877-1878`). Podział na wodospady/mosty per id niezweryfikowany (poza zakresem; źródłem jest tylko komentarz). Dodatkowo `OTHER_WATER_TILES = {193, 208, 209, 240, 244}` → Water z dokładnością 3 (`TP:1881-1882`).

## 8. Wskazówki do testów deterministycznych

- Z wejścia (X,Y, `terrain[]`, `rotation[]`) wynik jest w pełni zdeterminowany; tester powinien porównać `X*Y` bajtów (po regeneracji: ramka X=MapX / Y=MapY = 0).
- Przypadki krytyczne: (a) remis dokładności 4 na wspólnym wierzchołku (wygrywa kafel później w rastrze); (b) Stone sąsiadujący z Grass (§3); (c) kafel specjalny obok kafla głównego; (d) każda z 4 rotacji dla k=1,2,3 oraz ujemny wpis Combo (+2); (e) Coal 152-154 (krawędź > losowe) i 155 (kafel główny); (f) kafel w ostatnim wierszu/kolumnie (tylko lewe/górne wierzchołki); (g) kafel o id 0; (h) kafle 193/208/209/240/244.

## Pytania otwarte

- Komentarze „Waterfalls and bridges" dla `SPECIAL_TILES` nie zostały zweryfikowane per id (potrzebne tylko do UI).
- `{$MINENUMSIZE}` projektu (rozmiar enuma w `TKMPainterTile`) nie sprawdzony; dla ADDN nieistotne (zapis jawnie 1 bajt).
- Zachowanie `TKMemoryStream.Read` przy obciętym pliku i nadpisywanie ogona pliku przez `SaveToFile` (stream jest wczytany w całości, zapis od pozycji za terenem) niezweryfikowane.
- Czy oryginalne mapy KaM (rewizja 0) z chunkiem ADDN nadal kodują Custom jako ujemne (`TP:2097`): do sprawdzenia czytnikiem C++ na prawdziwych plikach.
