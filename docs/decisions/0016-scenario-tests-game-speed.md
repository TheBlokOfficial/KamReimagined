# ADR-0016: Testy scenariuszowe i prędkość gry

- **Status:** Accepted
- **Data:** 2026-11-01
- **Decyduje:** orkiestrator (zob. [kontrakt](../../.claude/heliotrop/contract.md), sekcja User decisions); format tekstowy
  zamiast `.map` + `.dat` z edytora i wybór scenariusza flagą `--scenario` — użytkownik

## Kontekst
Testy zachowania mają biec na ścieżce gry (świat składany jak w grze, rozkazy przez kolejkę komend, prawdziwe dane),
zastępując usunięty harness ruchu. Scenariusze piszą agenci, bez edytora map. Ten sam scenariusz ma się dać obejrzeć
w grze, w tempie x1–x10 jak w Remake'u (F5–F8). Specyfikacja elementów E1–E6:
[scenario-tests.md](../design/scenario-tests.md), po przeglądzie
[reviews/scenario-tests.md](../archive/reviews/scenario-tests.md); zachowanie prędkości:
[game-speed.md](../research/kam-remake/game-speed.md). Odsyłacze `E2` itd. wskazują elementy notatki.

## Decyzja

1. **Format scenariusza:** własny plik JSON (`tests/data/scenarios/<nazwa>.json`): teren jako siatka znaków z legendą
   i paletą nazw (`assets_src/scenarios/palette.json`), gracze, domy, jednostki, oddziały, rozkazy w tickach (E2).
   Ścisły: każdy nieznany klucz, nazwa, odrzucenie z importu i pole bez obsługi w `sim` to błąd ze ścieżką JSON albo
   wierszem i kolumną siatki. Specyfikacja dla agentów w jednym miejscu: `tests/data/scenarios/README.md`.
2. **Moduły:** parser `kr/data/scenario_file.hpp` (tylko nazwy i liczby, yyjson), przekład i wykonawca
   `kr/game/scenario.hpp`. Nic nie dochodzi do `sim`.
3. **Przekład przez importer misji:** scenariusz staje się w pamięci `MapFile` i `MissionScript` (`SET_HOUSE`,
   `SET_UNIT`, `SET_GROUP`, `SET_ALLIANCE`), które przechodzą przez `loadOriginalMap` z misją i `buildWorld`
   (`kr/game/world_assembly.hpp`). Teren, przechodniość, wygląd, domy i formacje powstają tymi samymi regułami co
   z mapy i misji Remake'a. Współrzędne: kafle od 0; `at` domu = argument `SET_HOUSE`, `at` oddziału = flaga.
4. **Rozkazy:** wpis z `tick: t` jest kolejkowany przez `World::enqueue(ręka właściciela, …)`, gdy
   `tickCount() == t`, w kolejności pliku, przez jedną funkcję `issueDueOrders` wspólną dla testów (`ScenarioRun`)
   i gry (`GameSession`). Źródło jak klik gracza. Harmonogram nie jest stanem świata; po `loadWorld` wykonawca wznawia
   od pierwszego wpisu z `tick >= tickCount()`, więc format zapisu się nie zmienia.
5. **Testy:** bez okna, tick za tickiem bez zegara; `SKIP` bez `KR_KAM_REMAKE_DIR`. Każdy test scenariusza sprawdza
   też determinizm: zapis i wczytanie w połowie (przed co najmniej jednym rozkazem) daje ten sam hash na końcu,
   powtórka ten sam ciąg hashów.
6. **`--scenario <plik>` w grze:** świat z wykonawcy zamiast mapy; seed i ręka lokalna ze scenariusza, `--seed`
   i `--hand` je nadpisują; wyklucza się z `--map` i opcjami generatora (E4).
7. **Prędkość gry:** F5–F8 = x1, x3, x6, x10; klawisz bieżącej prędkości wraca do x1; start zawsze x1. Mnożnik
   (liczba całkowita) skaluje tylko czas podany pętli symulacji, nie kamery ani wejścia. Limit 0,5 s czasu gry na
   klatkę (5 ticków × mnożnik), nadwyżka przepada ([#32](../design/deviations.md), przyjęte przez użytkownika). Symulacja
   nie zna prędkości (E5).
8. **Wskaźnik prędkości:** zegar GUI.rxx 556–571 i etykiety `x3` oraz czas gry `HH:mm:ss` jak w Remake'u, widoczne przy
   prędkości ≠ x1 (E6).

## Rozważone alternatywy
- `.map` + `.dat` z edytora Remake'a → agent nie stworzy scenariusza bez edytora; zmiana nieczytelna w diffie.
- Builder w C++ w testach → scenariusz żyje w kodzie testu, więc obejrzenie go w grze wymaga wkompilowania w exe.
- Wypełnianie pól `OriginalMap` lub `Terrain` wprost → omija reguły misji (droga przy wejściu, spłaszczenie, układ
  formacji, `tileBase`), więc test sprawdzałby inny świat niż gra.
- Osobne źródło rozkazu „skrypt” → bramka traktuje je jak AI; rozkaz scenariusza to klik gracza.
- Nadrabianie zaległości jak w Remake'u → stan długu i skok tempa po przycięciu; różnica widoczna tylko po długim
  przycięciu.

## Konsekwencje
- Scenariusz to drugi front importera `.map` + `.dat`; przejdzie razem z nim na własny format mapy (#11).
- Zawartość domu (`stock`) i stan budowy dochodzą do formatu z G1 i G2; kontroler ręki (`controller`) z AI. Do tego
  czasu loader zwraca błąd „nieobsługiwane”.
- Odłożone: prędkość w zapisie gry, zmiana klawiszy i mnożników, `ShowGameSpeed` (menu opcji, faza 5); zapis gry przy
  `--scenario` niesie ścieżkę i hash scenariusza; pauza; opcja `ShowGameTime` (sam czas gry przy x1, domyślnie
  wyłączona, [game-speed.md](../research/kam-remake/game-speed.md) §4).
- Wycinki implementacji i kolejność: [scenario-tests.md](../design/scenario-tests.md), sekcja Wycinki.
