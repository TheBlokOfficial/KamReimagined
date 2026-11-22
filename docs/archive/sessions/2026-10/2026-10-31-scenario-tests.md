# 2026-10-31: Testy scenariuszowe (sesja poboczna)

## Zrobione

- Ustalono plan sesji pobocznej testów scenariuszowych: cel, decyzje, wymogi i wycinki 1–3 (niżej). Key files: [roadmapa](../../../roadmap.md)

## Stan

- Branch: main
- Uncommitted changes: `docs/roadmap.md`, `docs/decisions/README.md`, `docs/design/product-directions.md`, ta notatka
- Last check: not run
- **Cel:** testy zachowania na ścieżce gry: mała mapa z misją, `World` złożony jak w grze, N ticków bez okna, asercje. Najpierw wojsko (ruch, walka), gospodarka po logistyce G1.
- **Decyzje (2026-10-30):** scenariusz to `.map` + `.dat` z edytora Remake'a, w repo w `tests/data/scenarios/`; `World` składany ze struktur w pamięci (`OriginalMap`), żeby własny format mapy był później tylko drugim loaderem; bez `KR_KAM_REMAKE_DIR` testy robią `SKIP`.
- **Wymogi:** gra i testy składają świat tą samą funkcją; prawdziwe dane (`unit.dat` z łatkami, `units.json`, `mapelem.dat`, `movement.json`); brak danych to błąd lub `SKIP`, nigdy cicha degradacja; rozkazy przez `World::enqueue`; testy w `ctest`.

## Zostało

- Wycinki 1–3: nierozpoczęte.
- Mapa `march_obstacle` (edytor r16397, przed wycinkiem 2): najmniejsza, trawa, blok gór z jednym przejściem, 9 mieczników gracza 0 na zachodzie. Do przygotowania poza kodem.
- Open questions: które scenariusze wojskowe z Odłożone → Wojsko wejdą jako następne — ustalić z właścicielem projektu w wycinku 3.

## Następne kroki

Wykonanie wycinków: `implementer` (sonnet), potem `verifier`.

1. Składanie świata bez okna: API w `game` (np. `kr/game/scenario.hpp`, w `src/game/include/`), które ładuje same dane symulacji z błędem przy brakach i składa `World` z `OriginalMap` (przeniesiony `buildWorld` z `src/game/src/application.cpp`); gra przechodzi na to API. Do ok. 250 linii zmian. Czytaj: `src/game/src/application.cpp:162-600`, `src/game/include/kr/game/original_map.hpp:100-193`, `src/sim/include/kr/sim/world.hpp:60-80`. Gotowe, gdy: gra z `--map` startuje jak przedtem, szybki zestaw zielony.
2. Pierwszy test: `tests/game/scenario_support.hpp` (wczytanie, N ticków, hash po zapisie i wczytaniu oraz przy powtórce) i `tests/game/scenario_march_test.cpp`: marsz przez wąskie przejście, wszyscy na slotach, nikt nie utknął. Mapa `march_obstacle` z sekcji Zostało. Czytaj: API z wycinka 1, `tests/data/scenarios/`. Gotowe, gdy: test marszu przechodzi (wszyscy na slotach, nikt nie utknął), hash zgodny po zapisie, wczytaniu i przy powtórce, test uruchamia się w `ctest`.
3. Lista następnych scenariuszy z Odłożone → Wojsko, ustalana z właścicielem projektu. Czytaj: [roadmapa](../../../roadmap.md), sekcja Odłożone. Gotowe, gdy: TODO (brak kryterium w roadmapie).
