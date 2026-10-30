# 2026-10-30: sesja 56, notatki projektowe G1 i design review

## Zakres

- W zakresie: dwie notatki projektowe G1 (produkcja: `docs/design/economy-g1-production.md`, logistyka:
  `docs/design/economy-g1-logistics.md`) z rozstrzygnięciem pytań „Otwarte” z sesji 55; sprawdzenie walki wobec
  cywili (brief z sesji 55); design review per notatka; ADR gospodarki G1.
- Poza zakresem: implementacja G1, mapa kodu i lista wycinków G1, research G2, wojsko, sesja przeglądowa, push.

## Log decyzji

- Walka a cywile (researcher): kod walki obsługuje cywila jako cel, bez zmian dla G1; warunek: cywile poza grupami.
- Funkcje Remake'a spoza oryginału (dom zamknięty dla pracownika, punkt ścinki i tryby drwala, tryb „zabierz”) poza
  G1; ewentualne odstępstwa później.
- Dane domów: towary i pracownik w `houses.json`, liczby z `houses.dat`, test zgodności na prawdziwych danych.
- Logistyka: oferty i popyt wyliczane z liczników domu i rekordów dostaw zamiast list Remake'a; rekord dostawy
  zwalniany raz.
- Wzrost drzew: kolejka zdarzeń zamiast skanu (ADR-0004 pkt 14 zostawia wybór).
- Notatki piszę sam (kontrakt), czytając tylko raporty wskazane przez sesję 55; review po notatce w tle.

- Review produkcji (37 keep, 5 replace, 4 open): poprawki C1, C7, H6, D3, T7/T9, W6, P5 naniesione; open T8, C4, P5
  rozstrzygnięte odczytem Remake'a (`KM_Terrain.pas:535-538`, `KM_UnitTaskMining.pas:299-303`,
  `KM_Units.pas:1416-1419`); §1 (funkcje Remake'a spoza oryginału) do użytkownika.
- Review logistyki (31 keep, 1 replace, 3 open): L12 szum z bezstanowego `RngKey` (ADR-0002) zamiast wspólnego
  strumienia; L14 pełna lista wyzwalaczy, faza po `m_passability.update`; L21 `Pool<Delivery>`; open L15 i L17
  rozstrzygnięte odczytem `KM_HandLogistics.pas:1360-1387, 2090-2125`; R7: `Passability::WalkRoad` w istniejącym
  `PassabilityCache`. Liczniki popytu ujednolicone (H2 = L5).

## Odroczone

- E1 `economy-house-data.md:94`: „drwal przy `wmChopAndPlant` przestaje” — błąd, sadzi (`KM_UnitTaskMining.pas:98`).
