# Zasoby z samej oryginalnej instalacji KaM: co się da, czego nie

Skróty: **Orig** = oryginalna instalacja KaM TPR (nie ma jej na dysku, więc wszystko poniżej o jej zawartości pochodzi z kodu Remake'a i z [asset-inventory.md](asset-inventory.md), kolumna S = Steam "Historical Version"). Ścieżki `src/...`, `Utils/...` = `D:\Projekty\kam_remake_ref`. Nic nie uruchamiano ani nie odczytano z binariów. Zawartość GOG/TPR-płyta: **unverified** (brak źródeł w repo).

## Wniosek (skrót)
Wiernie z samego Orig da się odtworzyć: sprite'y gry (Trees/Houses/Units/GUI/GUIMain) z `data\gfx\res\*.rx`, wszystkie przekształcenia RXXPacker oprócz sprite'ów dorysowanych przez Remake'a, definicje `.dat`, dźwięki, teksty, misje i kampanie TPR. **Nie da się** bez nowej pracy: kafle terenu id >= 256 i maski przejść (Remake), śnieg na domach (29 sprite'ów), animacje wody/lawy z `tiles.json`, interpolowane klatki `.rxa`. Dla tych pozycji decyzja produktowa (D3) i prawna: patrz §3. **Observable** = wygląd i zasady; reszta **Internal**.

## 1. Co jest w Orig, per kategoria

| Kategoria | Orig (dowód) | Identyczne z Remake? |
|---|---|---|
| Grafika sprite | `data\gfx\res\{trees,houses,units,gui,guimain}.rx` + 8-bit paleta; RXXPacker wymaga ich z `KaM\data\gfx\res\` (`Utils/RXXPacker/KM_RXXPacker.pas:86-89`), instalator Remake'a sprawdza `data\gfx\res\gui.rx` (`Installer/InstallerUpdate.iss:43`) | Remake **nie** dostarcza `.rx`; `.rxx` to przetworzone `.rx` + dodatki (§2) |
| Palety | `data\gfx\pal0.bbm` (+`map.bbm`, `setup.bbm`, `setup2.bbm`), `pallin` budowana w kodzie (`src/res/KM_ResPalettes.pas:53-56`) | te same pliki leżą w instalacji Remake'a (asset-inventory §1) |
| Kafle terenu | `Resource\Tiles1.tga` (`InstallerUpdate.iss:44`), 256 kafli (16x16) (**unverified**: liczba z układu pliku i `MIRROR_TILES_INIT_FROM = 256`, `src/res/KM_ResTileset.pas:245`); `data\defines\pattern.dat` (S) | Remake pakuje do `Tileset.rxx` z PNG, nie z `.rx` (`KM_RXXPacker.pas:88,107-115`) |
| Definicje | `houses.dat`, `unit.dat`, `mapelem.dat`, `pattern.dat` w `data\defines` (`InstallerUpdate.iss:42`, S) | Remake wczytuje je z `data\defines` i **łata w pamięci tylko jeśli wartości są oryginalne** (`src/res/KM_ResUnits.pas:566-598`; `src/res/KM_ResHouses.pas` + [sprites-houses.md §5.2](sprites-houses.md)). Czyli plik = oryginał, zmiany są w kodzie. Bajtowa zgodność: **unverified** |
| Mapy, misje | `data\mission\{mission,dmission,mmission,smission}N.dat` + `*maps\saveNN.map`, `tutorial.map` (S; `src/mission/KM_MissionScript_Standard.pas:905` zna `data\mission\smaps\`) | **Nie**. Remake ma własne kampanie w `Campaigns\`: "fixes for original TPR and TSK campaigns" (`Changelog.txt:1786`), usunięte poziomy trudności (`:137`), mapy w formacie z chunkiem ADDN |
| Dźwięki | `data\sfx\sounds.dat` (`InstallerUpdate.iss:45`, `src/res/KM_ResSound.pas:319`) | zgodny format; mowa jednostek: Remake czyta `speech.<loc>\<jednostka>\*.wav` (`KM_ResSound.pas:151-154`), w S mowa to 4 duże WAV (asset-inventory §1), **unverified** czy oryginał TPR (nie HD) ma to samo |
| Muzyka | S: `data\sfx\songs\track_NN.sng` (moduły), HD: `.ogg` | Remake: `Music\*.mp2/mp3`, **inne pliki**. Muzyki Remake'a nie można zakładać |
| Czcionki | `data\gfx\fonts\*.fnt` (S); Remake czyta `.fnt` (`KM_ResFonts.pas:201`) i własne `.fntx` (`:296`) | `.fntx` = Remake (8 szt., cp1250-1257); `.fnt` oryginalne mają inny zestaw znaków (tylko cp oryginału) |
| Teksty | `data\misc\text.lib`, `setup.lib` (S) | Remake: `text.<loc>.libx` (28 języków), **nowy format i nowe wpisy**. Z Orig tylko języki oryginału |
| Wideo, kursory | `.avi`; kursory w sprite'ach GUI | Remake: `cur1.ani`, 3 avi |

## 2. Co dokłada lub przetwarza Remake

### 2a. Przekształcenia algorytmiczne (RXXPacker). Odtwarzalne z samych `.rx` + palet: **tak, wszystkie**

| Przekształcenie | Rule / źródło | Z samego Orig? |
|---|---|---|
| Paleta -> RGBA | indeks `L` -> `Palette.Color32(L)`; paleta `pal0` domyślnie, `GUIMain` wg `RX_GUIMAIN_PAL` (`src/res/KM_ResSpritesEdit.pas:127-169`) | tak |
| Maska drużyny | indeksy 24..30 -> szary FLAG_COLOR_DARK (<27) / LITE, maska 0x60,0x90,0xC0,0xFF,0xC0,0x90,0x60; tylko Houses id > 400, Units, GUI id 141-154 i 521-550 (`:146-167`) | tak |
| Maska budowy domu | z sprite'a Pal (paleta `pallin`, 56 id `:105-107`): `mask = 255 - round(v/Steps*255)`, potem rozrost o 1 px (`:403-478`); [sprites-houses.md §4.1](sprites-houses.md) | tak |
| Miękkie cienie `_a` | `SoftenShadowsRange`: cień = czarne piksele, blur 2 px, alfa max 150/255; `ssOnlyShadow` dla Trees/Houses/Units, `ssWhole` dla dymu (houses 889-892), ognia (1615-1638), dymków (units 6251-6322), animacji śmierci (`src/res/KM_ResSprites.pas:309-348`, `KM_RXXPacker.pas:148-224`); algorytm w `src/utils/algorithms/KM_SoftShadows.pas`, [map-objects-render.md §4](map-objects-render.md) | tak (port ok. 300 linii) |
| Trim, hitbox | `TrimSprites` (przycina puste brzegi, zmienia size/pivot, bez zmiany obrazu); `DetermineImagesObjectSizeAll` tylko Units (`KM_RXXPacker.pas:104,131-135`) | tak |
| Usunięcie cieni | `RemoveMarketWaresShadows` (towary rynku), `RemoveSnowHouseShadows` (`KM_ResSprites.pas:437-456,555-570`) | rynek tak; śnieg dotyczy sprite'ów Remake'a |
| Przejścia terenu | kafel bazowy AND maska, generowane przy starcie (`KM_ResSprites.pas:1683+`, [terrain-mask-sprites.md](terrain-mask-sprites.md)) | algorytm tak, **maski nie** (2b) |
| Klatki interpolowane `.rxa` (id >= 10000 w Units) | PNG z `SpriteInterp`, doklejane (`KM_RXXPacker.pas:201-223`) | **nie** (obrazy Remake'a, opcjonalne) |

### 2b. Grafika narysowana przez autorów Remake'a (zakresy id, 1-based sprite)

| Pozycja | Zakres | Dowód |
|---|---|---|
| Śnieg na domach | Houses 2051-2079 (29 szt.) | [sprites-houses.md §4.4](sprites-houses.md) |
| Maski przejść terenu | Tileset 4950-4993, używane 20 (4949-4952, 4959-4962, 4969-4972, 4979-4982, 4989-4992 w 0-based) | [terrain-mask-sprites.md §1](terrain-mask-sprites.md) |
| Nowe kafle terenu | Tileset id >= 257 do 597 (341 szt.), m.in. ~50 przejść od kamienia, kafle węgla/żelaza, ~40 przejść gór (`Changelog.txt:1676,1300`) | `KM_ResTilesetTypes.pas:8`; granica 256 **unverified** |
| Klatki animacji wody/lawy | Tileset ok. 5001-6030 | [data-formats.md §4](data-formats.md); pochodzenie **unverified** |
| Klatki interpolowane | Units/Houses/Trees id >= 10000 (`.rxa`, 63198+10173+2869 w eksporcie) | asset-inventory §1 |
| Ikony/UI | zakresy GUI > oryginalna liczba sprite'ów (źródło `SpriteResource\` poza repo, `RXXPackerForm.pas:185`): **nie ustalono** bez porównania liczby wpisów `gui.rx` | **unverified**; do zmierzenia z Orig |

### 2c. Dane tylko Remake'a
`tiles.json` (597 kafli: `CornersTerKinds`, `AnimLayers`, zasoby), chunk `ADDN/TILE` w mapach ([terrain-addn-conversion.md](terrain-addn-conversion.md)), `interp.dat`, 11 kampanii i setki map (`Campaigns\`, `Maps\`, `MapsMP\`), 28 `.libx`, `.fntx`.

## 3. Potrzeba i alternatywa

| Pozycja | Potrzebna? | Alternatywa |
|---|---|---|
| Wszystko z 2a oprócz przejść i interp. | tak | własny importer `.rx` + paleta (nowy kod, ok. 1-2 tyg.: czytnik `.rx`, dekoder palety, maski, port soft shadows) |
| Śnieg domów (2051-2079) | nie (zimowy wariant to rozszerzenie) | pominąć; D3 jeśli ma wrócić (nowa grafika zakazana w CLAUDE.md) |
| Maski przejść (20) | tak, jeśli chcemy przejścia autotile | wygenerować algorytmicznie (gradient/szum) = **odstępstwo wyglądu (D3)**; albo użyć gotowych kafli przejść z Orig (256 kafli już je zawiera) i nie generować |
| Kafle 257-597 | tylko dla map Remake'a | pominąć; kampanie TPR używają kafli < 256 (**unverified**) |
| Animacja wody/lawy | tak (wygląd) | własna tabela klatek z faktów (kafle wody z Orig 256), ewentualnie D3 |
| `tiles.json` | fakty o kaflach (chodliwość, zasoby, rodzaje rogów) | własny plik danych dla 0-255, wypełniony z `pattern.dat` + weryfikacja względem `tiles.json`; to fakty, ale **kwestia prawna** (autorstwo tablicy) do decyzji właściciela |
| ADDN w mapach | nie dla map Orig | konwersja `GenerateAddnData` przy imporcie ([terrain-addn-conversion.md §5, "useKaMFormat"]) |
| Mapy/kampanie Remake'a | nie (poza zakresem importu z Orig) | misje TPR z `data\mission\`; poprawki Remake'a (`Changelog.txt:1786`) pominąć lub opisać własnym plikiem |
| `.libx`, `.fntx` Remake'a | nie | `text.lib` + `.fnt` z Orig; tylko języki oryginału |
| Interpolacja `.rxa` | nie (opcjonalna) | pominąć (zgodnie z ADR-0003: asset-inventory §4) |

**Praca (szacunek, unverified):** importer sprite'ów i palet z `.rx` (M), soft shadows (S), `Tiles1.tga` + własny `tiles.json` 0-255 (M), parser `pattern.dat`/`text.lib`/`.fnt`/`sounds.dat` (M), misje `.dat` TPR (M, parser jest w [data-formats.md](data-formats.md)). Największe ryzyko: brak oryginalnej instalacji na dysku do weryfikacji nagłówków `.rx` i liczby kafli.

## 4. Licencja
`LICENSE.txt` w repo to czysty GNU AGPL v3 (bez dodatkowych klauzul), więc kod Remake'a wolno używać i zmieniać pod AGPL (kopia kodu do naszej gry narzuca AGPL na całość i udostępnienie źródeł); grafika dodana przez autorów (`SpriteResource\`) nie leży w tym repo, jej licencja nie jest w nim wskazana (**unverified**, traktować jako nieobjętą), a instalator wymaga posiadania licencjonowanej kopii oryginału (`Installer/License.eng.txt:7`). Nie jest to porada prawna.

## 5. Pytania otwarte
1. Liczba i układ `Tiles1.tga` oraz czy tile id < 256 w `tiles.json` = oryginalne kafle (wymaga Orig).
2. Liczba wpisów w oryginalnym `gui.rx` i `units.rx` względem Remake'a (zakresy dorysowane).
3. Czy Orig TPR ma mowę jednostek jako pliki WAV w tej samej strukturze.
4. Pochodzenie klatek Tileset 5001-6030 (Remake czy przestawione kafle Orig).
5. Bajtowa zgodność `unit.dat`/`houses.dat`/`mapelem.dat` z Orig (CRC).
