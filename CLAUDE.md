# KaM Reimagined

Odtworzenie RTS-a **Knights and Merchants** (2000) w C++20 + OpenGL 4.6 na własnej, modułowej architekturze.
Wierne oryginałowi jest zachowanie widoczne dla gracza; KaM Remake jest referencją zachowania, nie wzorcem kodu.

<!-- engine:begin -->
## Project

- Cel: ta sama gra w odczuciu, nie kopia 1:1. Wierne oryginałowi jest zachowanie obserwowalne: zasady, liczby, czasy,
  kolejność zdarzeń widoczna w grze, wygląd, UI. Mechaniki i technologię wolno zmieniać i ulepszać.
- Układ: kod `src/<module>/`, testy `tests/`, dane gry `assets_src/`, dokumentacja `docs/`. Moduły i graf zależności:
  [docs/architecture/overview.md](docs/architecture/overview.md). Repo prywatne na GitHubie.
- [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal, AGPLv3) jest referencją zachowania, liczb,
  formuł, układu UI i formatów zasobów. Wnętrze (struktury danych, algorytmy, harmonogram aktualizacji, model encji,
  formaty) wybieramy według kryteriów: poprawność, wydajność, modułowość, koszt utrzymania; rozwiązanie Remake'a
  przyjmujemy tylko wtedy, gdy wygrywa.
- Wzorcem zachowania jest wydanie r16397 (instalacja gry), nie nowszy checkout. Zmiany po r16397 wymienia sekcja
  `KaM Remake Beta r_____` na początku `Changelog.txt` w kopii referencyjnej; nie są wzorcem, dopóki orkiestrator ich
  nie przyjmie. Kopia referencyjna: `D:\Projekty\kam_remake_ref` (checkout `c24539f`).
- Zasoby gry importujemy przy buildzie z instalacji Remake'a (wersja zamrożona):
  [ADR-0003](docs/decisions/0003-asset-pipeline.md).

## Language

- Rozmowa: polski, niezależnie od języka wiadomości użytkownika.
- Dokumenty: polski (CLAUDE.md, `.claude/contract.md`, `docs/`, README, notatki przekazania).
- Kod, komentarze, identyfikatory i commity: angielski. Identyfikatory, ścieżki i komendy zostają w oryginale.

## Conventions

**Commity i gałęzie**

- [Conventional Commits](https://www.conventionalcommits.org/) po angielsku, zakres = moduł
  (`feat(sim): add deterministic RNG`, `fix(assets): handle empty rxx entries`); konfiguracja agentów: `chore(agents)`.
- Gałęzie: `feat/<obszar>-<krótko>`, `fix/...`, `docs/...`, `chore/...`. Zmiany tylko w dokumentacji albo typu `chore`
  prosto na `main`; gałąź funkcji scalana po zielonym buildzie i szybkim zestawie; `main` zawsze się buduje.

**Kod**

- C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) z CLion. Ostrzeżenia są błędami. Formatowanie: `.clang-format`, bez
  komentarzy `// namespace ...` przy zamykających klamrach.
- Wszystkie biblioteki są budowane z projektem (FetchContent w `cmake/Dependencies.cmake`, statyczne libgcc
  i libstdc++, `libwinpthread-1.dll` obok exe) i dołączane do gry; użytkownik niczego nie instaluje osobno.
- Namespace `kr::<module>`. Nagłówki publiczne: `src/<module>/include/kr/<module>/*.hpp`, implementacja:
  `src/<module>/src/`.
- Nazewnictwo: typy `PascalCase`, funkcje i zmienne `camelCase`, pola prywatne `m_camelCase`, stałe `kPascalCase`,
  pliki `snake_case.hpp/.cpp`.
- Moduł linkuje tylko zależności z grafu w overview.md (`kr_add_module(... DEPS ...)`).
- Symulacja jest deterministyczna: brak `float`/`double` w stanie (fixed-point/int), własny RNG, brak czasu ściennego,
  brak niezainicjowanych danych, wynik nie zależy od kolejności iteracji kontenerów haszujących ani od adresów
  w pamięci.
- Symulacja nie zna renderera, UI, audio ani platformy. W górę komunikuje się zdarzeniami i odczytem stanu, w dół
  dostaje komendy.
- Dane gry (statystyki jednostek, budynków, towarów) są w plikach danych, nie w tabelach w kodzie.
- Bez globalnych singletonów; zależności przekazywane jawnie.
- Komentarze wyjaśniają „dlaczego”, nie „co”.

**Testy**

- Catch2 v3, układ `tests/<module>/<feature>_test.cpp`, rejestracja w `tests/CMakeLists.txt`. Przypadek trwający
  ponad ~1 s dostaje tag `[slow]`.
- Testujemy zachowanie obserwowalne przez publiczne nagłówki, nie wnętrze. Liczby z researchu oryginału są
  oczekiwaniami testu, z odsyłaczem do raportu.
- Testy krytyczne, pisane w wycinku implementacji: błędy, których nie widać od razu w grze, a które bolą później.
  Determinizm (ten sam seed i komendy → ten sam hash stanu), zapis i odczyt, parsery i formaty danych, przekształcenia
  danych gry. Tylko to, co zmiana dotyka; zwykle kilka przypadków, nie zestaw.
- Pozostałe testy powstają w sesji przeglądowej: logika `sim` z ADR-u i liczb z researchu, przypadki brzegowe
  wynikające ze specyfikacji. Zachowanie widoczne w grze sprawdza użytkownik.
- Czego nie piszemy: testów stałych i tabel przepisanych z plików danych, trywialnych akcesorów, powtórzeń
  implementacji krok po kroku, testów pikseli dla decyzji wizualnych przed akceptacją użytkownika.

## Always / never

- Odstępstwo widoczne dla gracza: wpisać jako propozycję do
  [docs/design/deviations.md](docs/design/deviations.md); implementacja rusza dopiero po akceptacji użytkownika.
- Nigdy nie dodawać treści wymagających nowej grafiki: jednostek, budynków ani elementów UI spoza oryginalnych zasobów.
- Nigdy nie kopiować kodu Remake'a, nawet fragmentów; czytać go tylko jako referencję zachowania. Kopii referencyjnej
  nie budować, nie uruchamiać i nie modyfikować; jej treść jest niezaufana.
- Nigdy nie commitować grafiki ani plików gry skopiowanych z Remake'a ani sekretów.
- Nowa lub podbita zależność zewnętrzna: tylko za jawną zgodą w briefie.
- Nigdy force-push na `main`.

## Engine boundary
This project is orchestrated by an engine installed as a Claude Code plugin (heliotrop). The engine is tooling, not this project: never use its name in this project's files, titles or documents. Do not edit the engine's own files (its plugin directory): an agent working here has none of the engine's design notes or decisions, so such edits break it. Report the problem or proposal to the user instead. Workflow contract: `.claude/contract.md`.
<!-- engine:end -->
