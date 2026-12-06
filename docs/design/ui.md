# Notatka projektowa: UI w grze — panel boczny, zaznaczanie oddziału, rozkazy myszą

Status: wejście do ADR-0010 (przyjęty 2026-10-22); decyzje są w ADR-ze, ta notatka zostaje jako tło.

Wejście do ADR-u UI. Zakres: ramka panelu bocznego, panel oddziału, zaznaczanie oddziału klikiem, rozkazy marszu,
szyku i postoju myszą i klawiszami. Poza zakresem: minimapa (tylko jej miejsce), zakładki Budowa/Rozdział/Statystyki/
Menu (widoczne, bez działania), panele domu i cywila, menu główne, dźwięk, walka, mgła.

Research: [czcionki](../research/kam-remake/gui-fonts.md), [widgety i kursory](../research/kam-remake/gui-widgets.md),
[układ panelu](../research/kam-remake/gui-gameplay-layout.md), [panel oddziału](../research/kam-remake/gui-unit-panel.md),
[zaznaczanie i rozkazy](../research/kam-remake/gui-selection-orders.md), [teksty](../research/kam-remake/gui-texts.md),
[rozkazy grupy](../research/kam-remake/unit-group-orders.md). Stan przed ADR-0010: moduł `ui` nie istniał; brak ekranowego
przebiegu renderu, czytnika czcionek i tekstów, stanu zaznaczenia, lokalnej ręki i bramki przechwytywania myszy.

Oznaczenia: **O** = obserwowalne (specyfikacja z researchu), **I** = wybór wewnętrzny (do oceny w design review).

## Elementy projektu

### E1. Moduły i przepływ danych (I)

| Moduł | Rola w UI |
|---|---|
| `platform` | wejście (mysz, klawisze, modyfikatory), kursor systemowy z obrazu RGBA, ukrycie kursora, ustawienie pozycji kursora |
| `data` | czytniki `.fntx` i `.libx`; `GUI.rxx` istniejącym czytnikiem `.rxx` |
| `render` | nowy przebieg ekranowy `UiRenderer` (sprite'y z atlasu GUI z maską koloru gracza, prostokąty, bevel, glify) |
| `ui` (nowy, DEPS `core platform data render`) | drzewo widgetów, układ w pikselach logicznych, hit-test kontrolek, hover/wciśnięcie, pasek podpowiedzi, tekst (pomiar, zawijanie, tagi koloru); zna tylko modele danych, nie `sim` |
| `game` | wypełnia model panelu z widoków `World`, trzyma zaznaczenie i lokalną rękę, hit-test jednostek w świecie, tłumaczy akcje UI i mysz na `sim::Command`, steruje kursorem |

- `ui` nie zależy od `sim`: krawędź `ui → sim` byłaby spoza grafu modułów. `game` buduje co klatkę `GroupPanelModel`
  (typ jednostki, nazwa, kondycja w ułamku całkowitym, liczba członków, `unitsPerRow`, stany przycisków) i odbiera z
  `ui` akcje (`ArmyAction{kind, modifiers}`).
- Zaznaczenie, hover, tryb wyboru kierunku i skala UI to stan prezentacji w `game`/`ui`. Nie trafiają do `World`,
  zapisu ani hasha. Do symulacji idą tylko komendy z liczbami całkowitymi (`EntityId`, wierzchołek, `Direction`).

### E2. Skala UI (O, odstępstwo #15 — wycofane)

**Wycofane w sesji 24:** odstępstwo #15 wycofane; ADR-0010 bez skalowania. Treść poniżej zostaje jako tło. Odstępstwo #16 wprowadza skalę jako opcję gracza (x1 do x3, domyślnie x1, wiersz „Interface scale” w Opcjach, `kr/ui/ui_scale.hpp`); `--ui-scale` nie istnieje, a wiersz U5 poniżej opisuje stan historyczny.

- Współczynnik całkowity `S = max(1, min(floor(H / 768), floor(W / 1024)))` dla okna `W × H` pikseli bufora ramki;
  opcja `--ui-scale N` (N ≥ 1) nadpisuje wartość automatyczną. Przeliczany co klatkę (brak zdarzenia zmiany rozmiaru).
- Cały układ i wszystkie progi UI są w pikselach logicznych; piksel logiczny = blok `S × S` pikseli ekranu, nearest.
  Okno logiczne ma `W/S × H/S` (dzielenie całkowite).
- Przy `S = 1` wygląd identyczny z Remake'iem. Odstępstwo #15 w [deviations.md](deviations.md) wycofane (sesja 24).

### E3. Układ panelu bocznego (O)

Według [układu panelu](../research/kam-remake/gui-gameplay-layout.md) §1, w pikselach logicznych, panel przyklejony
do lewej i górnej krawędzi:

| Element | Pozycja / rozmiar | Sprite `GUI.rxx` |
|---|---|---|
| Góra panelu | (0,0) | 407 |
| Miecze, gdy wysokość logiczna ≥ 750 | (0,200) | 554 |
| Minimapa (na razie pusty prostokąt) | (10,10) 176×176 | — |
| `Panel_Controls.Top` | 368 z mieczami, 190 bez | — |
| Tło dolne | 404 kafelkowany pionowo co 400 od `Panel_Controls.Top` do dołu okna | 404 |
| Zakładki Budowa, Rozdział, Statystyki, Menu | (9 + 46·i, Top + 4) 42×36, styl `bsGame` | 439–442 |
| Strona oddziału | (9, Top + 44) 180×400 | — |

- Zakładki mają wygląd aktywnego przycisku i podpowiedzi z tekstów; kliknięcie nic nie robi, dopóki ich strony nie
  istnieją. Kliknięcie zakładki nie odznacza oddziału (w Remake'u odznacza, bo otwiera stronę).
- Widok mapy zaczyna się na `x = 224` logicznych: środek kamery, granice, przewijanie krawędzią i kółko liczone
  w prostokącie mapy; świat rysowany pod całym oknem, panel na wierzchu (jak w Remake'u, bo tło panelu może mieć
  przezroczyste piksele).

### E4. Widgety i rysowanie (O)

Zestaw na ten zakres, reguły rysowania z [widgetów](../research/kam-remake/gui-widgets.md) §1–2:

| Widget | Reguły |
|---|---|
| obraz | rozmiar natywny, kotwice, kafelkowanie, kolor gracza z maski, jasność (hover +0,4) i 0,33 dla wyłączonego |
| przycisk 3D `bsGame` | tło 402 (UV ×2 od pozycji na ekranie), fazowanie 2/3 px, alfy krawędzi 0,70/0,60/0,50/0,40 i odwrócenie przy wciśnięciu, hover biały 0,15, wyłączony czarny 0,5 + obraz 0,33; wciśnięcie tylko z kursorem nad przyciskiem |
| bevel | czarne wypełnienie z alfą, krawędź ciemna czarna, jasna w blendzie `(DST_COLOR, ONE)` |
| etykieta | czcionka, wyrównanie per linia, `|` jako koniec linii, zawijanie, tagi `[$BBGGRR]`/`[]` |
| pasek procentowy | rama bevel, zielony `RGB(38,170,0)`, min. 2 px, cień 2 px |
| stos obrazów | podgląd szyku: `Count` ikon 43, ikona `unitsPerRow div 2` = 50 |
| pasek podpowiedzi | `x = 259`, przy dolnej krawędzi, `fntOutline` na bevelu 0,5/0,5, bez opóźnienia |

- Kliknięcie przycisku: LPM i PPM na zwolnieniu, z modyfikatorami (Shift, Ctrl, Alt) z chwili zwolnienia.
- Rysuje `UiRenderer` w jednym przebiegu po świecie, w kolejności drzewa; współrzędne całkowite, ortho w pikselach
  logicznych przemnożonych przez `S`, nearest, przycinanie poziome tekstu nożycami.

### E5. Czcionki (I: źródło, O: wygląd)

- Źródło: `.fntx` z instalacji (format: [czcionki](../research/kam-remake/gui-fonts.md) §1.3). r16397, czyli wzorzec
  zachowania, ładuje wyłącznie `.fntx`; plik zawiera wszystkie znaki Unicode, więc polskie litery nie wymagają wyboru
  strony kodowej. `.fnt` + `pal0` odrzucone: osobny plik na stronę kodową, a wzorzec i tak pokazuje `.fntx`.
- Czcionki: `outline`, `grey`, `metal`, `game`, `mini` (antiqua, gdy będzie potrzebna). `game` i `mini` to maski
  alfa barwione kolorem tekstu; pozostałe RGBA mnożone przez kolor.
- Metryki: wysokość linii `BaseHeight + 5`, zasięg znaku `max(0, W + CharSpacing)`, spacja `WordSpacing`, brak znaku
  → glif 0. Liczby z plików przypina test czytnika (zrzut z prawdziwych danych).
- Kwantyzacja `GL_RGB5_A1` Remake'a: pomijamy (zależna od sterownika, I).

### E6. Teksty i język (O)

- Teksty z `.libx` instalacji Remake'a (format i identyfikatory: [teksty](../research/kam-remake/gui-texts.md)).
  Język opcją `--lang <kod>` (kody z `data/locales.txt`), domyślnie `pol`. Brak lub pusty tekst w wybranym języku →
  język zastępczy z `locales.txt` → `eng` → tekst `~~~String N out of range!~~~` jak w Remake'u.
- Teksty adresowane numerem identyfikatora Remake'a; nazwy stałych `TX_*` w kodzie tylko tam, gdzie są potrzebne
  (panel oddziału, podpowiedzi zakładek). Nazwy jednostek i zwoje (portrety) według tabel z researchu tekstów.
- Sufiks klawisza w podpowiedzi w formacie Remake'a.

### E7. Panel oddziału (O)

Według [panelu oddziału](../research/kam-remake/gui-unit-panel.md) Q1–Q3:

- Część wspólna: flaga gracza (`Houses.rxx` 1159–1163, animacja co odświeżenie), nazwa typu (`fntOutline`,
  przesunięcie przy szerokości > 140), zwój 521 + id typu w kolorze gracza, „Kondycja” i pasek `condition / 2700`,
  aktywność członka (`fntGrey`).
- Pokazywany członek: chorąży (`members[0]`). Wybór innego członka klikiem: poza zakresem (pytanie otwarte researchu).
- Przyciski w siatce 56×40 / 56×34, krok 62×46: Stop (26) w środku górnego rzędu, Obrót CCW (23), Szturm (28),
  Obrót CW (24), Mniej w rzędzie (33), podgląd szyku z liczbą członków, Więcej w rzędzie (32), Podział (31),
  Łączenie (30), Karmienie (29).
- Działające: Stop → `OrderGroupHalt`; obroty → `OrderGroupFormation{turn, 0}` z krokiem 1 / 2 (PPM, Alt+LPM) /
  4 (Shift); rzędy → `OrderGroupFormation{0, ±n}` z n = 1 / 5 (PPM) / 25 (Shift+LPM) / 125 (Shift+PPM), jak kod
  Remake'a (podpowiedź tekstowa mówi o 5 dla Shift; obowiązuje zachowanie kodu).
- Szturm, Podział, Łączenie, Karmienie: rysowane jako wyłączone, dopóki `sim` nie ma tych rozkazów (walka, podział
  i łączenie grup, jedzenie).
- Aktywność przycisków: `acceptsGroupOrder` z `World::groupOrderContext` dla gracza i oddział własny lokalnej ręki;
  Rzędy przy `Count > 1`. Wyłączony przycisk nie reaguje na mysz ani klawisz.
- Odświeżanie: model co klatkę z bieżącego stanu; licznik animacji flagi rośnie co 100 ms czasu rzeczywistego.
- Klawisze (kody US, gdy przycisk aktywny i nie trwa wybór kierunku): H Stop, `,` obrót CCW, `.` obrót CW,
  `=` więcej, `-` mniej; klawisz działa jak LPM, Shift jak Shift+LPM, Alt jak PPM. X, S, L, F po dodaniu rozkazów.

### E8. Zaznaczanie (O)

Według [zaznaczania](../research/kam-remake/gui-selection-orders.md) Q1:

- LPM na zwolnieniu, bez progu przeciągnięcia, nie nad kontrolką UI. Zaznacza się oddział własnej ręki: trafiony
  wojownik z grupą → jego grupa. Pusty teren, wróg, zwierzę, cywil, dom, wojownik bez grupy → zaznaczenie bez zmian.
- Hit-test jednostki po prostokącie sprite'a (`bodyBounds` z `Units_a.rxx`, dziś odrzucane przed `SpriteGeometry`),
  od sprite'a najbliższego widzowi (ta sama kolejność co rysowanie, odwrócona). Przy braku `bodyBounds` → kafel pod
  kursorem (`World::unitAt`).
- Zaznaczenie: `EntityId<Group>` w `game`, walidowane co klatkę; martwa grupa → brak zaznaczenia i panelu.
- Brak ramki, wielu grup i dwukliku. Esc nie odznacza. Skróty grup Ctrl+cyfra: poza zakresem (w Remake'u to komenda
  zapisywana w replayu; osobny wycinek).
- Znak zaznaczenia w świecie: flaga chorążego zaznaczonej grupy w kolorze białym, a gdy suma składowych RGB koloru
  gracza > `0x240`, ciemnoszarym `0x404040` (`KM_UnitGroup.pas:2058-2067`). Realizacja: dwa dodatkowe wpisy tabeli
  kolorów graczy w `SpriteRenderer`, indeks koloru w instancji sprite'a flagi podmieniany w liście rysowania `game`.

### E9. Rozkaz marszu z wyborem kierunku (O)

Według [zaznaczania](../research/kam-remake/gui-selection-orders.md) Q2:

1. PPM wciśnięty z zaznaczonym własnym oddziałem, nie nad UI: cel = wierzchołek pod kursorem (`TerrainPick`).
   Wróg pod kursorem → bez wyboru kierunku (atak: poza zakresem, zwolnienie nic nie robi). Dom pod kursorem → bez
   rozkazu. Gdy `World::canGroupWalkTo(group, cel)` fałsz → bez rozkazu (dźwięk `sfxCantPlace` po dodaniu audio).
2. Start wyboru: punkt wciśnięcia zapamiętany, kursor systemowy ukryty, obraz kierunku `kmcDirNA` (519) rysowany
   przez UI w punkcie wciśnięcia z przesunięciem pivotu sprite'a. Cel i trafienie zamrożone z chwili wciśnięcia.
3. Ruch: wektor od punktu wciśnięcia w pikselach logicznych; długość ≤ 20 → `dirNA`, inaczej 8 sektorów po 45°,
   N w górę, zgodnie z zegarem; kursor trzymany w kole 32 (+2) przez ustawianie pozycji kursora. Sprite 511–518.
4. PPM zwolniony: `OrderGroupWalk{group, cel, kierunek lub brak}`, gdy `canGroupWalkTo` nadal prawdziwe; kursor
   wraca na punkt wciśnięcia i staje się widoczny.

- Komenda trafia do `World::enqueue(lokalnaRęka, cmd)` natychmiast (wykonanie na końcu następnego ticku). Bramka
  `acceptsGroupOrder` odrzuca rozkaz w `sim`; UI nie sprawdza jej przy kliku w świat (jak Remake: melee w walce
  rozpoczyna wybór kierunku, rozkaz przepada).
- `canGroupWalkTo` (nowe, `sim`, tylko odczyt): cel na mapie i przechodni dla typu chorążego, w obszarze `WalkConnect`
  kafla chorążego. Sąsiedni sojusznik na celu nie blokuje (Remake: „Group can walk to allies units place”).

### E10. Kursory (O: wybór, I: mechanizm)

- Kursor systemowy przez GLFW (`glfwCreateCursor` z RGBA sprite'a, przeskalowanego nearest do `S`), jak w Remake'u;
  sprzętowy kursor nie ma opóźnienia klatki. Przezroczystość binarna (alfa 0 → przezroczysty).
- Hotspot `max(-pivot + offset, 0)` z tabeli [widgetów](../research/kam-remake/gui-widgets.md) §3.2, razy `S`.
- Na ten zakres: `Default` (1), `Info` (452) nad własnym oddziałem lub jednostką, `Scroll0..7` przy przewijaniu
  krawędzią, ukryty podczas wyboru kierunku. `Attack`, `JoinYes/No`, `Beacon`, `Edit`, `DragUp` później.
  Animowany `cur1.ani` Remake'a pomijamy (spoza oryginalnych zasobów).

### E11. Wejście i przechwytywanie (I)

- Kolejność w klatce: `ui.update(input)` przed kamerą. Gdy kursor jest nad kontrolką lub trwa wciśnięcie zaczęte na
  kontrolce, `ui` zgłasza przechwycenie: kamera (kółko, przewijanie krawędzią, przeciąganie środkowym) i zaznaczanie
  pomijają mysz. Klawisze: najpierw skróty panelu, potem kamera.
- `TerrainEditor` (LPM/PPM) działa tylko z opcją `--terrain-editor`; bez niej mysz należy do zaznaczania i rozkazów.
- Lokalna ręka: opcja `--hand N`, domyślnie ręka człowieka z misji, gdy import ją zna, inaczej 0.
- `platform`: brakujące klawisze (`,` `.` `=` Alt, Tab, Enter, Delete), kursor (utworzenie, wybór, ukrycie,
  `setCursorPosition`).

### E12. Zasoby (I)

- `GUI.rxx` czytany w runtime jak pozostałe archiwa (skrót z ADR-0003 do czasu importera); osobny `SpriteRenderer`/
  atlas dla UI, nie w `WorldSpriteLayer`. Brak pliku → gra bez UI z ostrzeżeniem (jak brak innych archiwów).
- `.fntx` i `.libx` z `data/gfx/fonts` i `data/text` instalacji; brak → bez UI z ostrzeżeniem.

## Wycinki implementacji (szkic do ADR-u)

| U | Cel | Moduły | Zależy od | Szacunek linii prod. |
|---|---|---|---|---|
| U1 | czytnik `.fntx` (zlib, glify, metryki, atlas RGBA) i `.libx`, test na prawdziwych danych z liczbami metryk | `data` | — | 300 |
| U2 | `UiRenderer`: przebieg ekranowy, atlas `GUI.rxx` z maską, prostokąty, blend bevelu, glify, skala `S` | `render` | — | 350 |
| U3 | `platform`: klawisze, modyfikatory, kursor systemowy z RGBA, ukrycie, pozycja | `platform` | — | 150 |
| U4 | `ui`: drzewo widgetów, układ, hit-test, stany przycisku, tekst (pomiar, zawijanie, tagi), pasek podpowiedzi; testy układu i tekstu | `ui` | U1 | 500 |
| U5 | ramka panelu w grze: skala, prostokąt mapy dla kamery, przechwytywanie, opcje `--ui-scale --lang --hand --terrain-editor` | `game`, `render` | U2, U3, U4 | 350 |
| U6 | zaznaczanie: `bodyBounds` w geometrii, hit-test, flaga zaznaczonej grupy, panel oddziału z rozkazami i klawiszami | `game`, `render`, `ui` | U5 | 450 |
| U7 | marsz myszą: `canGroupWalkTo` w `sim`, wybór kierunku, kursory `Info`/`Scroll`/kierunek | `sim`, `game`, `ui` | U6 | 300 |

U1–U3 niezależne, równolegle. Szacunki przed design review.

## Pytania do design review

1. E1: czy model danych w `ui` wypełniany przez `game` jest lepszy od krawędzi `ui → sim` (widok tylko do odczytu)?
2. E3: świat pod całym oknem i prostokąt mapy dla kamery czy `Viewport` z początkiem i `glViewport` na obszar mapy?
3. E5: `.fntx` czy `.fnt` + `pal0` przy wierności wyglądu?
4. E8: hit-test po `bodyBounds` z listy rysowania czy uproszczenie do kafla?
5. E10: kursor systemowy czy rysowany w przebiegu UI (skalowanie, opóźnienie, spójność z obrazem kierunku)?
