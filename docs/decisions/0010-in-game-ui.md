# ADR-0010: UI w grze — panel boczny, zaznaczanie oddziału, rozkazy myszą

- **Status:** Accepted
- **Data:** 2026-10-22
- **Decyduje:** orkiestrator (architektura, po [design review](../archive/reviews/ui.md)); użytkownik (UI 1:1, skala
  [deviations.md](../design/deviations.md) #15 wycofana w sesji 24; zakres, język, wierne zaznaczanie)

## Kontekst

Gra nie ma UI: brak panelu, zaznaczania i rozkazów gracza, choć `sim` ma komendy `OrderGroupWalk/Halt/Formation`
([ADR-0009](0009-movement.md) pkt 6–7). Pierwszy pionowy wycinek UI: ramka panelu bocznego, panel oddziału,
zaznaczanie oddziału klikiem i rozkazy marszu, szyku i postoju. Wygląd i zachowanie według researchu Remake'a r16397:
[czcionki](../research/kam-remake/gui-fonts.md), [widgety i kursory](../research/kam-remake/gui-widgets.md),
[układ panelu](../research/kam-remake/gui-gameplay-layout.md), [panel oddziału](../research/kam-remake/gui-unit-panel.md),
[zaznaczanie i rozkazy](../research/kam-remake/gui-selection-orders.md), [teksty](../research/kam-remake/gui-texts.md).
Projekt: [notatka](../design/ui.md) (E1–E12) z poprawkami przeglądu (P1–P18). Przy rozbieżności obowiązuje ten ADR.

Poza zakresem: minimapa (tylko jej miejsce), strony zakładek, panele domu i cywila, skróty grup Ctrl+cyfra, atak,
szturm, podział, łączenie, karmienie, dźwięk, mgła, menu główne.

## Decyzja

1. **Moduły.** Nowy moduł `ui` (DEPS `core platform data render`, bez `sim`): drzewo widgetów, układ w pikselach
   logicznych, hit-test kontrolek, stany przycisków, tekst, pasek podpowiedzi. `ui` zna tylko modele danych
   (`GroupPanelModel`) i zwraca akcje (`ArmyAction{kind, button, modifiers}`); `game` wypełnia model z widoków `World`
   co klatkę i tłumaczy akcje na `sim::Command`. `ui` wypełnia `render::UiDrawList` (prostokąty, sprite'y, glify,
   nożyce; typ w publicznym nagłówku `render`), a `render::UiRenderer` ją rysuje; `ui` nie woła GL. Test CTest
   pilnuje, że `src/ui` nie włącza `kr/sim/` (CMake linkuje zależności jako PUBLIC, więc granica nie jest wymuszona
   inaczej).
2. **Stan prezentacji.** Zaznaczenie `{EntityId<Group>, EntityId<Unit> member}`, hover, wybór kierunku
   i lokalna ręka są w `game`/`ui`, poza `World`, zapisem i hashem. Do `sim` trafiają tylko komendy z liczbami
   całkowitymi przez `World::enqueue(lokalnaRęka, cmd)`, od razu po akcji (wykonanie na końcu następnego ticku).
3. **UI 1:1.** Jeden piksel UI = jeden piksel bufora ramki, jak w Remake'u; panel ma 224 px przy każdym rozmiarze
   okna, kursory nie są skalowane. Skala całkowita z #15 wycofana (decyzja użytkownika, sesja 24), więc API `game`,
   `ui` i `render` nie mają parametru skali. Wszystkie progi UI (kierunek 20/32 px, pozycje, pas przewijania) są
   w pikselach bufora.
4. **Układ panelu** (wartości: [układ panelu](../research/kam-remake/gui-gameplay-layout.md) §1): panel 224 px
   przy lewej krawędzi; sprite'y `GUI.rxx` 407 (0,0), 554 (0,200) gdy wysokość okna ≥ 750, 404
   kafelkowany pionowo co 400 od `Top` do dołu okna; `Top` = 368 z mieczami, 190 bez; minimapa
   (10,10) 176×176 na razie pusta; zakładki 439–442 na (9 + 46·i, Top + 4) 42×36 z podpowiedziami; strona oddziału
   (9, Top + 44). Klik w zakładkę odznacza oddział (jak w Remake'u) i nie otwiera strony, dopóki stron nie ma.
5. **Widok mapy i wejście.**
   - Świat rysowany z `glViewport(224, 0, W − 224, H)` i `Viewport{W − 224, H}` dla kamery, terenu i sprite'ów;
     `game` odejmuje `x₀ = 224` od wskaźnika przed pickingiem i hit-testem. Warunek: tła 407/554/404 nie mają
     przezroczystych pikseli poza prostokątem minimapy; sprawdza to test na prawdziwym `GUI.rxx` (U2). Gdy mają,
     świat wraca pod całe okno z przesunięciem środka kamery o `112` (wariant Remake'a).
   - Przewijanie krawędzią: pas 4 px przy krawędziach **ekranu**, nie okna (zmiana w sesji 27, jak Remake:
     `KM_Viewport.pas:401-431`): pozycja kursora systemowego także poza oknem, przycięta do granic monitora okna
     zmaksymalizowanego albo prostokąta monitorów, na które okno zachodzi; tylko z fokusem; bez bramki przechwycenia. Kółko i przeciąganie środkowym: tylko w prostokącie mapy i gdy `ui` nie przechwyciło myszy.
   - Kolejność w klatce: `ui.update(input)` → świat (zaznaczanie, rozkazy, hover) → kamera. `ui` przechwytuje mysz,
     gdy kursor jest nad kontrolką albo trwa wciśnięcie zaczęte na kontrolce. Świat dostaje mysz tylko w prostokącie
     mapy i bez przechwycenia; cała kolumna panelu należy do UI. Klawisze: najpierw skróty panelu, potem kamera.
   - Fazy klatki w `Application::run`, nazwane funkcje prywatne w tej kolejności: okno (zdarzenia, układ) → początek
     klatki (czas, wskaźnik ekranu) → wejście (Esc, `GameInput::update` w kolejności wyżej, klawisze prędkości F5–F8)
     → symulacja (ticki) → status (tytuł z werdyktem, wskaźnik prędkości) → zdarzenia (`onEvents`, `afterTicks`,
     `validateSelection`) → kursor → render. Prędkość ustawiana jest przed tickami, które ją czytają; `afterTicks`
     idzie po tickach; zaznaczenie jest walidowane dopiero po zdarzeniach, które mogły usunąć jego jednostki; UI
     rysuje się po świecie. Nowa praca na klatkę trafia do fazy, której wynik czyta, bez rejestracji i bez
     wirtualnych wywołań.
   - `TerrainEditor` tylko z `--terrain-editor`; wtedy zaznaczanie, rozkazy i skróty panelu są wyłączone.
   - Lokalna ręka: `--hand N`, przyjmowana tylko dla ręki z kontrolerem `Human`, inaczej ostrzeżenie i wartość
     domyślna: pierwsza ręka `Human` z misji, a przy braku takiej 0.
6. **Widgety** (reguły: [widgety](../research/kam-remake/gui-widgets.md) §1–2): obraz (kotwice, kafelkowanie, maska
   koloru gracza, jasność: hover +0,4, wyłączony 0,33), przycisk 3D `bsGame` (tło 402, fazowanie 2/3 px, alfy krawędzi,
   wciśnięcie, hover 0,15, wyłączony), bevel (blend `(DST_COLOR, ONE)` jasnej krawędzi), etykieta, pasek procentowy
   (`Round((w−2)·pos)+2`, zaokrąglenie do parzystej przy połówce jak `Round` Delphi, min. 2), stos obrazów (podgląd
   szyku), pasek podpowiedzi (`x = 259`, `Top = H − boxH − 2`, `fntOutline`, bevel 0,5/0,5, bez opóźnienia).
   Kliknięcie przycisku: zwolnienie LPM lub PPM nad tym samym przyciskiem, na którym zaczęło się wciśnięcie;
   modyfikatory z chwili zwolnienia. Kolejność rysowania = kolejność drzewa; podpowiedź na końcu.
7. **Czcionki i teksty.**
   - `.fntx` z `data/gfx/fonts` (wzorzec r16397 ładuje tylko je; Unicode). Czytnik: atlas 0 i jego glify, a wszystkie
     atlasy tylko dla języka z `needsFullFonts` w `locales.txt` (jak `LoadFullFonts = False` Remake'a; `pol` i `eng`
     mieszczą się w atlasie 0), UV zamienione
     na całkowity prostokąt (`round(u·TexW)`, test: szerokość = `W`), wysokość linii `BaseHeight + LineSpacing` z pliku.
     Czcionki `outline`, `grey`, `metal`, `game`, `mini`; `game` i `mini` barwione kolorem tekstu (maska alfa), reszta
     mnożona przez kolor. Kwantyzacja `GL_RGB5_A1` Remake'a pominięta.
   - Tekst: zasięg znaku `max(0, W + CharSpacing)`, szerokość linii bez końcowego `CharSpacing`, spacja `WordSpacing`,
     brak znaku → glif 0 przy wszystkich atlasach, a przy samym atlasie 0 pusty znak o zasięgu `max(0, CharSpacing)`
     (Remake w trybie minimalnym oznacza wszystkie kody jako użyte), `|` jako koniec linii, wyrównanie per linia z dzieleniem całkowitym, tagi `[$BBGGRR]`/`[]`
     bez szerokości i z przeniesieniem koloru przy zawijaniu, zawijanie według [czcionek](../research/kam-remake/gui-fonts.md) §3.
   - `.libx` z `data/text`, język `--lang <kod>` (kody z `data/locales.txt`), domyślnie `pol`; brak lub pusty tekst →
     język zastępczy z `locales.txt` → `eng` → `~~~String N out of range!~~~`. BOM UTF-8 pomijany. Teksty po numerze
     identyfikatora Remake'a. Nazwa typu jednostki = tekst `58 + datRecord`, zwój = `GUI.rxx` `521 + datRecord`
     (`datRecord` z `units.json`). Sufiks klawisza w podpowiedzi ` ('H')`.
8. **Panel oddziału** ([panel oddziału](../research/kam-remake/gui-unit-panel.md) Q1–Q3): flaga gracza
   (`Houses_a.rxx` 1159–1163, w atlasie UI z maską; klatka zmienia się co 100 ms czasu rzeczywistego), nazwa typu
   (`fntOutline`; przesunięcie 0 / 20 / `max(180−w, 0)` dla `w ≤ 140` / `≤ 160` / więcej), zwój w kolorze gracza,
   „Kondycja” i pasek `condition / rules.maxCondition`, aktywność (`fntGrey`). Pokazywany członek: `member`
   z zaznaczenia, gdy żyje i należy do grupy, inaczej `members[0]`.
   - Przyciski (siatka 56×40 / 56×34, krok 62×46, sprite'y 23–33): Stop w środku górnego rzędu; obroty, szturm,
     mniej/więcej w rzędzie, podgląd szyku z liczbą członków, podział, łączenie, karmienie.
   - Działają: Stop → `OrderGroupHalt`; obrót → `OrderGroupFormation{±k, 0}`, k = 4 przy Shift, inaczej 2 przy PPM lub
     Alt+LPM, inaczej 1; rzędy → `OrderGroupFormation{0, ±n}`, n = `armyMultiplier`: Ctrl zerowany, Alt+LPM = PPM,
     LPM 1, PPM 5, Shift+LPM 25, Shift+PPM 125, inne 0. Mnożniki to jedna czysta funkcja z testem.
   - Szturm, podział, łączenie, karmienie: wyłączone, dopóki `sim` nie ma tych rozkazów.
   - Aktywne, gdy oddział należy do lokalnej ręki i `acceptsGroupOrder(groupOrderContext(g), Player)`; rzędy i podział
     dodatkowo przy `Count > 1`. Wyłączony przycisk nie reaguje na mysz ani klawisz.
   - Klawisze (gdy przycisk aktywny i nie trwa wybór kierunku; bez autorepeat): H Stop, `,` obrót w lewo, `.` obrót
     w prawo, `=` więcej, `-` mniej; klawisz = LPM, z Shift = Shift+LPM, z Alt = PPM. `=`/`-` klawiatury głównej
     rozdzielone od `+`/`−` numerycznej.
9. **Zaznaczanie** ([zaznaczanie](../research/kam-remake/gui-selection-orders.md) Q1 i uzupełnienie B): LPM na
   zwolnieniu, bez progu przeciągnięcia. Trafiony wojownik własnej ręki z grupą → zaznaczenie jego grupy i jego jako
   `member`; pusty teren, wróg, zwierzę, cywil, dom, wojownik bez grupy → bez zmiany. Brak ramki, wielu grup,
   dwukliku; Esc nie odznacza.
   - Hit-test: prostokąt o szerokości kolumny kafla jednostki, w pionie `bodyBounds` (`SizeNoShadow`) klatki pozy
     przesunięty jak sprite (piksele sprite'a / 40 na kafel). Kolejność: od jednostki najbliższej widzowi według
     komparatora sortowania renderu (wspólny publiczny nagłówek `render`), na liście ostatnio narysowanej klatki. Domy
     nie zasłaniają jednostek. Pomijane: martwe i umierające jednostki, zwierzęta.
   - Zaznaczona grupa jest walidowana co klatkę; martwa → brak zaznaczenia i panelu.
   - Flaga chorążego zaznaczonej grupy: biała, a gdy suma składowych RGB koloru gracza > `0x240`, `0x404040`. Dwa
     dodatkowe wpisy tabeli kolorów graczy `SpriteRenderer`; `game` podmienia indeks koloru instancji flagi.
10. **Marsz z wyborem kierunku** ([zaznaczanie](../research/kam-remake/gui-selection-orders.md) Q2 i uzupełnienie A):
    - Cel = kafel `TerrainPick::tileX/tileY` (odpowiednik `gCursor.Cell` Remake'a); punkt poza mapą → najbliższy kafel
      brzegowy.
    - PPM wciśnięty z zaznaczonym oddziałem lokalnej ręki w prostokącie mapy: wróg pod kursorem → bez wyboru kierunku
      i bez rozkazu (atak w ADR-ze walki); dom → bez rozkazu; `World::canGroupWalkTo(group, cel)` fałsz → bez rozkazu.
      Inaczej start wyboru: kursor systemowy ukryty, obraz `GUI.rxx` 519 w punkcie wciśnięcia z przesunięciem pivotu,
      cel zamrożony.
    - Ruch: wektor od punktu wciśnięcia w pikselach; `|d| ≤ 20` → bez kierunku, inaczej 8 sektorów po 45°
      (`+22,5°`, N w górę, zgodnie z zegarem), sprite'y 511–518; przy `|d|² > 34²` kursor przestawiany na koło 32.
    - PPM zwolniony: `OrderGroupWalk{group, cel, kierunek lub brak}`, gdy `canGroupWalkTo` nadal prawdziwe. Potem
      jedna ścieżka zwolnienia: kursor na punkt wciśnięcia i widoczny, obraz ukryty. Ta sama ścieżka bez rozkazu,
      gdy okno traci fokus, wciśnięto LPM lub środkowy, albo zaznaczenie przestało być ważne.
    - Bramki `acceptsGroupOrder` UI nie sprawdza przy kliku w świat; odrzuca ją `sim` (jak Remake).
    - `canGroupWalkTo` (nowe zapytanie `World`, const): cel na mapie, przechodni dla typu chorążego i w obszarze
      `WalkConnect` kafla chorążego; jednostka sojusznika na celu nie blokuje.
11. **Kursory** ([widgety](../research/kam-remake/gui-widgets.md) §3): systemowe przez GLFW z RGBA sprite'a
    1:1, przezroczystość binarna, hotspot `max(−pivot + offset, 0)`; zestaw tworzony raz. Na ten zakres: `Default` (1), `Info` (452) nad własną jednostką, `Scroll0..7` (2–9) przy przewijaniu
    krawędzią, `Drag` (451) przy przeciąganiu środkowym, ukryty podczas wyboru kierunku. Nad kontrolką `Default`,
    a kursor przewijania wygrywa z `Default`. Animowany `cur1.ani` Remake'a pominięty (spoza oryginalnych zasobów).
    `platform`: tworzenie i wybór kursora, ukrycie, `setCursorPosition` w pikselach bufora (konwersja na współrzędne
    okna w środku).
12. **Zasoby.** `GUI.rxx`, `.fntx` i `.libx` czytane w runtime z instalacji Remake'a, rozszerzając skrót
    z [ADR-0003](0003-asset-pipeline.md) do czasu importera. Atlas UI: `GUI.rxx` + flagi 1159–1163 z `Houses_a.rxx`,
    osobny od `WorldSpriteLayer`. Brak któregokolwiek pliku → gra bez UI z ostrzeżeniem.

## Rozważone alternatywy

- Krawędź `ui → sim` z widokami tylko do odczytu: krawędź spoza grafu modułów, a model danych daje testy `ui` bez
  świata i jedno miejsce tłumaczenia stanu w `game`.
- Świat pod całym oknem z przesuniętym środkiem kamery (Remake): zmiany w terenie, sprite'ach i pickingu; zostaje
  jako wariant zapasowy (pkt 5).
- `.fnt` + `pal0`: bliżej gry z 2000 r., ale wzorcem jest r16397 (`.fntx`); wymaga strony kodowej na język.
- Hit-test po kaflu: klik w głowę wysokiego sprite'a trafia kafel za jednostką; Remake trafia po prostokącie.
- Kursor rysowany w przebiegu UI: klatka opóźnienia i stałe ukrywanie kursora systemowego.
- Pas przewijania w prostokącie mapy: wejście kursorem na panel przewijałoby mapę w lewo.

## Konsekwencje

- Testy z liczbami z researchu: tabela w [przeglądzie](../archive/reviews/ui.md) §2 („Co przypiąć testami”) z celem
  rozkazu według pkt 10 (kafel, cztery ćwiartki, brzeg mapy).
- `Application` w `game` dostaje warstwę wejścia i sesję gry (U0) przed resztą zmian.
- Komentarz `rxx_file.hpp:14-15` („gra nie czyta `.rxx` w runtime”) jest nieaktualny; poprawka w U2.
- Odłożone: minimapa, strony zakładek, skróty grup Ctrl+cyfra (komenda zapisywana w replayu), atak i kursor
  `Attack`, panel cywila i domu, dźwięki (`spSelect`, `sfxCantPlace`), autorepeat skrótów (niezweryfikowany
  w Remake'u), wybór pokazywanego członka inną drogą niż klik. Podział i tryb łączenia z kursorami `JoinYes/No`
  dodały sesje 123–124 (przyciski „Podziel” i „Połącz” w panelu wojska).
- Wycinki implementacji: [roadmapa](../roadmap.md), sekcja „Następna sesja”.
