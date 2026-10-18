# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”.

## Faza 0: fundamenty (w toku)
Cel: deterministyczny rdzeń, przyjęte decyzje architektoniczne, działający import zasobów i model terenu.
Wyjście z fazy: pierwszy obraz z gry, czyli teren z oryginalnej mapy wyrenderowany z naszych paczek zasobów.

| Obszar | Stan |
|---|---|
| ADR-0001 stos, ADR-0002 rdzeń symulacji, ADR-0003 pipeline zasobów | Accepted (sesja 2) |
| `core`: Fixed, Rng, StateHasher, strumienie binarne, testy Catch2 | Gotowe (sesja 2) |
| Research: formaty, symulacja, inwentaryzacja zasobów, teren | Gotowe |
| Przegląd projektu (`design-reviewer`) ADR-0002 i terenu | Do zrobienia |
| ADR-0004 teren | Do zrobienia |
| Mapa „sprite → nazwa semantyczna” | Do zrobienia |
| Moduł `data` (czytnik `.rxx`), importer zasobów | Do zrobienia |

## Następna sesja (3)

Kolejność z zależnościami. Kroki w jednym punkcie idą równolegle. Każdy brief mieści się w ~150k tokenów.

0. **Porządki**
   - `session-doctor` na sesji 2 (`03cdcb05-456d-4ed7-92ba-58543e26a847`). Poprawki z raportu wprowadza architekt.
   - Kod referencyjny KaM Remake przenieść z katalogu tymczasowego w stałe miejsce poza repo, np. `D:\Projekty\kam_remake_ref`. Zapisać ścieżkę w `docs/research/kam-remake/README.md`.
1. **Przeglądy projektu** (`design-reviewer`, równolegle)
   - Rdzeń symulacji: generator losowy (Park-Miller czy nowoczesny, z osobnymi strumieniami), kolejność ticku, model encji i zadań, komendy, snapshot do interpolacji, hash stanu.
   - Teren: siatka logiczna na kaflach czy na wierzchołkach, blendowanie, konwersja map, skalowanie do 1024².
2. **Decyzje architekta** (pragmatyczne, D2)
   - Rewizja ADR-0002 według przeglądu. Ewentualna wymiana `core::Rng` robiona przez `cpp-implementer` i `test-engineer`.
   - ADR-0004 teren, od razu Accepted.
3. **Research mapy sprite'ów** (`kam-researcher`, trzy osobne briefy równolegle): jednostki (`unit.dat`), domy (`houses.dat`), obiekty mapy (`mapelem.dat`). Może ruszyć razem z punktem 1.
4. **Moduł `data`: czytnik `.rxx`** (`cpp-implementer`). Zależność zlib przez FetchContent. Testy porównują wynik z eksportem PNG użytkownika jako wzorcem. Może ruszyć po punkcie 0, niezależnie od 1–3.

Poza sesją 3: importer `tools/asset_import` (po punktach 3 i 4), cooker, renderer terenu.
