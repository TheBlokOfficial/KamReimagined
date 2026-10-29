# 2026-10-29: sesja 51, ruch `standard2` i szturm

## Zakres

- W zakresie: zwiad i raport dla użytkownika (zmiany kodu dopiero po raporcie): `standard2` jako jedyny tryb ruchu
  i los pozostałych trybów; usterki `standard2` z gry (cofanie i boki, słaba koordynacja grupy, „sznurki”, rozdzielanie
  przy omijaniu przeszkód, ruch „jak roboty” — wszyscy w tę samą stronę); szturm (brak animacji, przycisk nie gaśnie
  i da się go spamować, inne usterki łańcucha).
- Poza zakresem: sesja przeglądowa walki, poprawki po przeglądzie (sesja 45), porządki worktree.

## Wymagania użytkownika (z test gry po sesji 50)

1. `standard2` domyślny i jedyny; bez flagi trybu. Pozostałe tryby: usunięcie (rekomendacja użytkownika) albo archiwum.
2. Ruch grupy: bez cofania i kroków w bok, koordynacja grupowa; bez długich kolumn jednostek tam, gdzie niepotrzebne;
   omijanie dużych przeszkód całą grupą po trasie dowódcy (było w innym trybie); naturalny, nie jednakowy ruch
   członków (jak w Remake'u — każdy idzie do swojego celu po swojemu). Pomysł użytkownika: członek trzyma się
   kolumny przesuniętej bocznie względem dowódcy (w stronę swojego slotu), zamiast iść prosto do celu.
3. Szturm: brak animacji szturmu (jednostki tylko idą szybciej), przycisk się nie wyłącza i da się go spamować;
   przeskanować cały łańcuch szturmu.

4. Szturm (dopisek): czasem szturmujący staje, bo wpadł na innego, mimo opóźnienia rzędów. Cel użytkownika: zgodność
   z Remake'iem r16397 (Remake robi to dobrze), bez własnych reguł.

## Log decyzji

- deviation: plan skill — etap zwiadu ma niezależne wycinki researchera; plan implementacji powstanie po raporcie.
- Zwiad (6 × researcher sonnet): [removal-map](../design/std2-recon/removal-map.md),
  [order-side](../design/std2-recon/order-side.md), [walk-side](../design/std2-recon/walk-side.md),
  [leader-route](../design/std2-recon/leader-route.md), [group-walk-start](../research/kam-remake/group-walk-start.md),
  [storm-issues](../design/combat-recon/storm-issues.md).
- Tryby `standard`, `alternative`, `flow`, `flow2`: usunięcie (rekomendacja użytkownika; archiwum = historia git).
  Przed usunięciem `alternative` wyciągnąć z niego pasy (`group_lanes`), pierwszeństwo dowódcy i start rzędów —
  to gotowe kawałki do naprawy `standard2`. Zapis v17 → v18.
- Szturm: animacja to błąd portu (`animationOf(StormAction)` zawsze `Walk`, Remake: `Special`). Przycisk aktywny
  w biegu i stop na zajętym kaflu są zgodne z Remake'iem r16397 — zostają (cel użytkownika: zgodność z Remake'iem).
- Ruch „jak roboty”: Remake też liczy każdemu własny A* do własnego slotu w tym samym ticku, z tym samym kształtem
  remisów; różnica jest w interakcjach (kaskady zamian, kolejność aktualizacji), nie w samym rozkazie.

## Decyzje użytkownika

- Plan zwiadu przyjęty; tryby usunąć, `standard2` jedynym trybem.
- Szturm: stop po wpadnięciu na stojącego/biegnącego przed nim jest zgodny z Remake'iem i zostaje; ale tylny
  szturmujący wpadający na przedniego przy tej samej prędkości na prostej bez przeszkód to błąd do naprawy.
- Przycisk szturmu: wyłączać, jeśli da się rzetelnie ustalić moment, od którego szturm znów działa (odstępstwo
  zaakceptowane warunkowo). Ocena orkiestratora: da się — szturm ignorują dokładnie członkowie w `StormAction`
  (także w opóźnieniu rzędu), więc przycisk i skrót wyłączone, dopóki choć jeden członek grupy ma `StormAction`.
- Kolumna przesunięta w bok (pasy): na razie nie ruszać — przesunięcie liczone ze startu psuje się przy ponownym
  rozkazie, gdy grupa jest rozbita. Pasy przeniesione jako reguła wyłączona, nie usunięte.

## Log decyzji (wdrożenie)

- Wycinki: M1 = mapa A+B (CLI, enum, kasacja Flow; zapis v18), M2 = C+D (kasacja `standard`/`alternative`,
  `shieldLeader`, `rowDepart`, `lanes` jako reguły sekcji `group`, wszystkie wyłączone — zachowanie bez zmian),
  M3 = naprawa zamian + testy, M4 = pomiar i włączanie reguł. Szturm: S1 (`sim`: animacja, zderzenie tylnego),
  S2 (`game`/`ui`: przycisk). Fala 1: M1 ‖ S1 ‖ S2.
- M2 nie podbija wersji ponad 18 (v18 nie wyszła poza sesję); odświeża tylko odcisk schematu.

## Odłożone

