# 2026-10-24: sesja 32, tryb ruchu alternatywnego, domknięcie

## Zakres

- W zakresie: code review I2 i I4, testy `test-writer` dla trybu (ADR-0012, przegląd „Testy do przypięcia”, luki
  z review I1), poprawki, pomiar na poligonie (ADR pkt 13), tryb ruchu w tytule okna (prośba użytkownika).
- Poza zakresem: merge do `main` (chmura pushuje tylko na gałąź sesji; instrukcja dla użytkownika w raporcie), walka
  część 2, zmiany trybu standardowego.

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

## Odłożone

- ADR pkt 10: dopisać, że trasę pasów czyści się też przy zmianie składu grupy (śmierć, podział, dołączenie) — uwaga z review.
- Do sprawdzenia: R4 liczy szeregi według starego kierunku (`group_order.cpp:91-121`); ADR pkt 9 mówi o szeregach
  nowego szyku; przy 180° wychodzi to samo, przy 90° niesprawdzone.
- proving-ground.md: dopisać opcję `--alt-scenarios` (rodziny F, R, D-past).
- Oba tryby: obcy, który nie umie chodzić, stojący na dokładnym celu dowódcy, blokuje rozkaz bez końca (test-writer,
  2000 ticków) — sprawdzić z Remake'iem, czy tak samo.
