# Plik `.map` w KaM Remake: odczyt bajt po bajcie

Referencja: `D:\Projekty\kam_remake_ref` (read-only). Ścieżki poniżej są względem `src/`. Wszystkie liczby wielobajtowe są little-endian (Delphi/x86). Zakres: nagłówek, kafle, stopka/chunki, wymiary. Poza zakresem: misje `.dat`, GenerateAddnData, render.

Legenda: **[O]** = Observable (wpływa na to, co widzi gracz), **[I]** = Internal (jak robi to Remake). Wszystko oznaczone [I] jest kontekstem, nie wymogiem.

## 1. Nagłówek

Funkcja: `LoadMapHeader` (`utils/KM_Utils.pas:80-103`). Wywołuje ją `TKMTerrain.LoadFromFile` (`terrain/KM_Terrain.pas:500`).

| Krok | Typ | Opis | Cytat |
|---|---|---|---|
| 1 | `i32` | `X`. Jeśli `X != 0`: format KaM, `gameRev = 0`, przejdź do kroku 5 | `KM_Utils.pas:85-88` |
| 2 | `u16 n` + `n * 2 B` | Rewizja jako `UnicodeString` (`ReadW`): `n` to liczba **znaków** (nie bajtów), a znak to `WideChar` = 2 B, czyli UTF-16LE. Łącznie `2 + 2n` bajtów | `common/KM_CommonClasses.pas:1565-1573` |
| 3 | `u32` | `mapDataSize` = suma bajtów danych kafli (bez nagłówka, bez chunków). Pomijane przy samym wczytaniu terenu, bo kafle są parsowane sekwencyjnie | `KM_Utils.pas:96` |
| 4 | `i32` | `X` (prawdziwa szerokość) | `KM_Utils.pas:97` |
| 5 | `i32` | `Y` | `KM_Utils.pas:100` |

- **Parsowanie rewizji [O/I]:** string ma postać `"r" + liczba` (zapis: `'r' + IntToStr(GAME_REVISION_NUM)`, `common/KM_Defaults.pas:1105`). Odczyt: `TryStrToInt(Copy(s, 2, Length(s)-1))`, czyli pierwszy znak jest pomijany bez sprawdzania, że to `r`. Reszta musi być czystą liczbą dziesiętną (znak `-` i spacje: zachowanie `TryStrToInt`, wątek poboczny). Przy niepowodzeniu wyjątek `'Unexpected game revision in map header'` (`KM_Utils.pas:91-94`). Wynik trafia do `aGameRev`.
- **Pułapka [I]:** `gameRev = 0` oznacza "format KaM". Mapa Remake z rewizją "r0" byłaby błędnie potraktowana jako KaM, ale Remake takich nie zapisuje (nie weryfikowane).
- **Walidacja wymiarów:** `1 <= X <= 256` i `1 <= Y <= 256` (`MAX_MAP_SIZE = 256`, `common/KM_Defaults.pas:11`). Poza zakresem: wyjątek `KM_Utils.pas:101-102`. W formacie KaM `X=0` jest niemożliwe do odróżnienia od Remake, dlatego Remake zapisuje 0 jako znacznik (`terrain/KM_Terrain.pas:638`).
- **Zapis [I]:** nagłówek jest zapisywany dwa razy; za drugim razem po policzeniu `mapDataSize` (`KM_Terrain.pas:636-641, 704-706`). `WriteFileHeader` pisze: `i32 0`, `WriteW(rewizja)`, `u32 mapDataSize`, a potem osobno `i32 SizeX`, `i32 SizeY` (`KM_Terrain.pas:660-661`). Zmiana długości stringu rewizji nie przesuwa danych, bo nagłówek jest nadpisywany na początku strumienia o tej samej długości.
- Zgodne z obserwacją architekta: bajty `"r 1 3 ..."` czytane jako ASCII to UTF-16LE (każdy znak + `00`). Przykład: `n=6` → `72 00 31 00 35 00 ...`.

## 2. Kafel formatu Remake (rewizja > 0)

Odczyt: `ReadTileFromStream`, gałąź `else` (`terrain/KM_TerrainUtils.pas:155-224`). Zapis (lustro): `WriteTileToStream` (`KM_TerrainUtils.pas:79-110`). Kolejność kafli: dla `I = 1..Y` (wiersz), dla `J = 1..X` (kolumna), czyli wiersz po wierszu, X zmienia się najszybciej (`KM_Terrain.pas:507-509`). Brak stopki.

| # | Pole | Typ | Warunek | Znaczenie / zakres | Cytat |
|---|---|---|---|---|---|
| 1 | `terrain` | `u16` | zawsze | ID kafla bazowego (`BaseLayer.Terrain: Word`) | `TerrainTypes.pas:62`, `TerrainUtils.pas:156` |
| 2 | `rot` | `u8` | zawsze | Rotacja bazy: `rot mod 4` (0..3). W starych mapach bywa > 3 | `TerrainUtils.pas:157-158` |
| 3 | `height` | `u8` | zawsze | Wysokość wierzchołka, patrz §4 | `TerrainUtils.pas:159` |
| 4 | `obj` | `u16` | zawsze | ID obiektu; `255` = brak (`OBJ_NONE`). Pole `Word`, więc ID > 255 możliwe | `TerrainTypes.pas:82,171`, `TerrainUtils.pas:160` |
| 5 | `isCustom` | `u8` (Boolean) | zawsze | Flaga "kafel własny" (w komentarzu: obrócony kafel). Nie ma wpływu na parsowanie reszty | `TerrainTypes.pas:99`, `TerrainUtils.pas:161` |
| 6 | `overlay` | `u8` (enum) | **rev > 10968**; inaczej `toNone` | `0 none, 1 Dig1, 2 Dig2, 3 Dig3, 4 Dig4, 5 Road` (enum 6 wartości = 1 B, brak `{$MINENUMSIZE}` w kodzie gry) | `TerrainUtils.pas:164-167`, `TerrainTypes.pas:11` |
| 7 | `layersCnt` | `u8` | zawsze | Liczba warstw nadrzędnych 0..3 (tablica `Layer[0..2]`, bez walidacji w Remake; czytnik powinien odrzucić > 3) | `TerrainTypes.pas:79`, `TerrainUtils.pas:171` |
| 8 | `corners` | `u8` | **layersCnt > 0** | 4 pola po 2 bity: bity 0-1 = róg 0, 2-3 = róg 1, 4-5 = róg 2, 6-7 = róg 3. Wartość 0 = róg należy do bazy, `k>0` = należy do `Layer[k-1]`. Rogi: 0=NW, 1=NE, 2=SE, 3=SW | `TerrainUtils.pas:176-185`, `TerrainTypes.pas:14-17` |
| 9 | `blending` | `u8` | layersCnt > 0 **i rev > 10745**; inaczej domyślnie `TERRAIN_DEF_BLENDING_LVL` | Poziom mieszania przejść | `TerrainUtils.pas:187-190`, `Defaults.pas:364` |
| 10 | per warstwa `i = 0..layersCnt-1` | patrz niżej | layersCnt > 0 | Warstwa przejściowa | `TerrainUtils.pas:192-211` |

**Warstwa (rev > 10745):** `u16 genInfo`, `u8 rot` (`TerrainUtils.pas:202,210`). Rotacja warstwy NIE jest redukowana mod 4. Rozpakowanie `genInfo` (`TerrainUtils.pas:121-127`):

| Bity | Pole |
|---|---|
| 15..10 | `terKind` (6 bitów, `and 63`) |
| 9..8 | `mask.SubType` (`and 3`) |
| 7..4 | `mask.Kind` (`and 15`) |
| 3..0 | `mask.MType` (`and 15`) |

Na tej podstawie Remake wyszukuje wygenerowane ID kafla: `GenTerrainTransitions[terKind, maskKind, maskType, subType]` (`TerrainUtils.pas:208-209`). To tablica budowana w runtime przy generowaniu atlasu; jej zawartość jest poza tym raportem (patrz pytania otwarte).

**Warstwa (rev <= 10745):** zamiast `genInfo` jest `u16` "stare wygenerowane ID terenu", mapowane przez `gRes.Sprites.GetGenTerrainInfoLegacy` na `genInfo` (`TerrainUtils.pas:194-198`); potem tak samo wyszukiwanie. Reszta rekordu bez zmian (3 B na warstwę). W tych rewizjach nie ma też pola `blending` (rev <= 10745) i pola `overlay` (rev <= 10968).

**Rozmiary rekordu:**

| Rewizja | Bez warstw | Z warstwami (n) |
|---|---|---|
| <= 10745 | 8 B (`2+1+1+2+1 +1 layersCnt`) | 8 + 1 (`corners`) + 3n |
| 10746..10968 | 8 B | 8 + 2 (`corners`, `blending`) + 3n |
| > 10968 | 9 B | 9 + 2 + 3n |

(Rozmiary wynikają z tabeli pól; komentarz w kodzie: "obligatory 9 bytes per tile", `+2` dla corners/blending, `+3` na warstwę, `TerrainUtils.pas:95,100,108`.) Suma po wszystkich kaflach = `mapDataSize` z nagłówka (`Inc(aMapDataSize, ...)`).

**Co po wczytaniu [I]:** warstwy bez przypisanego rogu są czyszczone, potem rogi ustawiane z `corners` (`TerrainUtils.pas:213-222`). Przy `layersCnt = 0` baza dostaje wszystkie 4 rogi (`:172-173`).

**Zapis [O/I]:** do pliku `.map` nie trafia nakładka (overlay) kafla będącego własnością gracza, tylko neutralna (`KM_TerrainUtils.pas:86-91`). `IsCustom` jest pisane z kafla. Nie ma osobnej flagi "rev" na kafel: jedna rewizja w nagłówku steruje wszystkimi kaflami.

## 3. Kafel formatu KaM (rewizja = 0)

Odczyt: gałąź `useKaMFormat` (`TerrainUtils.pas:139-153`) plus `Seek(17)` na końcu (`:226-227`). Kolejność jak w §2 (wiersz po wierszu); w nagłówku brak `mapDataSize`, rozmiar siatki to `23 * X * Y` (`TerrainPainter.pas:2070`).

| Offset | Rozmiar | Pole | Obsługa w Remake | Cytat |
|---|---|---|---|---|
| 0 | 1 | `terrain` | `BaseLayer.Terrain` (0..255), bez konwersji ID | `TerrainUtils.pas:141-142` |
| 1 | 1 | nieznany | pominięty (`Seek 1`) | `:143` |
| 2 | 1 | `height` | `Height` bezpośrednio, bez clampu | `:144` |
| 3 | 1 | `rot` | `rot mod 4` | `:145-146` |
| 4 | 1 | nieznany | pominięty | `:147` |
| 5 | 1 | `object` | `Obj` (0..255; 255 = brak, brak konwersji ID) | `:148-149` |
| 6 | 17 | nieznane | pominięte | `:227` |

Razem 23 B, zgodnie z `S.Position + 23 * newX * newY` (`TerrainPainter.pas:2070`). Po wczytaniu stałe wartości: `LayersCnt = 0`, wszystkie rogi bazy, `IsCustom = False`, `BlendingLvl = domyślny`, `Overlay = toNone` (`TerrainUtils.pas:150-154`).

**Brak konwersji ID [O]:** Remake nie przemapowuje ID terenu ani obiektów z KaM. Jedyna normalizacja: `rot mod 4`. Obiekt 255 to brak. Dodatkowo po wczytaniu (`KM_Terrain.pas:535-538`) kafle z drzewami dostają wiek drzewa (`TreeAge`): `ObjectIsChopableTree(caAge1..caAgeFull)` → odpowiednio `1`, `TREE_AGE_1`, `TREE_AGE_2`, `TREE_AGE_FULL`. Dotyczy obu formatów (to logika symulacji, nie pliku).

**Brak wartości "nieznanych" w stanie [I]:** bajty 1, 4 i 6..22 są ignorowane. Czytnik może je dowolnie zachować, gra ich nie używa.

## 4. Wysokość

| Aspekt | Fakt | Cytat |
|---|---|---|
| Typ | `Byte` (0..255), zarówno w pliku (1 B) jak i w pamięci | `TerrainTypes.pas:91,123` |
| Clamp przy wczytaniu | **Brak.** `SetHeightExact(tileBasic.Height)` zapisuje surową wartość, "without any limitations" | `KM_Terrain.pas:524`, `TerrainTypes.pas:330-334` |
| Clamp w edytorze | Tylko `SetHeight` w MapEd: `EnsureRange(v, 0, MapEdMaxTerrainHeight)`; ustawienie jest ograniczone do `0..HEIGHT_MAX` (150), `HEIGHT_MAX = 150`, `HEIGHT_DEFAULT = 30`. Dotyczy tylko edycji, nie wczytywania | `TerrainTypes.pas:320-327,181-182`, `settings/KM_GameSettings.pas:822` |
| `Height` vs `RenderHeight` | `RenderHeight` = `Height`, chyba że włączona warstwa podglądu "flat terrain" (`mlFlatTerrain`), wtedy `HEIGHT_DEFAULT` (30). Po wczytaniu jest liczone dla każdego wierzchołka: `UpdateRenderHeight(J, I)`. Używane w renderze, oświetleniu i `RenderHeightAt` | `TerrainTypes.pas:311-317`, `KM_Terrain.pas:525,4515-4517` |
| Skala | Wysokość dzielona przez `CELL_HEIGHT_DIV = 33.333` przy przeliczaniu na przesunięcie w pikselach | `common/KM_Defaults.pas:14`, `KM_Terrain.pas:5081` |

Wniosek [O]: zakres bajtu 0..255 jest bez zastrzeżeń (zgodnie z ADR-0004 "0..255"); Remake nie przycina wartości wczytanej z pliku, tylko wartości ustawianej ręcznie w edytorze (0..150).

## 5. Co jest po siatce kafli

### Format Remake
- Tuż po ostatnim kaflu zaczyna się opcjonalny chunk (patrz niżej). Nie ma stopki zasobów. Pozycja początku chunku: `pozycja_po_nagłówku + mapDataSize` (`TerrainPainter.pas:2071-2072`).

### Format KaM
Stopka zasobów, pomijana przez Remake (`TerrainPainter.pas:2074-2079`):

| Offset | Typ | Pole |
|---|---|---|
| 0 | `u16` | `x1` |
| 2 | `i32` | `Allocated` |
| 6 | `i32` | `Qty1` |
| 10 | `i32` | `Qty2` |
| 14 | `i32` | `x5` |
| 18 | `i32` | `Len17` |

Razem 22 B (`packed record`, `TerrainPainter.pas:2047-2050`). Potem `17 * Allocated` bajtów do pominięcia (`:2078`). Znaczenie pól nie jest zrozumiane w Remake ("we just throw away the resource footer because we don't understand it", `:2074`). Przy zapisie Remake nie odtwarza tej stopki: dopisuje chunk ADDN bezpośrednio po zachowaniu stopki w pliku KaM (patrz `:2178-2185`).

### Chunk edytora ADDN/TILE (oba formaty, opcjonalny)
Wczytanie: `TKMTerrainPainter.LoadFromFile` (`TerrainPainter.pas:2081-2110`); zapis: `:2185-2204`.

| Offset | Typ | Opis |
|---|---|---|
| 0 | 4 B ASCII `"ADDN"` | Sygnatura. Jeśli inna: brak chunku (log) |
| 4 | 4 B ASCII `"TILE"` | Podtyp. Jeśli inny: brak chunku |
| 8 | `i32` | Rozmiar (zapis: `newX * newY`), przy odczycie ignorowany |
| 12 | `i32` | "Cypher", zawsze 0, ignorowany |
| 16 | `X*Y` bajtów (`i8`) | `TerKind` per wierzchołek, wiersz po wierszu |

- Wykrycie: `if S.Position < S.Size` → czytaj 4 B; `"ADDN"` → czytaj kolejne 4 B (`:2083-2090`). Brak danych lub zła sygnatura → Remake regeneruje (`GenerateAddnData`, poza zakresem).
- Bajt `TerKind` to `ShortInt` ("Krom's editor saves negative numbers for tiles placed manually", `:2044,2097`). W formacie KaM wartości są mapowane starą tabelą (1 = grass, 2 = moss, ... `:328-345`, dalej poza odczytem); w formacie Remake bezpośrednio jako enum `TKMTerrainKind` (`:325-326`). Wartości spoza zakresu enuma → `tkCustom`.
- Dane edytora nie wpływają na rozgrywkę. Czytnik symulacji/gry może chunk pominąć.
- Inne chunki: w kodzie odczytu terenu nie znaleziono żadnego innego rozpoznawanego chunku. Nie istnieje pętla po chunkach: odczyt jest jednorazowy, tylko `ADDN`/`TILE` (`:2086-2107`). Dane po `TILE` są ignorowane.

## 6. Wymiary: siatka wierzchołków, nie kafli

- Plik zawiera **X × Y rekordów** i `X`, `Y` z nagłówka to liczba **wierzchołków** w każdym wymiarze. `fMapX = newX`, `fMapY = newY` (`KM_Terrain.pas:502-503`).
- Obszar grywalny to **(X-1) × (Y-1) kafli**: `TileInMapCoords`: `1 <= x <= fMapX-1` i `1 <= y <= fMapY-1` (`KM_Terrain.pas:1137-1141`). Dla wierzchołków: `1 <= x <= fMapX` (`:1174-1177`). Komentarz autorów: "last row/col is saved into the .map file, but its actually not used!" i "last col is not part of the map" (`:673-676, 686`).
- Odpowiedź na Twoje pytanie: dla naszej siatki **W×H kafli** i **(W+1)×(H+1) wierzchołków** plik ma `X = W+1`, `Y = H+1`. Rekord `(x, y)` (1-based, `x` w `1..X`) opisuje wierzchołek `(x, y)` (wysokość) **oraz** kafel o rogu NW w tym wierzchołku (terrain/rot/obj/overlay/warstwy). Rekordy z `x = X` lub `y = Y` (ostatnia kolumna i wiersz) zawierają ważną wysokość wierzchołka, ale ich pola kafla (terrain, obj, ...) nie są używane, bo kafel o takim indeksie nie istnieje. Przykład: OER05 ma w pliku 128×128 → 127×127 kafli (wniosek z kodu, nie zweryfikowany na pliku).
- Konsekwencja [O]: wysokość ostatniego wiersza/kolumny **jest** potrzebna do wyrysowania prawego/dolnego brzegu kafli (kafel `(x,y)` używa wysokości `(x,y)`, `(x+1,y)`, `(x,y+1)`, `(x+1,y+1)`, por. `UpdateRenderHeight(aLoc.X+1, aLoc.Y+1)` w `KM_Terrain.pas:4436-4454` i `Min(Xc+2, fMapX)` w `:5137`). Nieużywane są tylko pola kafla w ostatnim wierszu/kolumnie. Czytnik powinien wczytać wszystkie `X*Y` rekordów, bo długość rekordów w Remake jest zmienna i nie da się ich pominąć bez parsowania.
- Przy zapisie z powiększeniem mapy Remake nie kopiuje "ostatniego" rekordu, tylko przedostatni (`EnsureRange(.., 1, fMapY-1)`, `KM_Terrain.pas:671,686`).

## Podsumowanie algorytmu czytnika

1. Czytaj `i32 X`. Jeśli `X == 0`: `u16 n`, `n` znaków UTF-16LE → string `s`, `rev = int(s[1:])` (po pominięciu pierwszego znaku), `u32 mapDataSize`, `i32 X`. Czytaj `i32 Y`. Sprawdź `1..256`.
2. `rev == 0` (format KaM): `Y*X` razy 23 B (§3), potem stopka 22 B + `17*Allocated`.
3. Inaczej: `Y*X` razy rekord zmiennej długości wg tabeli §2 z progami `10745` i `10968`. Opcjonalna kontrola: suma bajtów == `mapDataSize`.
4. Jeśli zostały bajty: `"ADDN"`, `"TILE"`, `i32`, `i32`, `X*Y` bajtów.

## Pytania otwarte

- Wyszukiwanie `GenTerrainTransitions[terKind, maskKind, maskType, subType]` i `GetGenTerrainInfoLegacy` (stare ID wygenerowane, rev <= 10745) zależą od tablic generowanych w `gRes.Sprites` (`KM_ResSprites`/`KM_ResTileset`), których nie czytano (limit budżetu). Do osobnego researchu, jeśli chcemy renderować warstwy przejść; same bajty pliku są pewne.
- Czy któraś mapa kampanii ma rewizję <= 10968 lub <= 10745? Do sprawdzenia w teście na prawdziwych danych (czytaj rewizje ze wszystkich 139 map).
- Czy `layersCnt > 3` występuje w danych (Remake nie waliduje)? Nie zweryfikowano.
- Znaczenie pól `x1`, `Qty1`, `Qty2`, `x5`, `Len17` stopki KaM: nieznane także Remake'owi.
- Wartości `TKMTerrainKind` (liczba, kolejność) i `TKMTileMaskKind/Type` nie zostały wypisane; potrzebne tylko do interpretacji `genInfo` i ADDN.
