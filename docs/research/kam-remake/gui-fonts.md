# Czcionki GUI: ładowanie i rysowanie tekstu (KaM Remake r16397)

Zakres: formaty `.fnt`/`.fntx`, lista czcionek, reguły rysowania tekstu, skalowanie. Ścieżki `src/...` wskazują repo Remake'a (`D:\Projekty\kam_remake_ref`, `c24539f`). Pliki binarne z instalacji (`D:\Gry\KaM Remake Beta r16397\data\gfx\fonts`) nie były czytane: układ pochodzi z kodu czytającego i piszącego (brak powłoki, rozmiary plików niezmierzone). Wpisy w sekcji `KaM Remake Beta r_____` changelogu (`Changelog.txt:17-21`) nie dotyczą czcionek ani tekstu: **zachowanie r16397 = zachowanie checkoutu** dla wszystkiego poniżej.

Znaczniki: **Observable** = widoczne dla gracza; **Internal** = jak robi to Remake (kontekst, nie specyfikacja).

## 1. Formaty plików

### 1.1 Co gra faktycznie ładuje

| Ustalenie | Znacznik | Źródło |
|---|---|---|
| Gra w r16397 ładuje **wyłącznie `.fntx`**: dla każdej z 8 wartości `TKMFont` wczytuje `data\gfx\fonts\<nazwa>.fntx`. Ani `.fnt`, ani `pal0.bbm` nie biorą udziału w ładowaniu czcionek w grze. | Internal | `src/res/KM_ResFonts.pas:561-567` |
| `TKMFontSpec.LoadFont` (czytnik `.fnt`) jest wołany tylko z narzędzi: `Utils/FontX Collator` (scala `.fnt` kilku codepage'ów w jeden `.fntx`). | Internal | `Utils/FontX Collator/KM_FontCollator.pas:72-77`; grep `LoadFont(` w repo |
| Nazwy plików: `antiqua, game, grey, metal, mini, outline, arial, consolas8` (+`.fntx`). `arial` i `consolas8` to czcionki Remake'a (czat MP, nakładka debug), nie oryginalne. | Internal | `KM_ResFonts.pas:27-40` |
| Wybór codepage'u: **brak wyboru w grze**. `.fntx` ma `fCodepage=0`, `fIsUnicode=True`, indeksy znaków to kody UTF-16 (`Used[0..65535]`). Codepage istnieje tylko w nazwie `.fnt` (`<font>.<cp>.fnt`, cp: 1250/1251/1252/1254/1257 w instalacji) i jest używany przez Collator do tłumaczenia bajtu na `WideChar` (`MultiByteToWideChar`, kolejność plików wejściowych = pierwszeństwo, duplikaty pomijane). | Internal | `KM_ResFonts.pas:313-315`, `KM_ResFontsEdit.pas:296-304` |
| Tryb `fllMinimal` ładuje tylko atlas 0 i znaki z `AtlasId = 0`; `fllFull` wszystkie atlasy. Dla angielskiego wystarczy minimalny. | Internal | `KM_ResFonts.pas:331-336` |

### 1.2 `.fnt` (format oryginalnej gry; porządek wg czytnika)

Liczby little-endian. Rozmiar > 65000 B oznacza wariant Unicode (65000 pozycji `Used`, atlas 1024x512); nie ma flagi w pliku. Instalacja zawiera warianty `<font>.<cp>.fnt` (5 codepage'ów x 6 czcionek: antiqua, game, grey, metal, mini, outline).

| Offset | Typ | Pole | Uwagi |
|---|---|---|---|
| 0 | i16 | BaseHeight | wysokość linii bez odstępu |
| 2 | i16 | WordSpacing | szerokość spacji (znak 32) |
| 4 | i16 | CharSpacing | dodawany po każdym znaku, może być ujemny |
| 6 | i16 | nieznane | zachowywane przy zapisie (`fUnknown`), nie używane |
| 8 | u8[256] (albo [65000]) | Used | 0 = brak znaku |
| 8+256 | rekordy | po jednym na każdy `Used<>0` w kolejności indeksu | 12 B nagłówka + `W*H` B pikseli |

Nagłówek glifu (12 B): `u16 W` (0), `u16 H` (2), `u16` nieznane/`AtlasId` w narzędziach (4), `u16` nieznane (6), `i16 YOffset` (8), `u16` nieznane (10). Zaraz po nim `W*H` bajtów, wiersz po wierszu od lewej-góry, **indeks palety 8-bit** (bez kompresji, bez dopełnienia). `W*H = 0` to wyjątek ("Font data damaged").
Źródło: `KM_ResFonts.pas:201-258`; zapis `KM_ResFontsEdit.pas:547-581` potwierdza kolejność pól. **Internal**.

Użycie palety (tylko przy konwersji `.fnt` -> RGBA): `pal0` -> `pal0.bbm`; `palbw` -> wygenerowana (indeks 0 = (0,0,0,A=0), pozostałe = (255,255,255,A=255)). Indeks 0 zawsze przezroczysty (alfa 0), reszta alfa 255. Plik `.bbm`: 768 B trójek RGB od offsetu 48. **Internal**.
Źródło: `KM_ResPalettes.pas:64-71,75-81,98-111`, `KM_ResFonts.pas:170-179` (`FONT_INFO`), `:532-548` (`GuessPalette` dobiera paletę po nazwie pliku; domyślnie `palmap`).

### 1.3 `.fntx` (format Remake'a; zlib na całym pliku)

Czytnik używa `TDecompressionStream` (nagłówek zlib), zapis `TCompressionStream`. **Internal**.

| Pole | Typ | Uwagi |
|---|---|---|
| Magic | `"FNTX"` | `Assert(head = 'FNTX')` |
| BaseHeight, WordSpacing, CharSpacing | i16 x3 | jak w `.fnt` |
| LineSpacing | u8 | w `.fnt` brak; Collator kopiuje z `fonts[0]` (które = 5 z `FONT_INTERLINE`, `KM_ResFonts.pas:204,235`) |
| Used | u8[65536] | indeks = kod UTF-16 |
| Rekordy glifów | 24 B x liczba `Used<>0`, w kolejności indeksu | `u16 W, u16 H, i16 YOffset, u16 AtlasId, f32 u1, v1, u2, v2` (packed `TKMLetter`, `:65-71`) |
| AtlasCount | u8 | |
| TexW, TexH | u16 x2 | wspólne dla wszystkich atlasów |
| Atlasy | `AtlasCount x TexW*TexH x 4 B` | bajty R,G,B,A (kolejność z `Color32`: R w najniższym bajcie); wprost RGBA, **bez palety** |

Źródło: `KM_ResFonts.pas:296-348`, zapis `KM_ResFontsEdit.pas:585-614`. UV w rekordzie są ułamkami atlasu: `u1=pX/TexW`, `u2=(pX+W)/TexW` (bez wewnętrznego marginesu, `INS=0`, `KM_ResFontsEdit.pas:343-346`); komórki w atlasie dzieli odstęp `fTexPadding` (`:348`).

### 1.4 Które czcionki są oryginalne

| Źródło | Status | Dowód |
|---|---|---|
| `.fnt` (antiqua, game, grey, metal, mini, outline) | Pochodzą z oryginalnej gry; komentarz wymienia czcionki usunięte z oryginału (adam, briefing, font01, kmlobby, maina/b, mainmapgold, minimum, system, won) jako duplikaty lub nieużywane. Czy `.fnt` w instalacji Remake'a są bajt w bajt oryginałem, nie wiadomo (patrz Open questions). | **Internal** `KM_ResFonts.pas:44-57` |
| `.fntx` x6 (antiqua, game, grey, metal, mini, outline) | Wygenerowane z `.fnt` przez Collator; metryki z pierwszego pliku wejściowego. Zawartość może być poprawiona przez Remake (np. litera Ў zamieniona w wielkie/małe, `Changelog.txt:2012`). | **Internal** |
| `arial.fntx`, `consolas8.fntx` | Dodatki Remake'a (czat MP i debug). Poza zakresem UI oryginału. | **Internal** `KM_ResFonts.pas:22-23` |

## 2. Lista czcionek

Rozmiary pikseli i metryki (`BaseHeight`, `WordSpacing`, `CharSpacing`) leżą w plikach binarnych; z kodu wynika tylko, **jak się je interpretuje**. Wartości liczbowe: patrz Open questions.

| `TKMFont` | Plik | Paleta -> format tekstury | Znaczenie dla koloru tekstu | Źródło |
|---|---|---|---|---|
| `fntAntiqua` | `antiqua.fntx` | pal0 -> RGB5A1 | kolorowy glif x kolor tekstu | `KM_ResFonts.pas:171` |
| `fntGame` | `game.fntx` | palbw -> Alpha8 | tylko kształt (alfa); kolor całkowicie z koloru tekstu | `:172` |
| `fntGrey` | `grey.fntx` | pal0 -> RGB5A1 | kolorowy glif | `:173` |
| `fntMetal` | `metal.fntx` | pal0 -> RGB5A1 | kolorowy glif | `:174` |
| `fntMini` | `mini.fntx` | palbw -> Alpha8 | tylko kształt | `:175` |
| `fntOutline` | `outline.fntx` | pal0 -> RGB5A1 | kolorowy glif | `:176` |
| `fntArial` | `arial.fntx` | RGBA8 | czat MP (Remake) | `:177` |
| `fntMonospaced` | `consolas8.fntx` | RGBA8 | nakładka debug (Remake) | `:178` |

Wspólne reguły metryk (**Observable**, bo dają układ tekstu):

| Wielkość | Wzór | Źródło |
|---|---|---|
| Wysokość linii | `LineHeight = BaseHeight + LineSpacing`, `LineSpacing = 5` (stała Remake'a, "not in KaM files") | `KM_ResFonts.pas:204,235,593-596` |
| Zasięg znaku | `max(0, W + CharSpacing)`; spacja = `WordSpacing`; `#9` = 0 w liczeniu szerokości (obsługiwany osobno); `#124` (`\|`) = 0, gdy nie pokazujemy EOL | `:599-611` |
| Znak spoza czcionki | glif nr 0 (kwadrat zastępczy) | `:393-401` |
| Tabulator | `FONT_TAB_WIDTH = 30`, następna wielokrotność | `:11`, `KM_RenderUI.pas:869` |

Czcionki w panelu jednostki/grupy (tylko to, co widać w `KM_GUIGameUnit.pas`; panel jest badany osobno): **Observable**

| Element | Czcionka | Wyrównanie | Źródło |
|---|---|---|---|
| Nazwa jednostki | `fntOutline` | środek | `src/gui/pages_game/KM_GUIGameUnit.pas:104` |
| Liczba członków grupy (nad stosem ikon) | `fntOutline` | środek | `:145` |
| Komunikat "wybierz grupę do dołączenia" | `fntOutline` | środek | `:176` |
| "Kondycja", zadanie, opis (z LIB), potwierdzenie zwolnienia | `fntGrey` | środek / lewo | `:112,118,120,128` |
| Przyciski tekstowe (domyślnie) | `fntMetal` | n/d | `src/controls/KM_ControlsBase.pas:636-651` |
| Przyciski płaskie z podpisem (domyślnie) | `fntGame` | n/d | `KM_ControlsBase.pas:757-764` |

## 3. Reguły rysowania tekstu (`TKMRenderUI.WriteText`, `KM_RenderUI.pas:721-923`)

Wszystkie punkty **Observable**, o ile nie zaznaczono inaczej.

| Temat | Reguła | Źródło |
|---|---|---|
| Wywołanie | `(Left, Top, Width, Text, Font, Align, Color=$FFFFFFFF)`; pusty tekst lub `Color=$00000000` nic nie rysuje | `:721-723,759` |
| Biały kolor domyślny | `glColor4ubv(Color)` + tekstura `GL_MODULATE`: wynik = tekstura x kolor. Białe = bez zmiany barw glifu | `:852`, `KM_Render.pas:228` |
| Kolor `TColor4` | `$AABBGGRR` (R w najniższym bajcie, bo `glColor4ubv` czyta z pamięci) | `:852,864` |
| Wyłączony label | kolor `$FF888888` zamiast koloru czcionki | `KM_ControlsBase.pas:421-424` |
| Wyrównanie | `taLeft: x=Left`; `taCenter: x = Left + (Width - lineWidth) div 2`; `taRight: x = Left + Width - lineWidth`. Obliczane **per linia** po `\|`. Dzielenie całkowite (obcinanie). Przy `Width=0` środek = `Left + (0 - w) div 2` | `:843-848,879-883` |
| Szerokość linii | suma `max(0, W+CharSpacing)` po znakach, minus `CharSpacing` ostatniego znaku (nie ma końcowego odstępu), `>=0` | `:818-834` |
| Pozycja pionowa | glif rysowany od `y = dy + YOffset`, wysokość `H`; `dy` rośnie o `LineHeight` na linię; `Top` = góra pierwszej komórki linii | `:749-752,877` |
| Podział linii | znak `#124` (`\|`), nie `#10`. Nowa linia: `dy += LineHeight`, `dx` według wyrównania | `:871-884` |
| Zawijanie | po stronie wywołującego: `TKMLabel` z `WordWrap` woła `WordWrap(text, Width, forced=True, indent=False)`, który zamienia ostatnią spację/tab/`\|` na `\|` albo wstawia `\|` po ostatnim miejscu łamania | `KM_ControlsBase.pas:374-375`, `KM_ResFonts.pas:614-742` |
| Reguły łamania | miejsca: spacja, tab, `\|`, (CJK: przed każdym znakiem); gdy `dx > MaxWidth` i znane miejsce - łamie tam; gdy brak (`aForced`) - łamie w środku słowa. `dx` liczone z `GetCharWidth` (łącznie z `CharSpacing`, bez korekty końca linii). Algorytm niedokładny: autor komentuje, że linia czasem wystaje (rzadko) | `:676-738` |
| Wcięcie po łamaniu | tylko gdy `aIndentAfterNL`: 3 spacje (`INDENT = '   '`); `TKMLabel` przekazuje `False` | `:617,693-698` |
| Kolor wbudowany | `[$BBGGRR]` ... `[]`: 9-znakowy tag `[$` + 6 cyfr hex + `]`; `[]` przywraca kolor domyślny. Parsowane jako `Integer` z `$RRGGBB`; **kolejność cyfr = `BBGGRR`** (`WrapColor` zapisuje `aColor and $00FFFFFF` z `$AABBGGRR`). Alfa zawsze 255 (`Abs(c) or $FF000000`) | `:767-802`, `KM_CommonUtils.pas:1255-1258` |
| Tag w tekście | usuwany przed pomiarem i rysunkiem (chyba że `aShowMarkup`); nie zajmuje miejsca; koloruje od następnego znaku, w tym przez linie. Zawijanie przenosi aktywny kolor na nową linię (`[]` przed, tag po łamaniu) | `:779,794`, `KM_ResFonts.pas:651-662,686-702` |
| Cień / obrys | **Brak** w `WriteText` (żadnego drugiego przebiegu, offsetu, ani obrysu). Obrys `fntOutline` i cienie są wypalone w pikselach glifów. | `:818-892` |
| Tinting | patrz wiersz "Biały kolor": czcionki Alpha8 (`game`, `mini`) mają RGB = kolor tekstu (biała maska); czcionki pal0 mnożą barwy glifu przez kolor | `KM_ResFonts.pas:170-179` |
| Przycinanie | `Width <> 0` -> `SetupClipX(Left, Left+Width)` (nożyce poziome), zwolnione po tekście. Brak przycinania pionowego | `:763-766,921` |
| Filtr tekstury | `GL_NEAREST` dla min i mag (bez interpolacji) | `KM_ResFonts.pas:381` (`ftNearest`), `KM_Render.pas:13` |
| Pikselowe przyciągnięcie | współrzędne całkowite (`SmallInt`/`Integer` dx, dy); wierzchołki na całkowitych pikselach + ortho 1:1 -> każdy teksel = piksel ekranu. Brak podpikselowych przesunięć w tekście (dzielenie `div`) | `:721-754` |
| Atlas | batch `glBegin(GL_QUADS)` per atlas; zmiana atlasu w trakcie tekstu zamyka i otwiera batch | `:740-747` |
| Tekstura RGB5A1 | `GL_RGB5_A1` (5 bitów/kanał, 1 bit alfy) dla czcionek pal0; może lekko zmieniać barwy względem 8-bit indeksów. Sterownik może zachować więcej bitów (domysł). | **Internal** `KM_Render.pas:301` |
| Alpha8 | internalFormat `GL_ALPHA` z danych RGBA: kolor pochodzi z `glColor`, alfa z tekstury | **Internal** `KM_Render.pas:305` |
| Przezroczystość | indeks palety 0 = alfa 0, pozostałe alfa 255: maska 1-bitowa (brak antyaliasingu w glifach po konwersji z `.fnt`; w `.fntx` nie sprawdzono). Funkcja blendowania nie była czytana (Open questions 5) | **Internal** `KM_ResPalettes.pas:64-71` |

## 4. Skalowanie

| Ustalenie | Znacznik | Źródło |
|---|---|---|
| Tryb 2D = `glOrtho(0, ScreenX, ScreenY, 0, -100, 100)` z `glViewport(0,0,ScreenX,ScreenY)`: 1 jednostka = 1 piksel okna. Tekst nie jest skalowany: glif rysowany w rozmiarze natywnym (`W x H` tekseli = `W x H` pikseli) niezależnie od rozdzielczości. | Observable | `src/render/KM_Render.pas:189-195,209` |
| Brak mnożnika interfejsu: w `src/render` jedyny `glScalef` należy do geometrii przycisku 3D, nie do tekstu. Rozdzielczość zmienia tylko ilość widocznej mapy; panel boczny ma stały układ. | Observable | `KM_RenderUI.pas:269`; grep `UIScale\|ScaleFactor` w plikach UI: brak |
| Projekt menu na 1024x768 (`MENU_DESIGN_X/Y`); okno nie schodzi poniżej tych wartości, a większy ekran centruje układ (np. panel statystyk wyśrodkowany). | Observable | `src/common/KM_Defaults.pas:25-26`, `src/settings/KM_MainSettings.pas:100-101`, `src/gui/KM_InterfaceGamePlay.pas:914` |

## Wnioski dla odtworzenia (skrót)

- Do identycznego wyglądu wystarczy: 6 czcionek (`antiqua, game, grey, metal, mini, outline`), rekord glifu (W, H, YOffset, UV), 3 metryki + stałe 5 px odstępu linii, rysowanie 1:1 z `GL_NEAREST`, mnożenie koloru tekstury przez kolor tekstu, tagi `[$BBGGRR]`/`[]`, znak `\|` jako koniec linii.
- Reszta (zlib `.fntx`, atlasy wielostronicowe, Unicode, tryb minimal) to wnętrze Remake'a i nie musi zostać odtworzona.
- Dla zgodności pikseli trzeba rozstrzygnąć, czy importujemy `.fnt` (8-bit + `pal0`, bliższe oryginałowi) czy `.fntx` (RGBA po konwersji Remake'a). Otwarte pytania poniżej.

## Open questions

| # | Pytanie | Czemu nieustalone |
|---|---|---|
| 1 | Wartości `BaseHeight`, `WordSpacing`, `CharSpacing` i rozmiary glifów dla 6 czcionek | zapisane tylko w plikach binarnych; brak narzędzia do ich odczytu. Parser w naszym kodzie albo jednorazowy dump z testu da liczby; wtedy ADR może je przypiąć testem |
| 2 | Czy `.fnt` w instalacji Remake'a są bajt w bajt oryginałem KaM (a nie poprawionymi przez Remake) i czym różnią się warianty `.125x` dla znaków ASCII | porównanie z oryginalną instalacją (brak na dysku, `original-assets.md`) lub dump obu |
| 3 | Czy `.fntx` zawiera te same piksele co `.fnt` + `pal0.bbm` (Collator może przycinać wysokość glifu: `TrimLetterHeight`, `KM_ResFontsEdit.pas:280`; to wpływa na `Height`/`YOffset`) | wymaga odczytu obu plików |
| 4 | Czy sterownik faktycznie kwantyzuje `GL_RGB5_A1` do 5 bitów/kanał (rozjaśnienie/przyciemnienie barw `grey`/`metal`/`outline` względem 8-bit palety) | zależne od GPU; do sprawdzenia przez zrzut ekranu z gry |
| 5 | Dokładne ustawienia blendowania UI (`glBlendFunc`/alfa-test) przy rysowaniu tekstu | nie czytałem `KM_Render.pas` poza `:189-230`; zakładam standardowy alpha-blend, glify mają tylko alfa 0/255 |
| 6 | Wpływ `fllMinimal` na to, które znaki angielskiego trafiają do atlasu 0 | zależy od kolejności plików w Collatorze (brak `fonts.xml` w checkout; wyszukiwanie nic nie znalazło) |
