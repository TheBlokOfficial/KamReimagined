# Inwentarz zasobów: co mamy na dysku i skąd czytać (dla ADR-0003)

Formaty `.rxx/.rxa/.dat/.fntx/.libx` opisuje [data-formats.md](data-formats.md), tu ich nie powtarzam. Ścieżki `src/...` wskazują repo KaM Remake. Liczby plików pochodzą z globów katalogów (nic nie uruchamiano). Rozmiary w bajtach nie zostały zmierzone (brak narzędzia), więc są "niezweryfikowane".

Skróty: **R** = `D:\Gry\KaM Remake Beta r16397\` (r16397), **E** = `R\Export\`, **S** = Steam `...\Knights and Merchants Historical Version\`.

## 1. Co istnieje, per kategoria

| Kategoria | R (surowe) | E (eksport użytkownika) | S (oryginał Steam) |
|---|---|---|---|
| Jednostki | `data\sprites\Units.rxx`, `Units_a.rxx`, `Units.rxa`; `data\defines\unit.dat` | `Units.rxx\` 8696 sprite'ów, `Units.rxa\` 63198 (id >= 10000: 53802 klatek interpolowanych), `UnitAnim\` 27,7 tys. plików, `UnitAnimHD\`, `units.dat.csv` | `data\gfx\res\units.rx`, `data\defines\unit.dat`; HD: `hd\data\gfx\res\units.rx`, `hd\data\defines\unit.dat` |
| Budynki | `Houses.rxx/_a.rxx/.rxa`, `houses.dat` | `Houses.rxx\` 1862, `Houses.rxa\` 10173, `HouseAnim(HD)\`, `houses.dat.csv` | `houses.rx`, `houses.dat`; HD: `hd\...\houses.rx`, `houses.dat` |
| Drzewa i obiekty | `Trees.rxx/_a.rxx/.rxa`, `mapelem.dat` | `Trees.rxx\` 251, `Trees.rxa\` 2869, `TreeAnim(HD)\` | `trees.rx`, `mapelem.dat` (+ HD) |
| Teren | `Tileset.rxx` (brak `.rxa`), `tiles.json` | `Tileset.rxx\` ok. 1615: kafle 1-597, maski 4950-4993 (20 szt.), klatki 5001-6030 | brak kafli w `data\gfx\res`; jest `data\defines\pattern.dat` (stare właściwości kafli, niezweryfikowane) |
| GUI | `GUI.rxx/_a/.rxa`, `GUIMain.rxx` | `GUI.rxx\` 382, `GUIMain.rxx\` ok. 75 | `gui.rx`, `guimain.rx`; HD: `gui.rx`, `guih.rx`, `guimain.rx`, `guimainh.rx`, `guigen.rx` + zlokalizowane `res.fre/ger/spa\` |
| Czcionki | `data\gfx\fonts\*.fntx` (8) i `*.<cp>.fnt` (cp 1250/1251/1252/1254/1257) | `Fonts\*.bmp`: tylko atlasy, np. `antiqua0..100.bmp`, bez metryk | `fonts\*.fnt`: adam, antiqua, briefing, font01, game, grey, kmlobby0-4, maina, mainb, mainmapgold, metal, mini, mininum, outline, system, won; HD także `fonts.fre/ger/spa\` |
| Kursory | `data\cursors\cur1.ani`; kursory = sprite'y GUI | brak osobnego | nie ustalono |
| Dźwięki | `data\sfx\sounds.dat`; mowa `data\sfx\speech.<loc>\<jednostka>\<cmd>N.wav` (9 języków: ger, eng, pol, cze, fre, spa, rus, ita, hun); `Sounds\{UI,Chat,Misc,Buildings}` (12 wav) | `SoundsDat\sound_NNN_<sfxEnum>.wav`, 78 plików | `sounds.dat` (+ kopia w `hd\`), mowa jako 4 duże pliki `hd\data\sfx\speech-eng/fre/ger/spa.wav` |
| Muzyka | `Music\` 22 x mp2 (01-22) + 2 x mp3 (23-24) | brak | `data\sfx\songs\track_00..14.sng` (moduły trackera), `hd\data\music\1..15.ogg` |
| Teksty | `data\text\text.<loc>.libx` (28 języków), `data\locales.txt`, `Utils\KM_TextIDs.inc` | brak | `data\misc\text.lib`, `setup.lib`; HD `text.eng/spa/fre`, `setup.*` |
| Mapy | `Maps\` ok. 46, `MapsMP\` 215; każda: `.map`, `.dat`, `.txt`, `.mi`, `*.<loc>.libx`; `Campaigns\` 11 kampanii (`info.cmp`, `images.rxx`) | brak | `data\mission\{mission,dmission,mmission,smission}N.dat` + `dmaps/mmaps/smaps\saveNN.map`, `tutorial.map` (oryginalne misje) |
| Definicje | `data\defines\`: `unit.dat`, `houses.dat`, `mapelem.dat`, `interp.dat`, `tiles.json` | tylko CSV (patrz 3) | `unit.dat`, `houses.dat`, `mapelem.dat`, `pattern.dat` |
| Palety, wideo | `data\gfx\pal0-5.bbm/.lbm`, `MAP.BBM`, `remap*.dat`, 3 x avi | brak | to samo + ok. 12 avi (`data\gfx\video`) i mpg (`hd\data\movies`) |

Uwaga: katalog sprite'ów w R to `data\sprites\` (małe litery). W R **nie ma** `data\gfx\res\*.rx`, więc oryginalne `.rx` istnieją tylko w S.

## 2. Schemat nazewnictwa eksportu

Nazwa pliku to zawsze `<RX#>_<id4>.png` (obraz), `<RX#>_<id4>.txt` (pivot) i opcjonalnie `<RX#>_<id4>a.png` (maska koloru drużyny). `RX#` = Ord+1 (1 Trees, 2 Houses, 3 Units, 4 GUI, 5 GUIMain, 7 Tileset). Kod: `src/res/KM_ResSprites.pas:1121-1143`, `src/res/KM_ResExporter.pas:721-745`.

| Folder | Źródło danych | Układ | Uwagi |
|---|---|---|---|
| `X.rxx\` | `Units.rxx` bez `_a` (`KM_ResExporter.pas:121-124`) | płasko, wg id | id = numer sprite'a z RXX, 1:1 z loaderem |
| `X.rxa\` | atlasy RXA (`:149-161`) | płasko, wg id | id >= 10000 w Units to klatki interpolowane |
| `UnitAnim\` | RXX, bez alfa-cieni (`:365`) | `<Nazwa jednostki>\<uaAkcja>\` oraz `...\Serf\Delivery\<wtTowar>\` i `UnitAnim\Thoughts\` | `:376-398,436,450`. **Bez kierunku i numeru klatki**: 8 kierunków wpada do jednego folderu (np. Serf/uaWalk = id 65-128, czyli 8 x 8) |
| `HouseAnim\` | RXX (`:605`) | `<Nazwa budynku>\ha_<Akcja>\`, zwierzęta: `...\Beast\NN\` | tylko `haWork1..haFlag3` (`:620`), **bez ognia i etapów budowy** |
| `TreeAnim\` | RXX (`:825`) | animowane: `<idObiektu>\`, statyczne: wrzucone płasko do korzenia | `:845-850`, id obiektu = indeks `mapelem.dat` |
| `*AnimHD\` | RXA (`:199,502,764`) | jak wyżej, dodatkowo podfolder kroku (drzewa) | w tym eksporcie **identyczne id jak wersje bez HD**, np. `HouseAnimHD/Bakery/ha_Work2` = `HouseAnim/...`. Interpolacja wraca do klatki bazowej, gdy ustawienie jest wyłączone (`KM_ResInterpolation.pas:93-97`), więc HD nie dodaje obrazów (przyczyna: wniosek, niezweryfikowane) |

**Nazwy folderów** biorą angielski tekst GUI (`resTexts.DefaultTexts[GUITextID]`, `:394,624`), więc budowniczy to `Laborer`, hodowca `Animal breeder`, a nie nazwy enumów. Klucz łączący z CSV i `.dat` to `GUITextID`, nie nazwa. Akcje to `UNIT_ACT_STR` (`src/common/KM_Defaults.pas:740-743`), budynki `HOUSE_ACTION_STR` (`:772-777`, flagsztok = `ha_FlagShtok`).

**TXT**: sama lista liczb, jedna na linię, CRLF, UTF-8 (`KM_ResExporter.pas:733-744`). Przykład `Export\UnitAnim\Serf\uaWalk\3_0081.txt`: `-12, -36, 0, 0, 21, 43`.
- Linie 1-2: `PivotX`, `PivotY` (lewy górny róg względem kotwicy, zwykle ujemne).
- Linie 3-6 tylko dla Units: `SizeNoShadow` L, T, R, B (hitbox bez cienia).
- Pozostałe RX: tylko 2 linie.

**Maski drużyn są eksportowane**, ale w dwóch kodowaniach:
- Ścieżka RXX (`KM_ResSprites.pas:1201-1231`): `a.png` jest nieprzezroczystą bielą/szarością (domy: skala szarości), a w `X.png` piksele maski są **nadpisane** czerwonym gradientem (`:1163-1188`). Nie jest to oryginalny RGBA z RXX.
- Ścieżka RXA (`KM_ResExporter.pas:703-717`): `a.png` to biel z maską w kanale alfa.
- Cienie: `UnitAnim/HouseAnim/TreeAnim` są z RXX bez alfa-cieni, `*HD` i `.rxa` mają alfa-cienie (`Units_a.rxx`).

## 3. Mapowanie semantyczne: co eksport już daje, czego brakuje

**Daje (można użyć jako oracle do testów importera):**
- Sprite -> (jednostka, akcja): `UnitAnim\<Nazwa>\<ua*>`.
- Sprite -> (jednostka, `Delivery`, towar): `Serf\Delivery\wt*`.
- Sprite -> (budynek, akcja) i hodowla zwierząt `Beast\NN`.
- Sprite -> (obiekt mapy) dla animowanych drzew.
- Dźwięki z nazwami `sfx*` (`SoundsDat\sound_001_sfxCornCut.wav`, `KM_ResSound.pas:413-431`).

**Brakuje (i dlatego trzeba surowych `.dat`):**

| Brak | Skąd wziąć |
|---|---|
| Kierunek i numer klatki jednostki, MoveX/MoveY, `Count` | `unit.dat` (`AnimLoop[akcja][8 kierunków]`). Zgadywanie "blok 8 = kierunek" jest **niezweryfikowane**; sprite'y bywają współdzielone (Militia/uaWalk zawiera id 1670-1700, 4040, 4660) |
| Statyczne sprite'y budynków (WoodPic/StonePic, etapy budowy, ogień) | `houses.dat` |
| Obiekty statyczne (pojedyncza klatka) -> id obiektu mapy | `mapelem.dat` (w `TreeAnim` leżą bez id) |
| Zapis kafla -> rodzaj terenu | `tiles.json` (`CornersTerKinds`) i `BASE_TERRAIN` (`src/res/KM_ResTilesetTypes.pas:120`), maski: `:136` |
| Znaczenie sprite'ów GUI | prawie wszystko to literały liczbowe w `src/gui/*`. Nazwane są tylko ikony jednostek (`141+`, `KM_ResUnits.pas:381-388`), budynków (`KM_ResHouses.pas:617`) i kursory (`KM_ResTypes.pas:241`). **Do ręcznego zmapowania** |
| Metryki czcionek | `.fntx` (eksport to same BMP, `KM_ResFonts.pas:574-590`) |
| Głośność i właściwości dźwięków | `sounds.dat` (`ExportCSV` zakomentowany, `KM_ResSound.pas:374`) |

**CSV (niekompletne):**
- `units.dat.csv` (`KM_ResUnits.pas:610-636`): 36 jednostek po enumie (`utSerf`...), tylko statystyki z kolumnami `x4,x7,x9,x10,x11` o nieznanym sensie. Zawiera wartości po łatkach Remake (jeździec ma Speed 40).
- `houses.dat.csv` (`KM_ResHouses.pas:929-984`): separator `;`, **nazwy w lokalnym języku i kodowaniu ANSI** (u nas polskie, plik nie jest UTF-8), plan budowy tylko 4x4, brak HP, rozmiaru, wejść towarów i typu pracownika.

## 4. Rekomendacja: Export czy surowe pliki

Eksport użytkownik może wygenerować ponownie, a surowe pliki w R są zawsze. Kryterium to kompletność i wierność.

| Kategoria | Czytać | Powód |
|---|---|---|
| Jednostki, budynki, drzewa (sprite'y) | **surowe `data\sprites\X.rxx` + `X_a.rxx`** | Eksport ma nadpisane piksele masek, brak kierunku i duplikaty; surowe RXX dają czysty RGBA + maskę + pivot. Nazwy semantyczne generuje importer z `*.dat` |
| Animacje i statystyki | **surowe `.dat`** (`unit/houses/mapelem/interp`) | CSV pomija większość pól |
| Klatki interpolowane | pomijamy (zgodnie z ADR) | Są tylko w `.rxa`, potrzebują `interp.dat` |
| Teren | `Tileset.rxx` (**Export PNG też wystarcza**: kafle 32x32 bez masek drużyn i cieni) + `tiles.json` | Przy tym RX eksport jest bezstratny; semantyka i tak z `tiles.json` |
| GUI, kursory | surowe `GUI.rxx`, `GUIMain.rxx` | Maski kolorów dla id 141-154, 521-550 są poprawne tylko w RXX. Nazwy wymagają ręcznej pracy |
| Czcionki | **surowe `.fntx`** (lub `.fnt` z S) | Eksport = atlasy bez metryk |
| Dźwięki | `sounds.dat` + nazwy z enuma `sfx*`; WAV z `SoundsDat\` jako szybka ścieżka i test | WAV ma już nazwy, ale bez głośności |
| Mowa, `Sounds\`, `Music\` | kopiowanie plików (mp2 wymaga dekodera) | brak eksportu, nie trzeba |
| Teksty, mapy, misje, kampanie | surowe `.libx`, `.map`, `.dat`, `info.cmp` | brak eksportu |

Eksport zostaje jako **zestaw referencyjny do testów** (porównanie sprite'ów, pivotów i przypisań jednostka/akcja) oraz jako szybki prototyp loadera PNG.

## 5. Co daje oryginał (S), a Remake nie ma

- **Wersja HD** (`hd\data\gfx\res\*.rx`, w tym `guih`, `guimainh`, `guigen`, zlokalizowane GUI `res.fre/ger/spa`, osobne `unit/houses/mapelem.dat`): oficjalna grafika w wyższej rozdzielczości, a to nie jest "nowa grafika" w sensie zasad projektu. Nie sprawdzono, czy nagłówek `.rx` jest taki sam jak w Remake i jaki jest rozmiar sprite'ów (**niezweryfikowane**, to pierwsza rzecz do obejrzenia).
- Czcionki `.fnt` spoza zestawu Remake (briefing, kmlobby0-4, maina/mainb, won, system, adam, mininum, font01).
- Muzyka `.sng` (14 modułów) i `.ogg` (15), mowa jako 4 pliki WAV (eng, fre, ger, spa).
- Filmy (`.avi` w `data\gfx\video`, `.mpg` w `hd\data\movies`: intro, misje M1/M2/M5/M6/M20, outro).
- Oryginalne misje i mapy kampanii (`data\mission\`) oraz `pattern.dat` (stare właściwości kafli, do porównania z `tiles.json`).
- Brak w S: kafli terenu (`Tileset` istnieje tylko w R), `.rxx/.rxa`, `tiles.json`, `interp.dat`.

## Pytania otwarte

1. Format i rozdzielczość `hd\...\*.rx` (czy ten sam układ co `.rx` z `KM_ResSpritesEdit:651` i o ile większe sprite'y).
2. Czy `Tileset.rxx` w R ma oryginalne kafle KaM, czy przerysowane (brak oryginału w S).
3. Dlaczego eksport `*AnimHD` nie ma klatek interpolowanych (ustawienie `InterpolatedAnimations`?).
4. Przypisanie kierunku do bloków sprite'ów po odczycie `unit.dat`.
5. Zawartość `data\gfx\text0-3.dat` i `gouraud.dat`, `h2lremap.dat` (nieopisane).
