# Sprite'y przejść terenu: kafel bazowy AND maska, mapowanie `genInfo`

Referencja: `D:\Projekty\kam_remake_ref` (ścieżki `src/...` poniżej są względem niej). Uzupełnia sekcję 4 w [data-formats.md](data-formats.md).
Wszystko poniżej to **Observable** (wynik wizualny i format mapy), o ile nie oznaczono **Internal**.

Konwencja ID: wartości w tabelach `TILE_MASKS_FOR_LAYERS` i `BASE_TERRAIN` są **0-based** (ID kafla). Sprite w `Tileset.rxx` ma indeks o 1 większy
(`KM_ResSprites.pas:1762` `terrainId := BASE_TERRAIN[TK] + 1`, `:1775` `maskId := TILE_MASKS_FOR_LAYERS[...] + 1`).
Maski "4949–4992" z data-formats.md to ID kafla; indeks sprite'a (1-based) to 4950–4993.

## 1. Maska (MaskKind x MaskType x SubType) -> ID kafla maski

Źródło: `src/res/KM_ResTilesetTypes.pas:136-178` (`TILE_MASKS_FOR_LAYERS`), enumy `:15-40`. `-1` = brak maski (pomijane w generowaniu, `KM_ResSprites.pas:1776`).

Rodzaje (`MaskKind`, enum `:40`): 1 Soft1, 2 Soft2, 3 Soft3, 4 Straight, 5 Gradient (0 = None, nie ma masek).
Typy (`MaskType`, enum `:15-34`): 1 2Straight, 2 2Diagonal, 3 2Corner, 4 2Opposite, 5 3Straight, 6 3Opposite, 7 4Square (0 = None).
SubType (`:37`): 0 Main, 1 Extra.

Baza rodzaju `b`: Soft1 = 4949, Soft2 = 4959, Soft3 = 4969, Straight = 4979, Gradient = 4989 (komentarze w tabeli: Softest, Soft, Soft2, Hard, Gradient).
Wzór identyczny dla każdego rodzaju (`:140-178`):

| MaskType | Main | Extra |
|---|---|---|
| 1 2Straight | b | brak |
| 2 2Diagonal | b+1 | brak |
| 3 2Corner | b+2 | brak |
| 4 2Opposite | b+3 | brak |
| 5 3Straight | b+2 | b |
| 6 3Opposite | b+2 | b+3 |
| 7 4Square | b+2 | brak |

Wnioski:
- W sumie tylko 4 unikalne obrazy masek na rodzaj (b..b+3), razem 5 x 4 = 20 masek w zakresie 4949–4952, 4959–4962, 4969–4972, 4979–4982, 4989–4992 (+1 dla indeksu sprite'a). Zakres 4953–4958 itd. nie jest używany przez tę tabelę.
- Typy 5, 6, 7 nie mają własnych obrazów: to aliasy (3Straight = 2Corner + 2Straight jako dwie warstwy Main i Extra, itd.). Liczba warstw na typ: `TILE_MASKS_LAYERS_CNT = (1,2,2,2,2,3,3,4)` dla (None,2Str,2Diag,2Corn,2Opp,3Str,3Opp,4Sq), `KM_ResTilesetTypes.pas:126-127`.
- Wersja podglądu (UI) bierze maskę typu 3 danego rodzaju: `TILE_MASK_KINDS_PREVIEW = (-1,4951,4961,4971,4981,4991)` (`:129-130`, komentarz "+1 here").
- Rotacji bazowej maski brak: generator nie obraca niczego (kod obrotu jest zakomentowany, `KM_ResSprites.pas:1684-1706, 1803, 1835-1837`).
- Zakomentowane warianty Hard2/Hard3 (`:179-194`) nie są używane.

## 2. BASE_TERRAIN (rodzaj terenu -> ID kafla bazowego, 0-based)

`KM_ResTilesetTypes.pas:120-121`; enum `TKMTerrainKind` `:54-85` (30 rodzajów, 0..29). Sprite = ID + 1.

| # | Rodzaj | Kafel | # | Rodzaj | Kafel | # | Rodzaj | Kafel |
|---|---|---|---|---|---|---|---|---|
| 0 | Custom | 0 (nie generuje) | 10 | Dirt | 35 | 20 | GoldMount | 159 |
| 1 | Grass | 0 | 11 | CobbleStone | 215 | 21 | IronMount | 164 |
| 2 | Moss | 8 | 12 | GrassyWater | 48 | 22 | Abyss | 245 |
| 3 | PaleGrass | 17 | 13 | Swamp | 40 | 23 | Gravel | 20 |
| 4 | CoastSand | 32 | 14 | Ice | 44 | 24 | Coal | 155 |
| 5 | GrassSand1 | 26 | 15 | SnowOnGrass | 315 | 25 | Gold | 147 |
| 6 | GrassSand2 | 27 | 16 | SnowOnDirt | 47 | 26 | Iron | 151 |
| 7 | GrassSand3 | 28 | 17 | Snow | 46 | 27 | Water | 192 |
| 8 | Sand | 29 | 18 | DeepSnow | 45 | 28 | FastWater | 209 |
| 9 | GrassDirt | 34 | 19 | Stone | 132 | 29 | Lava | 7 |

Uwaga: `TER_KIND_ORDER` (`:111-118`) to osobna kolejność nakładania warstw w malarzu (GrassyWater -1, Swamp 13, Ice -2, Water -4, FastWater -3), poza zakresem sprite'ów.
Animacja wody w warstwach: render używa `BASE_TERRAIN[TerKind]` do kafla animowanego (`src/render/KM_RenderTerrain.pas:369`).

## 3. Operacja pikselowa

Pętla: `KM_ResSprites.pas:1832-1847`. Rozmiar sprite'a = rozmiar kafla bazowego (32x32), flaga i pivot kopiowane z kafla bazowego (`:1819-1822`).
Piksele to `Cardinal` w układzie `$AABBGGRR` (alfa = najstarszy bajt; potwierdzenie pośrednie: `Foreground shr 24 = 0` jako test alfy, `KM_ResSprites.pas:473`). Dla R w najmłodszym bajcie: **założenie, niezweryfikowane na pliku RXX**.

| Rodzaj maski | `TILE_MASK_KIND_USAGE` (`KM_ResTilesetTypes.pas:132-133`) | maskCol (`KM_ResSprites.pas:1839-1844`) |
|---|---|---|
| Soft1, Soft2, Soft3, Straight | pixel | `$FFFFFF or (mask shl 24)`, czyli RGB = 255, **alfa = kanał R maski** (reszta bajtów maski odrzucona przez przesunięcie) |
| Gradient | alpha | `mask`, cały piksel RGBA maski bez zmian |

Wynik: `RGBA[gen] := maskCol and RGBA[kafel bazowy]` (`:1846`), **bitowe AND** na całym 32-bitowym pikselu, nie mnożenie:
- Maski pikselowe: RGB = RGB kafla bazowego (AND z 255 = bez zmian), alfa = `mask.R AND base.A`. Jeśli kafle bazowe są nieprzezroczyste (alfa 255, **założenie**), alfa = `mask.R`. Alfa jest ciągła (0..255), nie binarna, dla masek miękkich zależy od zawartości obrazu maski (nieczytelne bez binariów).
- Gradient: każdy kanał AND osobno, w tym RGB maski z RGB kafla. Jeśli RGB maski gradientu = 255 (biel), wynik to RGB kafla i alfa = `mask.A`. **Niezweryfikowane**, trzeba sprawdzić piksele maski 4989–4992 czytnikiem C++.
- Kafel bazowy **nie jest obracany** przed maskowaniem, maska też nie (`:1835-1837` zakomentowane). Para (kafel + maska) jest obracana razem dopiero przy rysowaniu, patrz pkt 4.
- Nie ma pre-multiplied alpha ani innej korekty; rysowanie warstw: `glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)` (`src/render/KM_RenderTerrain.pas:724`, "Just in case"; blending włączany w funkcji warstw wyżej, **niezweryfikowane dokładnie**).
- Odpowiednik w shaderze: `rgb = base(tile).rgb; a = isGradient ? mask.a : mask.r; (dla gradientu rgb &= mask.rgb)`.

## 4. genInfo w pliku mapy i rotacja warstwy

### Zapis/odczyt (`src/terrain/KM_TerrainUtils.pas`)

`genInfo` to `Word` (`PackTerrainGenInfo` `:66-72`, `UnpackTerrainGenInfo` `:121-127`):

| Bity | Pole | Zakres użyty |
|---|---|---|
| 15..10 (6) | TerKind | 1..29 (6 bitów daje do 63) |
| 9..8 (2) | SubType | 0..1 (maska `and 3`) |
| 7..4 (4) | MaskKind | 1..5 (do 15) |
| 3..0 (4) | MaskType | 1..4 w zapisie (patrz niżej), 1..7 dozwolone przy odczycie (do 15) |

Zgodne z pytaniem `terKind<<10 | subtype<<8 | maskKind<<4 | maskType`. Zapis zawsze zwraca wartości **kanoniczne** (pierwszy wariant w kolejności generowania dla danego obrazu maski, `KM_ResSprites.pas:1796-1800, 1805-1808, 1825`): maski b, b+1, b+2, b+3 zapisują się jako MaskType 1, 2, 3, 4 z SubType = Main. Typy 5/6/7 i SubType Extra nie pojawiają się w zapisie Remake'a, ale odczyt je akceptuje przez tabelę aliasów (`:1781-1794`, `:1824`).

Layout kafla w mapie (rev > 10745) dla warstw (`KM_TerrainUtils.pas:94-110, 169-211`):
`LayersCnt (u8)`, jeśli > 0: `corners (u8)` (4 pary bitów, właściciel rogu: 0 = baza, n = warstwa n-1; rogi 0..3 od najmłodszych bitów, `:182-185`), `BlendingLvl (u8)` (tylko rev > 10745), a potem dla każdej warstwy: `genInfo (u16)` + `Rotation (u8)`.
Rotacja bazy: `rot mod 4` przy odczycie (`:146, 158`). Rotacja warstw: wczytywana surowo (`:210`), ale użycie sprowadza ją do bitów 0 i 1.

### Rotacja warstwy przy rysowaniu

`GetTileUV` (`src/render/KM_RenderTerrain.pas:233-270`), obrót stosowany do współrzędnych UV całego wygenerowanego sprite'a (czyli kafel + maska razem). Narożniki quada: 1 = (x-1,y-1) lewy górny, 2 = (x-1,y) lewy dolny, 3 = (x,y) prawy dolny, 4 = (x,y-1) prawy górny (`:527-530`). Kolejność UV: `Rot and 1` obraca o 90 stopni, `Rot and 2` dodaje 180.

| Rot | Obrót tekstury (zgodnie z ruchem wskazówek zegara, wywnioskowany z `:243-269`) | Gdzie ląduje lewy górny róg tekstury |
|---|---|---|
| 0 | 0 | lewy górny |
| 1 | 90 | prawy górny |
| 2 | 180 | prawy dolny |
| 3 | 270 | lewy dolny |

Kierunek wywiedziony ręcznie z permutacji `TexO`, zweryfikować na renderze. Obrót warstwy dotyczy też poprawności mapowania rogów (która warstwa "posiada" który róg), ale logika wyboru rogów jest poza zakresem.
`tkCustom` w warstwie przerywa rysowanie warstw dla kafla (`KM_RenderTerrain.pas:713-714`, `Exit`).

### Ścieżka legacy (rev <= 10745)

Wczytanie: `KM_TerrainUtils.pas:194-198`. Dla rev <= 10745 `u16` w pliku to **surowe 0-based ID wygenerowanego sprite'a** (nie genInfo); jest zamieniane na genInfo przez `GetGenTerrainInfoLegacy` = `fGenTerrainToTerKindLegacy[ID + 1 - 4999]` (`KM_ResSprites.pas:1888-1895`), potem normalnie na aktualny sprite przez tabelę przejść (`:208`).

Legacy generator (`GenerateTerrainTransitions(nil, True)`, `:1726-1737, 1760-1767, 1810-1814`): ta sama pętla, ale
- numeracja zaczyna się od `texId = 4999` (1-based) czyli pierwsze zapisane ID = **4998** (0-based),
- pomija `tkSnowOnGrass` (rodzaj 15) i `mkSoft2` (rodzaj 2),
- tylko tablice, bez pikseli.

Wzór (0-based ID z pliku), z deduplikacją z pkt 5 (po 4 unikalne maski na rodzaj):

```
tkIdx = (TK < 15) ? TK - 1 : TK - 2          // TK w 1..29 bez 15 -> 0..27
mkIdx = {Soft1:0, Soft3:1, Straight:2, Gradient:3}
m     = indeks maski 0..3 (maska b+m)
ID    = 4998 + ((tkIdx*4 + mkIdx)*4 + m)      // zakres 4998..5445, 448 wpisów
odwrotnie: m -> (MaskType = m+1, SubType = Main)   // kanoniczne
```

(28 rodzajów x 4 rodzaje masek x 4 maski = 448, wynik wywiedziony z kodu, nie sprawdzony na mapie rev <= 10745.)

## 5. Kolejność i numeracja wygenerowanych sprite'ów

Pętla: `KM_ResSprites.pas:1758-1855`. Kolejność: TK = 1..29 (Grass..Lava) -> MK = 1..5 -> MT = 1..7 -> MST = Main, Extra. Dla każdego `(TK, MK)`:
- deduplikacja po `maskId` (`:1781-1795`): ten sam obraz maski daje ten sam wygenerowany sprite (tylko wskaźnik w tablicy `fGenTerrainTransitions[TK,MK,MT,MST]`),
- unikalne sprite'y powstają w kolejności MT1 Main (maska b), MT2 Main (b+1), MT3 Main (b+2), MT4 Main (b+3); pozostałe 10 kombinacji (MT5..7, Extra) to aliasy.

Numer porządkowy n (0-based) sprite'a: `n = ((TK-1)*5 + (MK-1))*4 + m`, `m` = 0..3 jak wyżej. Razem 29 x 5 x 4 = **580** sprite'ów (alokacja zapasowa 2030 jest później przycinana, `:1744-1747, 1865-1866`).
Stały `Word` w tablicy = `texId - 1` (0-based, `:1824`). `texId` startuje od `Length(RGBA) + 1` (`:1742`). Ponieważ `Allocate(N)` tworzy tablice o długości N+1 (`:577-588`), pierwszy wygenerowany sprite to (1-based) `N+2`, czyli 0-based `N+1`; **indeks `N+1` (1-based) zostaje pusty (luka)**. Wartość N (liczba sprite'ów Tileset.rxx) nie jest znana bez binariów. Dla nowych map liczba nie ma znaczenia, bo plik zawiera genInfo, nie ID. Dla legacy ID są stałe (4998+, pkt 4) i nie zależą od N.
Odwrotna tablica `fGenTerrainToTerKind[texId - start]` trzyma kanoniczne (TK, MK, MT, MST) (`:1825`).

Rozmiary: tablica przejść `[TK 1..29][MK 1..5][MT 1..7][MST 0..1]` Word (`KM_ResSprites.pas:145-150`).

## 6. Implementacja w shaderze (zalecenie, **Internal**)

Do nałożenia warstwy wystarczy: `baseTileId = BASE_TERRAIN[kind]`, `maskSprite = TILE_MASKS_FOR_LAYERS[maskKind][maskType][subType] + 1` (po dedupie 4 obrazy b..b+3 na rodzaj, czyli indeks maski = `(MK-1)*4 + (maska - b)`, 20 pozycji), `rot = layerRot & 3`. Alfa z R (pixel) lub A (Gradient). Brak potrzeby wypiekania 580 sprite'ów.

## Pytania otwarte
1. Zawartość pikseli masek (RGB i alfa kafli bazowych, RGB maski Gradient) wymaga odczytu `Tileset.rxx` czytnikiem C++, bo AND jest bitowy.
2. Układ bajtów `Cardinal` (R w najmłodszym bajcie) wywnioskowany pośrednio (`KM_ResSprites.pas:473`).
3. Kierunek obrotu rotacji (wywiedziony ręcznie), warto sprawdzić na mapie z obróconą warstwą.
4. Liczba sprite'ów N w obecnym `Tileset.rxx` (luka przy `Length(RGBA)+1`), bez wpływu na format map.
5. Wzór legacy nie sprawdzony na prawdziwej mapie rev <= 10745.
