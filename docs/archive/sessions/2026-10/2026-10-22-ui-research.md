# 2026-10-22: sesja 22 — UI w grze: research, projekt, ADR

## Zakres

Według [raportu sesji 21](2026-10-22-save-versioning.md), „Następne sesje” pkt 1. Pierwsza sesja nowego ADR-u:
research GUI Remake'a → notatka projektowa → design review → ADR UI z wycinkami implementacji w roadmapie.

Poza zakresem: implementacja (sesja 23), menu główne, panele domów, budowy i statystyk, minimapa poza miejscem
w układzie, dźwięk.

## Zrobione

- **Research GUI Remake'a** (`1047690`, uzupełnienie w `dc865fd`): [gui-fonts.md](../../../research/kam-remake/gui-fonts.md),
  [gui-widgets.md](../../../research/kam-remake/gui-widgets.md), [gui-gameplay-layout.md](../../../research/kam-remake/gui-gameplay-layout.md),
  [gui-unit-panel.md](../../../research/kam-remake/gui-unit-panel.md), [gui-selection-orders.md](../../../research/kam-remake/gui-selection-orders.md)
  (z uzupełnieniem: komórka kursora i prostokąt trafienia), [gui-texts.md](../../../research/kam-remake/gui-texts.md);
  indeks w [README](../../../research/kam-remake/README.md).
- **Notatka projektowa** [ui.md](../../../design/ui.md) (E1–E12) i **design review** [reviews/ui.md](../../reviews/ui.md)
  (P1–P18, tabela testów z liczbami z researchu).
- **[ADR-0010](../../../decisions/0010-in-game-ui.md)** Accepted: moduł `ui` bez krawędzi do `sim`, skala `S`, układ panelu,
  `glViewport` mapy, wejście i przechwytywanie, widgety, `.fntx` i `.libx`, panel oddziału, zaznaczanie z flagą,
  marsz z wyborem kierunku, kursory systemowe.
- **Odstępstwo #15** (skala UI) w [deviations.md](../../../design/deviations.md).
- **Roadmapa**: wycinki U0–U7 w „Następna sesja (23)”, wiersz statusu UI, pkt 5 i 8 zaktualizowane.

## Decyzje

- Czcionki z `.fntx`, nie `.fnt` + `pal0` — wzorzec r16397 ładuje tylko `.fntx`; Unicode bez stron kodowych.
- `ui` bez zależności od `sim`: `game` wypełnia model panelu i tłumaczy akcje na komendy; `ui` wypełnia
  `render::UiDrawList` — krawędź `ui → sim` byłaby spoza grafu modułów, a `ui` da się testować bez świata.
- Świat rysowany w `glViewport` prostokąta mapy, nie pod całym oknem z przesunięciem kamery — mniej zmian w renderze
  i pickingu; warunek nieprzezroczystych teł panelu sprawdza test w U2, inaczej wariant Remake'a.
- Przewijanie krawędzią na granicach okna (4 px fizyczne), nie prostokąta mapy — inaczej wejście kursorem na panel
  przewija mapę.
- Cel rozkazu marszu = `TerrainPick::tileX/tileY` (odpowiednik `gCursor.Cell` Remake'a, ustalone researchem), nie
  `vertexX/vertexY`.
- Hit-test jednostki: kolumna kafla × `bodyBounds` w pionie, kolejność według komparatora renderu; domy nie zasłaniają.
- Panel pokazuje klikniętego członka grupy (jak Remake), przy jego braku chorążego.
- Przyciski rzędów według kodu Remake'a (Shift+LPM = 25), nie według podpowiedzi (5) — obowiązuje zachowanie.
- Klik w zakładkę odznacza oddział jak w Remake'u, choć strony zakładek jeszcze nie istnieją.
- Kursory systemowe (GLFW), nie rysowane — bez klatki opóźnienia, jak Remake.
- Do wzoru skali dodany warunek `floor(W/1024)`, a `--ui-scale` przycinany do okna logicznego ≥ 1024×720.
- Wycinki U4 i U6 podzielone (U4a/U4b, U6a/U6b) i dodany U0 (rozdzielenie `Application`) — limit ~500 linii.
- Research zaznaczania przeoczył kolor flagi zaznaczonej grupy; sprawdzone w `KM_UnitGroup.pas:2058-2067`
  i poprawione w `gui-selection-orders.md` Q4.
- Kilka zleceń researchu przekroczyło budżet i listę plików z briefu (kontekst 85–180k); pytania o kursory, hit-test
  i teksty wymagały plików spoza briefu.

## Decyzje użytkownika

- Skala UI: całkowita, automatyczna `floor(H/768)` (do 1440p `S = 1`, od 4K `S = 2`), z ręczną zmianą w opcjach.
- Zakres pierwszego ADR-u: ramka panelu (zakładki widoczne, miejsce na minimapę) i działający panel oddziału z rozkazami
  myszą; minimapa później.
- Teksty z tłumaczeń Remake'a, język jako opcja, domyślnie polski.
- Zaznaczanie wierne oryginałowi: jeden oddział klikiem, bez ramki; zaznaczenie widać po kolorze flagi oddziału.

## Otwarte

- Wartości liczbowe z plików binarnych: metryki czcionek, pivoty kursorów, rozmiary sprite'ów 402/404/407/554 —
  odczyta i przypnie testami U1/U2.
- Nieprzezroczystość teł panelu (warunek `glViewport`, ADR-0010 pkt 5) — test w U2.
- Wygląd sprite'ów przycisków armii (23–33) i tła przycisku 402 (UV ×2) niepotwierdzony obrazem — ocena użytkownika
  po U6b.
- Z sesji 17, 18 i 21 bez zmian: faza kontroli wroga `m_tick % 6`, kontrolery rąk z misji, martwa grupa w testach;
  `TileLock::Fenced`, filtr robotnika przy wrogich wieżach; flaga `avoidLockedAsCost`; zapis świata bez odcisku plików
  danych.

## Następne sesje

1. **UI w grze: implementacja U0–U7** według [ADR-0010](../../../decisions/0010-in-game-ui.md). Start: U0, U1, U2, U3 i część
   `sim` z U7 równolegle. Czytać: [roadmapa](../../../roadmap.md) „Następna sesja (23)”, ADR-0010, [przegląd](../../reviews/ui.md)
   §2; research `gui-*` dają implementerzy według briefu. Po U6b ocena wyglądu przez użytkownika.
2. **Płoty pól i winnic** po budowie pól przez robotnika (roadmapa pkt 6).

## Stan

- branch: `main`, commity `1047690`, `dc865fd` i raport; bez niezacommitowanych zmian po commicie raportu; kod
  niezmieniony w tej sesji (bez builda i testów); `main` niewypchnięty.
