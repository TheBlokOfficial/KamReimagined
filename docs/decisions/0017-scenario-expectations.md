# ADR-0017: Oczekiwania i wspólne kontrole w scenariuszach testowych

- **Status:** Accepted
- **Data:** 2026-11-01
- **Decyduje:** użytkownik

## Kontekst
Scenariusz z [ADR-0016](0016-scenario-tests-game-speed.md) opisuje tylko świat i rozkazy; warunek zaliczenia jest
w osobnym teście C++. Każdy nowy scenariusz wymaga więc kodu, a gra z `--scenario` nie pokazuje werdyktu. Planowana
lista (kilkanaście scenariuszy wojska, potem gospodarka) ma pokryć przypadki brzegowe zaimplementowanych mechanik
i odtwarzać zgłoszone błędy.

## Decyzja
- Scenariusz niesie sekcję `expect` (warunki w czasie: w ticku, do ticka, w przedziale) dla oddziałów, jednostek
  i domów. Jeden ogólny test w `ctest` przebiega każdy plik z `tests/data/scenarios/`.
- Każdy scenariusz przechodzi wspólne kontrole: powtórka z tym samym ciągiem hashów, zapis i wczytanie w połowie,
  żadna jednostka na kaflu nieprzechodnim, brak postoju ponad próg przy rozkazie marszu.
- `knownBug` oznacza scenariusz odtwarzający otwarty błąd: wynik jest widoczny, szybki zestaw nie robi się czerwony.
- Gra z `--scenario` podaje wynik oczekiwań.
- Progi bez liczby z researchu ustala orkiestrator lub implementer i zapisuje w scenariuszu.

Słownik warunków i wycinki: [scenario-tests.md](../design/scenario-tests.md) E7–E8; specyfikacja formatu po
implementacji: `tests/data/scenarios/README.md`.

## Rozważone alternatywy
- Warunki tylko w C++ → każdy scenariusz wymaga kodu, a werdykt w grze nie istnieje.
- Osobny język skryptowy warunków → za duży koszt jak na stałą listę warunków; słownik JSON rośnie z potrzebami.

## Konsekwencje
- Nowy test to zwykle jeden plik JSON; `ctest --preset debug -L scenario` sprawdza wszystkie.
- Warunki spoza słownika nadal w C++.
- Odłożone: seria seedów ze statystyką wyników ([scenario-tests.md](../design/scenario-tests.md) E9).
