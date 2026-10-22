# 2026-10-22: sesja 22 — UI w grze: research, projekt, ADR

## Zakres

Według [raportu sesji 21](2026-10-22-save-versioning.md), „Następne sesje” pkt 1, i [roadmapy](../roadmap.md),
„Następna sesja (22)”. Pierwsza sesja nowego ADR-u: research → notatka projektowa → design review → ADR UI z listą
wycinków implementacji w roadmapie.

- Research GUI Remake'a w wąskich zleceniach: czcionki, rysowanie widgetów i sprite'y `GUI.rxx` z kursorami, układ
  panelu bocznego i rozdzielczość, panel oddziału, zaznaczanie i rozkazy myszą.
- Notatka projektowa `docs/design/ui.md`, design review, ADR UI, wycinki w roadmapie.
- Wygląd i odstępstwa (np. skalowanie UI) do użytkownika.

Poza zakresem: implementacja (druga sesja ADR-u), menu główne, panele domów, budowy i statystyk, minimapa poza
miejscem w układzie, dźwięk.

## Decyzje użytkownika

- Skala UI: całkowita, automatyczna (floor(wysokość okna / 768), min. 1) z ręczną zmianą w opcjach; piksele ostre.
  Odstępstwo widoczne dla gracza, wpis do `deviations.md`.
- Zakres pierwszego ADR-u: ramka panelu (tło, zakładki widoczne i nieaktywne, miejsce na minimapę) i działający panel
  oddziału z rozkazami myszą. Minimapa osobnym wycinkiem później.
- Teksty z tłumaczeń Remake'a, język jako opcja, domyślnie polski (czcionki strony kodowej 1250).
- Zaznaczanie wierne oryginałowi: jeden oddział klikiem, bez ramki. Zaznaczenie widać po zmianie koloru sztandaru
  dowódcy oddziału (zapamiętane przez użytkownika z Remake'a; do potwierdzenia w researchu).

## Decyzje

- Research w sześciu zleceniach (czcionki, widgety i kursory, układ panelu, panel oddziału, zaznaczanie i rozkazy,
  teksty `.libx`) plus mapa naszego kodu (scratchpad). Kilka zleceń przekroczyło budżet czytania i listę plików
  (60–140k kontekstu): pytania o kursory i hit-test wymagały plików spoza briefu.
- Raport zaznaczania przeoczył kolor flagi zaznaczonej grupy; sprawdzone w `KM_UnitGroup.pas:2058-2067` i poprawione
  w `gui-selection-orders.md` Q4 (raport układu panelu miał to dobrze).
- Skala UI: do wzoru użytkownika dodany warunek szerokości `floor(W/1024)`, żeby okno logiczne nie spadło poniżej
  minimum Remake'a przy wąskich, wysokich oknach.
- Czcionki z `.fntx`, nie `.fnt` + `pal0`: wzorzec r16397 ładuje tylko `.fntx`, Unicode bez stron kodowych.
- Przyciski rzędów: modyfikatory według kodu Remake'a (Shift+LPM = 25), nie według podpowiedzi (5).

## Otwarte
