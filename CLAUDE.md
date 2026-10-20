# KaM Reimagined — instrukcje dla Claude

Odtwarzamy grę RTS **Knights and Merchants** (2000) na własnej, modułowej architekturze w C++20 + OpenGL 4.6.

## Zakres gry
- Cel: ta sama gra w odczuciu, nie kopia 1:1.
- Wierne oryginałowi jest zachowanie obserwowalne: zasady, liczby, czasy, kolejność zdarzeń widoczna w grze, wygląd, UI.
- Mechaniki i technologię wolno zmieniać i ulepszać. Odstępstwo widoczne dla gracza jest decyzją D3
  ([workflow.md §2](docs/workflow.md)), a rejestr odstępstw to [deviations.md](docs/design/deviations.md).
- Nie dodajemy treści wymagających nowej grafiki: jednostek, budynków ani elementów UI spoza oryginalnych zasobów.

## KaM Remake
- [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal) jest referencją zachowania, liczb, formuł,
  układu UI i formatów zasobów. Nie jest wzorcem kodu.
- Wnętrze (struktury danych, algorytmy, harmonogram aktualizacji, model encji, formaty) wybieramy według kryteriów:
  poprawność, wydajność, modułowość, koszt utrzymania. Rozwiązanie Remake'a przyjmujemy tylko wtedy, gdy wygrywa
  według tych kryteriów.
- Projekt mechaniki oparty na researchu Remake'a przechodzi przez `design-reviewer` przed ADR-em lub implementacją.
- Wiedza o Remake'u: [docs/research/kam-remake/](docs/research/kam-remake/). Brakującą zdobywa `kam-researcher`.
- Zasoby gry importujemy przy buildzie z instalacji Remake'a (zamrożona wersja); w repo nie ma grafiki ani plików
  skopiowanych z Remake'a. Projekt jest prywatny. Szczegóły: [ADR-0003](docs/decisions/0003-asset-pipeline.md).
- Kodu Remake'a (AGPLv3) nie kopiujemy, nawet fragmentów: czytamy go tylko jako referencję zachowania.

## Dokumenty
- [docs/workflow.md](docs/workflow.md): role, decyzje, rytm sesji, delegowanie, git, zasady dokumentów.
  Obowiązuje każdą sesję i każdego agenta. Główna sesja czyta go przed pierwszą odpowiedzią.
- [docs/roadmap.md](docs/roadmap.md): plan i status. Sesja zaczyna od sekcji „Następna sesja” i aktualizuje ją na koniec.
- [docs/architecture/overview.md](docs/architecture/overview.md): moduły i graf zależności.
- [docs/decisions/](docs/decisions/): ADR-y. Status `Proposed` nie wiąże.

## Twarde reguły kodu
- C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) z CLion. Ostrzeżenia są błędami. Formatowanie: `.clang-format`, bez komentarzy
  `// namespace ...` przy zamykających klamrach.
- Wszystkie biblioteki są budowane z projektem i dołączane do gry; użytkownik niczego nie instaluje osobno.
- Namespace `kr::<module>`. Nagłówki publiczne: `src/<module>/include/kr/<module>/*.hpp`, implementacja: `src/<module>/src/`.
- Nazewnictwo: typy `PascalCase`, funkcje i zmienne `camelCase`, pola prywatne `m_camelCase`, stałe `kPascalCase`,
  pliki `snake_case.hpp/.cpp`.
- Moduł linkuje tylko zależności z grafu w overview.md (`kr_add_module(... DEPS ...)`).
- **Symulacja jest deterministyczna:**
  - brak `float`/`double` w stanie symulacji (fixed-point/int)
  - własny RNG
  - brak czasu ściennego
  - wynik nie zależy od kolejności iteracji kontenerów haszujących ani od adresów w pamięci
- Symulacja nie zna renderera, UI, audio ani platformy. W górę komunikuje się zdarzeniami i odczytem stanu,
  w dół dostaje komendy.
- Dane gry (statystyki jednostek, budynków, towarów) są w plikach danych, nie w tabelach w kodzie.
- Bez globalnych singletonów; zależności przekazywane jawnie.

## Budowanie
CMake, Ninja i GCC nie są w `PATH`. Przed budowaniem w PowerShell:
```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # testy na prawdziwych danych gry
```
Formatowanie: `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <pliki>` (clang-format dołączony do CLion).
Jeśli katalog CLion nie istnieje (zmienia się po aktualizacji), znajdź `CLion*` w `D:\Programy\JetBrains`.
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```
Build w worktree lub nowym katalogu builda bierze źródła zależności z głównego checkoutu, bez pobierania (FetchContent
potrafi zawisnąć bez limitu czasu): do `cmake --preset debug` dodaj
`-DFETCHCONTENT_SOURCE_DIR_<NAZWA>=D:/Projekty/KamReimagined/build/debug/_deps/<nazwa>-src` dla ZLIB, GLFW, STB,
YYJSON i CATCH2.

## Git
Conventional Commits po angielsku, zakres = moduł (`feat(sim): ...`). Reszta: [workflow.md §6](docs/workflow.md).
