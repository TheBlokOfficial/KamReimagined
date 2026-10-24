# 2026-10-24: sesja 32, tryb ruchu alternatywnego, domknięcie

## Zakres

- W zakresie: code review I2 i I4, testy `test-writer` dla trybu (ADR-0012, przegląd „Testy do przypięcia”, luki
  z review I1), poprawki, pomiar na poligonie (ADR pkt 13), tryb ruchu w tytule okna (prośba użytkownika).
- Poza zakresem: merge do `main` (chmura pushuje tylko na gałąź sesji; instrukcja dla użytkownika w raporcie), walka
  część 2, zmiany trybu standardowego.

## Zrobione

- Tryb ruchu w tytule okna: `… FPS | tick N | movement standard|alternative | …` z `World::movementMode()`;
  `src/game/src/application.cpp`, `26a1a63`.
- Code review I2 i I4: approve with fixes, 3× minor; poprawki scalone `32f5a85`: pętla zamian W2 przy zerowych progach
  (`unit_interaction.cpp`, `tryExchange`, `2cacb66`), maski pasów liczone raz na rozkaz w pamięci podręcznej poza
  stanem (`group_lanes.cpp`, `World::m_laneCache`, `ab1c70a`; CSV poligonu identyczne bajt w bajt).
- Testy trybu (`e1099d9` + test regresji W2): punkty 1–8 przeglądu
  [„Testy do przypięcia”](../design/reviews/alt-movement-mode.md), luki I1 (obcy na kaflu rezerwacji, odrzucenie
  rezerwacji przy wczytaniu), zapis w trakcie W2/W1b; `tests/sim/group_order_test.cpp`, `world_save_test.cpp`.
- Pomiar ADR pkt 13: [alt-mode.md](../design/movement-recon/reports/alt-mode.md) (`d218aa9`, `2af18f0`); opcja
  `--alt-scenarios` w [proving-ground.md](../design/movement-recon/reports/proving-ground.md). Werdykty: P2, W2, W1b,
  R4 (`rowDepartGap` 4), E10 zostają; F6 wyłączone (`lanes: false`, `2bc663e`).
- ADR-0012 pkt 10: czyszczenie pasów przy zmianie składu grupy, pamięć podręczna masek (`2ff4e3b`).

## Decyzje

- Gałąź sesji `claude/funny-turing-2tyiji` przesunięta fast-forwardem na `claude/ecstatic-ramanujan-bxk364` (sesja 31)
  — decyzja użytkownika; na `main` nie było sekcji sesji 32.
- deviation: build na Linuksie (`build/linux`, GCC 13, `KR_WARNINGS_AS_ERRORS=OFF`, GLFW bez X11/Wayland, zależności
  z klonów git w scratchpadzie) zamiast `check` z kontraktu — sesja w chmurze.
- Tytuł okna: `| movement standard|alternative |` po ticku, z `World::movementMode()` (świat po wczytaniu zapisu
  pokazuje tryb z zapisu, nie z argumentu).
- Code review I2/I4: approve with fixes, 3× minor. Poprawki W2 (pętla zamian przy zerowych progach) i koszt pasów
  (maska trasy raz na rozkaz, zachowanie identyczne) w worktree `wip/alt-review-fixes`; brakujące testy zapisu
  (E6, ADR pkt 8) dopisane do zadania test-writera.
- Pomiar ([alt-mode.md](../design/movement-recon/reports/alt-mode.md), `d218aa9`): P2, W2, W1b, R4 (`rowDepartGap` 4),
  E10 zostają; F6 (pasy) z W2 daje 9 timeoutów w D-past n=60 → według ADR pkt 13 `lanes: false`, chyba że poprawka
  pętli W2 usunie zator (ponowny pomiar D-past po scaleniu poprawek).
- Testy trybu (`e1099d9`): punkty 1–8 przeglądu, luki I1 (a)(b), zapis w trakcie W2/W1b; bez defektów; 279 linii
  (limit ~250, przyjęte). Pkt 4: 144 z exp-turn.md to średnia B po rozmiarach — test sprawdza średnią i n=60 Alt < Std.
- `lanes: false` (ADR pkt 13: element z regresją wyłącza orkiestrator) — po poprawce W2 nadal 7 timeoutów w D-past
  n=60 (bez pasów 0); koszt: rozłam grupy przy przeszkodzie wraca (D-past `splitMembers` 1 → 922), czas krótszy
  (D-past −42%, H −17%). Kryterium powrotu: 0 timeoutów w D-past n=60 i rozłam ≈ 0.
- Test `readMovementRules` (brakujący i nadmiarowy klucz) przepięty z `lanes` na `rowDepart` — szukał tekstu
  `"lanes": true`.

## Decyzje użytkownika

- Sesja 32 na gałęzi sesji 31: `claude/funny-turing-2tyiji` przesunięta na `claude/ecstatic-ramanujan-bxk364`.
- Tryb ruchu ma być widoczny w tytule okna.

## Otwarte

- Merge do `main` nie zrobiony (chmura pushuje tylko na gałąź sesji) — robi użytkownik; potem ocena trybu w grze.
- Pełny `check` (Windows, MinGW, `-Werror`) nie uruchamiany; Linux: Debug bez `-Werror`, `ctest -E kr_core_tests`
  665/665. `kr_core_tests` nie kompiluje się pod GCC/Linux (`state_hasher_test.cpp:25`, `archive_test.cpp:50`).
- Zator pasów F6 × zamiany W2 przy n=60 za przeszkodą (mechanizm: hipoteza z klatki `D-n60r12-lakepast2`,
  [alt-mode.md](../design/movement-recon/reports/alt-mode.md)).
- Pasy F6, rozsiane małe przeszkody (uwaga użytkownika, analiza kodu): korytarz dowódcy jest darmowy dla członka, gdy
  jego pas przecina choć jeden kafel nieprzechodni (`group_lanes.cpp:109-114`), a kara `laneOffPenalty` jest płacona
  za każdy kafel poza pasem (`pathfinder.cpp:158-161`). Przy wielu małych górkach obejście każdej kosztuje osobno,
  zjazd na trasę dowódcy raz, więc członkowie bliscy dowódcy idą wężykiem za nim mimo równie szerokiego przejścia
  obok. Warunek powrotu pasów oprócz 0 timeoutów: scenariusz rozsianych górek bez wężyka. Kandydaci: korytarz dopiero
  przy pasie zablokowanym na dłuższym odcinku albo kara rosnąca z odległością od pasa.
- R4 liczy szeregi według starego kierunku (`group_order.cpp:91-121`), ADR pkt 9 mówi o szeregach nowego szyku; przy
  180° to samo, przy 90° niesprawdzone.
- Oba tryby: obcy, który nie umie chodzić, stojący na dokładnym celu dowódcy blokuje rozkaz bez końca — porównać
  z Remake'iem.
- Pamięć podręczna masek pasów ma jeden wpis: przeplanowania na przemian dla dwóch grup budują maski za każdym razem.
- Do decyzji użytkownika: czy P2 (pkt 6) i dowódca na celu (pkt 11) wchodzą też do trybu `standard`.

## Następne sesje

1. **Ocena trybu alternatywnego w grze** (użytkownik, po merge do `main`): `--movement-mode alternative`, tryb
   w tytule okna. Uwagi z gry → sesja poprawek trybu; wtedy też zator F6 × W2 i R4 przy 90°.
   Start: ten raport, [ADR-0012](../decisions/0012-alternative-movement-mode.md).
2. **Walka, część 2** (C1a, C2a od nowa): według [roadmapy](../roadmap.md) i
   [raportu sesji 29](2026-10-24-combat-impl-1.md).

## Stan

- branch: `claude/funny-turing-2tyiji` (wypchnięta; zawiera całą gałąź sesji 31 i `main`); niezacommitowane zmiany:
  nie; checks: build Linux Debug (bez `-Werror`), `ctest -E kr_core_tests` 665/665; pełny `check` nie uruchamiany.
