# KaM Remake: formaty zasobów (referencja dla loaderów)

Wersja referencyjna: commit `c24539f`. Zakres analizy: odczyt kodu i podgląd bajtów kilku plików (nic nie budowano ani nie uruchamiano).
Lokalizacje `Unit:line` wskazują na repo KaM Remake (`src\`).

**Wspólne konwencje**
- Wszystko jest little-endian.
- Enumy Pascala mają 1 bajt (`$Z1`). `Boolean` ma 1 B, `LongBool` 4 B.
- `ReadA` = u16 długości + bajty ANSI. `ReadW` = u16 długości + jednostki UTF-16.
- Markery (`PlaceMarker`/`CheckMarker`) = u16 długości + tekst ANSI (`KM_CommonClasses.pas:1494–1584`).
- „zlib” oznacza surowy strumień zlib (`78 DA`, maksymalny poziom kompresji).
- Ścieżki są względne do katalogu gry.

## 1. Indeks formatów

| Rozszerzenie | Ścieżka | Zawartość | Czytnik |
|---|---|---|---|
| .rx | `data\gfx\res\{Trees,Houses,Units,GUI,GUIMain}.rx` (oryginał) | 8-bit sprite'y z paletą | `KM_ResSpritesEdit:651` (tylko packer) |
| .rxx | `data\Sprites\<RX>.rxx`, `<RX>_a.rxx` (alfa-cienie); `images.rxx` kampanii | 32-bit sprite'y + maska drużyny, zlib | `KM_ResSprites:780` |
| .rxa | `data\Sprites\<RX>.rxa` | gotowe atlasy (+ klatki interpolowane) | `KM_ResSprites:841` |
| .png/.txt | `Modding graphics\`, `Sprites\`, foldery kampanii | nadpisania sprite'ów | `KM_ResSprites:623,1023` |
| .bbm/.lbm | `data\gfx\{pal0,map,setup,setup2}.bbm`, `mapgold.lbm`, `setup.lbm` | palety 256 kolorów | `KM_ResPalettes:98` |
| tiles.json | `data\defines\` (w repo) | właściwości 597 kafli | `KM_ResTileset:756` |
| houses.dat | `data\defines\` (oryginał) | statystyki i animacje budynków | `KM_ResHouses:902` |
| unit.dat | `data\defines\` (oryginał) | statystyki i animacje jednostek, noszenie przez tragarza | `KM_ResUnits:686` |
| mapelem.dat | `data\defines\` (w repo) | obiekty mapy (drzewa itd.) | `KM_ResMapElements:127` |
| interp.dat | `data\defines\` (w repo, 4,6 MB) | ID sprite'ów animacji interpolowanych | `KM_ResInterpolation:47` |
| .map | `Maps\`, `MapsMP\`, `MapsDL\`, `Campaigns\<C>\<C>NN\` | siatka terenu | `KM_Terrain:479`, `KM_TerrainUtils:114`, `KM_Utils:80` |
| .dat (misja) | obok .map | skrypt misji, tekst, opcjonalny XOR | `KM_MissionScript:196,253` |
| .script | obok .map | PascalScript | `KM_ScriptPreProcessor`, `KM_Game:715` |
| .txt (mapa) | obok .map | info klucz/wartość (Author, BigDesc…) | `KM_Maps:1152` |
| .libx | `data\text\text.<loc>.libx`, `<map>.<loc>.libx`, kampanie | lokalizowane teksty | `KM_ResTexts:91` |
| .mi | folder mapy | cache info mapy (generowany) | `KM_Maps:731` |
| info.cmp | `Campaigns\<C>\` | węzły i flagi kampanii | `KM_Campaigns:493` |
| locales.txt | `data\` | tabela języków (codepage, fallback) | `KM_ResLocales` |
| .fntx | `data\gfx\fonts\<font>.fntx` | czcionki Remake, zlib | `KM_ResFonts:296` |
| .fnt | `data\gfx\fonts\<font>.<codepage>.fnt` | czcionki oryginalne | `KM_ResFonts:201` |
| sounds.dat | `data\sfx\` (oryginał) | archiwum WAV efektów | `KM_ResSound` (~313) |
| .wav | `data\sfx\speech.<loc>\…`, `Sounds\…` | mowa, nowe efekty | `KM_ResSound:434–476` |
| muzyka | `Music\*.{mp3,ogg,wav…}` | muzyka | `KM_Music:292` |
| .ani | `data\cursors\cur1.ani` | animowany kursor systemowy | `KM_System:179` |
| .sav/.bas/.rpl/.spt/.sloc | `Saves\`, `SavesMP\` | zapis, zapis bazowy, replay, punkty zapisu, dane lokalne MP | `KM_Game:2042,2251`, `KM_GameInputProcess:1417` |

## 2. Sprite'y

**Typy RX** (`KM_ResTypes:266,321`). Prefiks w nazwach plików nadpisań to `Ord+1`.

| # | RX | Kolory drużyny | Użycie |
|---|---|---|---|
| 1 | Trees | nie | gra |
| 2 | Houses | tak | gra |
| 3 | Units | tak | gra |
| 4 | GUI | tak | menu |
| 5 | GUIMain | nie | menu |
| 6 | Custom | nie | kampania |
| 7 | Tileset | nie | menu |

Indeksy sprite'ów liczymy od 1. Tabele animacji w `.dat` liczą od 0, więc używamy `step+1`.

**Oryginalny .rx** (bez kompresji, `KM_ResSpritesEdit:651`):
- `i32 Count`
- `u8 Flag[Count]`
- dla każdego sprite'a z flagą 1: `u16 W, H`, `i32 PivotX, PivotY`, `u8 pixels[W*H]` (indeksy palety)

**Konwersja .rx → RGBA** (`Expand`, :101):
- Domyślna paleta to `pal0`.
- Houses: 56 sprite'ów etapów budowy (`HOUSES_BUILDING_STAGES`) używa palety `pallin` (liniowa skala szarości).
- GUIMain dobiera paletę per sprite z tabeli `RX_GUIMAIN_PAL[1..40]`.
- Indeks 0 jest przezroczysty.
- Indeksy palety 24..30 tworzą maskę drużyny:
  - wartości maski: 24/30 → 0x60, 25/29 → 0x90, 26/28 → 0xC0, 27 → 0xFF
  - RGB zastępowane przez `FF101010` (indeks < 27) lub `FFFFFFFF`
  - działa tylko dla typów RX z kolorami drużyny i nigdy przy palecie `pallin`
  - Houses: tylko ID > 400; GUI: tylko ID 141–154 i 521–550
- Etapy budowy (`AdjoinHouseMasks`, :403): sprite'y `WoodPal`/`StonePal` stają się maską `WoodPic`/`StonePic` wg wzoru `255 - alpha/steps*255`. Ta maska steruje alpha testem podczas budowy.

**Nagłówek RXX** (`ReadRXZHeader`, :744). Pierwsze 4 bajty rozstrzygają wariant:
- `"RXX1"`: pomiń 32 B metadanych
- `"RXX2"`: u16 długości + tyle bajtów tekstu metadanych
- `78 DA`: format bez nagłówka, czytamy od początku

Po nagłówku cała reszta pliku to jeden strumień zlib.

**Treść RXX** (`LoadFromRXXFile`, :780):
- `i32 Count`
- `u8 Flag[Count]`
- dla każdego sprite'a z flagą 1:
  - `u16 W, H`
  - `i16 PivotX, PivotY`
  - tylko Units: `i16 SizeNoShadow L,T,R,B` (hitbox)
  - `u32 RGBA[W*H]` (w pamięci kolejno bajty R, G, B, A)
  - `u8 HasMask`, a jeśli niezerowe: `u8 Mask[W*H]`

SizeNoShadow jest czytany dla Units niezależnie od wersji nagłówka.

**Treść RXA** (`LoadFromRXAFile`, :841; zapis `SaveToRXAFile`, :717). Nagłówek i zlib jak w RXX.
- Najpierw `i32 Count` i `u8 Flag[Count]`.
- Potem dla każdego sprite'a z flagą 1: `Size`, `Pivot`, `SizeNoShadow` (tylko Units) i `u8 HasMask`. Pikseli tu nie ma.
- Następnie dwie grupy atlasów, najpierw Base, potem Mask. Każda grupa:
  - `i32 atlasCount`
  - dla każdego atlasu:
    - `u16 W, H`
    - `i32 n` i n wpisów `{i32 SpriteID, u16 OriginX, u16 OriginY}`
    - `u8 TexType` (0 = RGB5A1, 1 = RGBA8, 2 = Alpha8)
    - `i32 pixelCount` i `u32 pixels[pixelCount]`
- Atlasy masek zapisują piksel jako `0x00FFFFFF | mask<<24`.
- UV sprite'a = `origin / atlasSize`.

**Pivot** to przesunięcie lewego górnego rogu sprite'a względem punktu zakotwiczenia (zwykle ujemne): pozycja piksela = kotwica + pivot (`KM_ResSpritesEdit:263`).

**Kolejność ładowania** (`LoadSprites`, :2029):
1. `<RX>_a.rxx` przy włączonych alfa-cieniach, w przeciwnym razie `<RX>.rxx`.
2. Nadpisania z `Sprites\`, potem z `Modding graphics\`.
3. Typy RX z gry wolą `.rxa`, gdy alfa-cienie są włączone (:1968).

**Nadpisania PNG** (:623, :1023):
- `<RX#>_<id>.png` to sam sprite.
- Opcjonalny `…m.png` to maska z kanału R.
- Opcjonalny `…a.png` to maska z jasności.
- Opcjonalny `.txt` zawiera pivot (`pivotX`, `pivotY`); dla Units dodatkowo `L T R B`.
- Plik `<RX#>_<id>` bez rozszerzenia usuwa sprite'a.

**Atlasy w runtime** (`MakeGFX_BinPacking`, :1481; `PrepareAtlases`, :1373):
- Pakowanie gilotynowe.
- Wymiary to potęgi dwójki, maksymalnie 2048 albo limit GPU.
- Kafle dostają 1 px paddingu z powielonej krawędzi.
- Każdy typ RX ma osobny przebieg atlasów masek Alpha8.
- Format: RGBA8 przy alfa-cieniach, inaczej RGB5A1 (GUIMain zawsze RGBA8).
- `gGFXData[rt,id]` przechowuje `Tex` (UV bazy) i `Alt` (UV maski: kolor drużyny i postęp budowy).

**Kursory** to sprite'y GUI (`CURSOR_SPRITE_INDEX`, `KM_ResTypes:241`). Pivot kursora wyznacza hotspot.

## 3. Palety
- Plik `.bbm` to IFF, ale kod nie parsuje jego struktury: przechodzi na offset 48 i czyta 768 B trójek RGB (`KM_ResPalettes:98`).
- Brak pliku = fallback do liniowej skali szarości.
- Gra ładuje tylko `pal0` (`KM_Resource:161`). Pozostałe palety służą packerowi i plikom `.fnt`.
- `palbw` (indeks 0 czarny, reszta biała) służy czcionkom alfa.
- W runtime wszystko jest 32-bitowe.

## 4. Teren

**Kafle**:
- Pochodzą z `Tileset.rxx` (RX 7) i mają 32×32 px.
- ID kafla t to sprite t+1; `TILES_CNT = 597`.
- Maski przejść to sprite'y 4949–4992 (`TILE_MASKS_FOR_LAYERS`, `KM_ResTilesetTypes:136`).
- Klatki animacji wody i lawy zaczynają się od ok. 5001.

**Pola `tiles.json`**:
- Wszystkie pola: `ID`, `Walkable`, `Roadable`, `Stone`/`Coal`/`Iron`/`Gold` (ilości), `IronMinable`, `GoldMinable`, `Water`, `HasWater`, `Ice`, `Snow`, `Sand`, `Soil`, `Corn`, `Wine`, `CornersTerKinds[4]` (TL, TR, BR, BL; 30 rodzajów `tkGrass…tkLava`), `AnimLayers[{Frames, Anims[]}]`.
- Klatka animacji = `Anims[(step div Frames) mod n] - 1`.

**Generowane przejścia** (`GenerateTerrainTransitions`, `KM_ResSprites:1683`):
- Przy ładowaniu dla każdej kombinacji TerrainKind × MaskKind (Soft1, Soft2, Soft3, Straight, Gradient) × MaskType (7) × SubType (Main/Extra) powstaje sprite = kafel `BASE_TERRAIN[kind]` AND maska.
- Maski pikselowe biorą alfę z kanału R, Gradient z kanału alfa.
- Nowe sprite'y są dopisywane za tilesetem.
- Istnieje osobna tabela legacy dla map o rev ≤ 10745.

**Render** (`KM_RenderTerrain`):
1. Kafel bazowy z rotacją `Rotation mod 4` (:425).
2. Do 3 warstw (:650). Warstwa należy do wybranych rogów kafla; przy `BlendingLvl > 0` rogi są blendowane.
3. Warstwy animacji.
4. Nakładki (`TILE_OVERLAY_IDS`): Dig1..4 = 249/251/253/255, Road = 254.
5. Płoty, oświetlenie i cienie liczone z wysokości wierzchołków.

**Wysokość**: u8, zakres KaM 0..100 (`HEIGHT_MAX` 150). Przesunięcie na ekranie = height / 33,333. Komórka ma na ekranie 40 px.

**mapelem.dat**: 254 rekordy po 99 B (tablica w kodzie ma 256 pozycji):
- `TKMAnimLoop` (70 B): `i16 Step[30]`, `i16 Count`, `i32 MoveX`, `i32 MoveY`
- 6 × `LongBool`: CuttableTree, DiagonalBlocked, AllBlocked, WineOrCorn, CanGrow, DontPlantNear
- `i8 Stump`
- `LongBool CanBeRemoved`

Nadpisania w kodzie: `KillByRoad` i obiekt 63. Obiekt 255 oznacza brak obiektu.

## 5. Mapy i misje

**Nagłówek .map** (`KM_Utils:80`). Czytamy `i32 X`:
- X ≠ 0: format KaM, dalej `i32 Y`.
- X = 0: format Remake: `ReadW` z rewizją („r15xxx”), `u32 mapDataSize`, `i32 X`, `i32 Y`.
- Maksymalny rozmiar mapy to 256. Ostatni wiersz i kolumna są zapisane, ale nieużywane.

**Kafel KaM** (23 B, kolejność Y potem X):
- `u8 terrain`, `u8 ?`, `u8 height`, `u8 rot` (używać `mod 4`), `u8 ?`, `u8 object`, potem 17 B pomijanych.
- Po siatce stopka: 22 B `{u16; i32 Allocated; i32 ×4}` + `17*Allocated` B. Sprawdzone na `Docs\Dynamic Mapping Tutorial\OER05\OER05.map` (128×128, Allocated = 256).

**Kafel Remake** (zmienna długość):
- `u16 terrain`, `u8 rot`, `u8 height`, `u16 obj`, `u8 isCustom`
- `u8 overlay`, tylko gdy rev > 10968
- `u8 layersCnt`; jeśli > 0:
  - `u8 corners` (2 bity na róg = indeks warstwy, 0 = baza)
  - `u8 blending`, tylko gdy rev > 10745
  - dla każdej warstwy: `u16 genInfo` + `u8 rot`
- genInfo = terKind<<10 | subtype<<8 | maskKind<<4 | maskType. Przy rev ≤ 10745 zamiast tego jest surowe ID wygenerowanego terenu.

**Chunk edytora** (oba formaty, opcjonalny, `KM_TerrainPainter:2087`): `"ADDN" "TILE" i32 size i32 0`, potem X*Y bajtów TerKind.

**Misja .dat** (`KM_MissionScript:196`):
- Dekodowanie:
  - Jeśli mniej niż 20% bajtów należy do zbioru {tab, CR, LF, '0'–'9', spacja, '!'}, każdy bajt XOR-ujemy z 239 (0xEF).
  - Potem białe znaki zamieniamy na spacje i zwijamy ich ciągi.
- Komendy mają postać `!COMMAND p1 p2 …` (do 6 parametrów całkowitych; pierwszy może być tekstem, np. nazwa pliku w `SET_MAP`).
- Lista komend: `COMMANDVALUES` (:83). Przykłady: `SET_MAP`, `SET_MAX_PLAYER`, `SET_CURR_PLAYER`, `SET_HUMAN_PLAYER`, `SET_HOUSE`, `SET_UNIT`, `SET_STREET`, `SET_FIELD`, `SET_STOCK`, `ADD_WARE`, `SET_GROUP`, `SET_AI_*`, `ADD_GOAL`.
- Współrzędne są liczone od 0 (gra dodaje 1).
- Tabele ID:
  - `HOUSE_ID_TO_TYPE` (`KM_ResHouses:193`)
  - `UNIT_OLD_ID_TO_TYPE` (`KM_ResUnits:128`, używana przez SET_UNIT)
  - `UNIT_ID_TO_TYPE` (:146)
  - `WARE_ID_TO_TYPE` (`KM_ResWares:60`)
- Wykonanie: `KM_MissionScript_Standard` (~200).
- Teren zawsze pochodzi z .map o tej samej nazwie bazowej co misja, niezależnie od `SET_MAP`.

**Pozostałe pliki mapy**:
- **Map .txt**: UTF-8 (fallback ANSI), na przemian linia z kluczem i linia z wartością.
- **.mi**: cache, ignorujemy.
- **Minimapa**: liczona w runtime ze średnich kolorów kafli, obiektów i jednostek (bez osobnego pliku).

**Kampanie**:
- Pliki misji: `Campaigns\<C>\<ID>NN\<ID>NN.dat`.
- `info.cmp`: 3-znakowe ID, liczba map, a dla każdej mapy `Flag`, `NodeCount`, `Nodes[]`, `TextPos`.
- `images.rxx` zawiera grafiki mapy kampanii (RX Custom).

## 6. Definicje gry

**houses.dat** (`KM_ResHouses:902`):
- Na początku `TKMAnimLoop beast[2][5][3]` (2100 B; świnie i konie).
- Potem 29 rekordów × 1688 B (`TKMHouseSpecLegacy`, :23), mapowanych przez `HOUSE_ID_TO_TYPE` (slot 26 jest nieużywany).
- Pola rekordu, po kolei:
  - `i16` StonePic, WoodPic, WoodPal, StonePal
  - `i16 SupplyIn[4][5]`, `SupplyOut[4][5]`
  - `AnimLoop Anim[19]` (Work1–5, Smoke, Flagpole, Idle, Flag1–3, Fire1–8)
  - `u16` WoodPicSteps, StonePicSteps
  - `i16 a1`
  - `i8` EntranceOffsetX/Y/Xpx/Ypx
  - `i8 BuildArea[10][10]`
  - `u8` WoodCost, StoneCost
  - `{i32,i32} BuildSupply[2][6]`
  - `i16` a5, SizeArea
  - `i8` SizeX, SizeY, sx2, sy2
  - `i16` WorkerWork, WorkerRest
  - `i8` WareInput[4], WareOutput[4], ResProductionX
  - `i16` MaxHealth, Sight
  - `i8 WorkerType`
  - `i8 Foot1[12]`, `i16 Foot2[12]`
- Marketplace jest w całości zahardkodowany (:806).
- Z tabeli `HOUSE_DAT_X` pochodzą: plan, wejścia i wyjścia, ikony, drzewo odblokowań oraz „needs orders”.

**unit.dat** (`KM_ResUnits:686`):
- Na początku `AnimLoop SerfCarry[28 towarów][8 kierunków]` (15680 B).
- Potem 41 rekordów × 7898 B:
  - 22 B statystyk: `i16` HP, Attack, AttackHorse, x4, Defence, Speed, x7, Sight; `i8` x9, x10; `i16` CanWalkOut, x11
  - `AnimLoop[14 akcji][8 kierunków]` (akcje od uaWalk do uaUnknown; kierunki N, NE, E, SE, S, SW, W, NW)
  - `i16 sprite2[18]`
- `UNIT_ID_TO_TYPE` pomija sloty machin oblężniczych.
- Prędkość = wartość / 240 (domyślna prędkość konnych jest łatana na 40).
- Koszty wojska (`TH_TROOP_COST`) są zahardkodowane.

**Zahardkodowane albo należące do Remake'a**:
- definicje towarów i ceny rynkowe (`KM_ResWares`)
- `tiles.json`
- tabele wycinki (`KM_ResMapElements:61`)
- mapowania dźwięków

**interp.dat**:
- Tablice występują po markerach w kolejności: `UnitAction`, `SerfCarry `, `UnitThoughts  `, `Trees `, `Houses`, `Beasts` (spacje na końcu są częścią markerów).
- Każdy wpis to `i32 [30 kroków][8 podkroków]`; wymiary wynikają z zakresów enumów (`KM_ResInterpolation:12–18`).
- Wartości to ID sprite'ów w `.rxa`.

**CRC**: Adler32 z houses.dat, unit.dat, mapelem.dat i tilesetu służy do sprawdzania zgodności MP i zapisów.

## 7. Dźwięki, muzyka, czcionki, teksty

**sounds.dat**:
- `u16 ?`, `u16 Count`
- `i32 WAVSize[Count]`, `i16 tab2[Count]`
- dla każdego dźwięku: `i32 flag`; jeśli rozmiar > 0, to 44 B nagłówka RIFF/WAV + PCM + stopka o długości `size - 44 - dataSize`
- dalej `i32 n` (400), `i32 ×3`, `i32 entrySize` (26), po czym n właściwości: `i32 SampleRate`, `i32 Volume`, `u16 ×8`, `u16 Id`
- Indeks dźwięku = `Ord(TKMSoundEffectOriginal)`. Sample rate bierzemy z właściwości o `Id = index - 1`.

**Mowa**:
- Ścieżka: `data\sfx\speech.<loc>\<folder>\<cmd><N>.wav`.
- Foldery: militia, axeman, swordman, bowman, crossbowman, lanceman, pikeman, cavalry, knights, barbarian, rebel, rogue, warrior, vagabond.
- Komendy: select, eat, left, right, halve, join, halt, send, attack, format, death, battle, storm.
- Powiadomienia: `citiz|town|units` + 2 cyfry.
- `count.dat` to cache.

**Pozostałe dźwięki**:
- Nowe efekty Remake'a leżą w `Sounds\{UI,Chat,Misc,Buildings}\*.wav`.
- Muzyka to wszystkie pliki w `Music\` (mp3, mp2, mp1, wav, ogg).

**.fntx** (zlib na całym pliku):
- `"FNTX"`
- `i16` BaseHeight, WordSpacing, CharSpacing
- `u8 LineSpacing`
- `u8 Used[65536]`
- dla każdego użytego znaku 24 B: `u16 W`, `u16 H`, `i16 YOffset`, `u16 AtlasId`, `f32 u1, v1, u2, v2`
- `u8 AtlasCount`, `u16 TexW`, `u16 TexH`
- `AtlasCount × TexW*TexH` pikseli RGBA
- Czcionki: antiqua, game, grey, metal, mini, outline, arial, consolas8. „game” i „mini” są Alpha8.

**.fnt** (oryginał):
- `i16` BaseHeight, WordSpacing, CharSpacing, ?
- `Used[256]` (albo 65000 pozycji, gdy plik ma więcej niż 65000 B)
- dla każdego znaku: `u16 W`, `u16 H`, `u16 ?`, `u16 ?`, `i16 YOffset`, `u16 ?`, potem `W*H` indeksów palety
- Codepage jest zapisany w nazwie pliku.

**.libx**:
- Linie w formacie `id:text`; `\n` oznacza nową linię, `\\` backslash. Maksymalne id to 2048.
- Kodowanie: ANSI w codepage'u języka, wziętym z `locales.txt` (kolumny: code, title, codepage, fullFonts, flagSprite, fallback, credits).
- Kolejność ładowania: eng → fallback → język użytkownika (każdy kolejny nadpisuje poprzedni).

## 8. Zapisy i replaye

**.sav** (`KM_Game:2251`, `KM_CommonClasses:496,533`):
- `u8 compressed = 1`
- `Marker "Header"` + `u8 0` + `u32 size` + nagłówek
- `Marker "BodyCompressed"` + `u8 1` + `u32 size` + treść w zlib
- Nagłówek zaczyna się od `A"KaM_GameInfo"` i `A"<GAME_REVISION>"`, dalej DATCRC, CRC mapy, tytuł, tick, timestamp, tryb, rozmiar mapy, gracze i info mapy (`KM_GameInfo:183`).
- Treść to surowa serializacja wszystkich obiektów.

**.bas**: zapis z ticku 0.

**.rpl**: `Marker "GIPCompressed"` + zlib z rewizją, licznikiem i surową tablicą komend (`KM_GameInputProcess:1417`).

**Zgodność**: zapisy i replaye działają tylko w tej samej rewizji Remake'a. **Nie wspieramy ich**, są wyłącznie referencją.

## 9. Narzędzia w `Utils\`

| Narzędzie | Rola |
|---|---|
| RXXPacker | .rx + PNG → .rxx / _a.rxx / .rxa. Pokazuje pełny pipeline obróbki budynków i jednostek. |
| RXXEditor | Podgląd i edycja RXX. |
| FontX Generator/Collator/Editor | .fnt / TTF → .fntx. |
| LIB Opener/Decoder | Oryginalne `.lib`: `u16 count, u16, u16`, `i16 offsets[count]` (-1 = brak), stringi zakończone NUL → .libx. |
| TileEditor, TileResampler | Narzędzia tilesetu. |
| AnimInterp | Generuje klatki interpolowane i interp.dat. |
| MapUtil, Campaign builder, ScriptValidator | Mapy, kampanie, skrypty. |
| HousePreview, uniteditor | Podgląd houses.dat / unit.dat. |

## Czego nie ma w repo (pochodzi z instalacji)
`data\gfx\res\*.rx`, `data\Sprites\*.rxx/.rxa` (w tym Tileset), `data\gfx\*.bbm`, `data\defines\houses.dat` i `unit.dat`,
`data\sfx\sounds.dat` i `speech.*`, `Music\`.

## Rekomendowany zakres loaderów dla Reimagined
- **Ładujemy**:
  - sprite'y: `.rxx` (lub `.rxa`, jeśli chcemy gotowych atlasów)
  - definicje: `tiles.json`, `mapelem.dat`, `houses.dat`, `unit.dat`, `interp.dat`
  - czcionki i teksty: `.fntx`, `.libx`
  - dźwięki: `sounds.dat`
  - mapy i misje: oba warianty `.map` oraz misyjny `.dat`
- **Opcjonalnie** `.rx` + `.bbm`, jeśli chcemy działać na samej oryginalnej instalacji.
- **Wartości zahardkodowane w Remake** (`HOUSE_DAT_X`, towary, `PatchUnitSpec`, koszty wojska) przenosimy do naszych plików definicji.
