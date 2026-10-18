# KaM Reimagined — instrukcje dla Claude

Nowa gra RTS odwzorowująca **Knights and Merchants** (2000) — mechaniki i interfejs praktycznie 1:1 —
na własnej, modułowej architekturze w C++20 + OpenGL.

## Fundamenty (czytaj zawsze)
- **KaM Remake** ([reyandme/kam_remake](https://github.com/reyandme/kam_remake), Delphi/Pascal) to **luźna referencja**:
  źródło zachowania gry, liczb, formuł, układu UI i formatów zasobów. **Nie** przenosimy jego struktury kodu.
  Wierność oceniamy po rozgrywce i UI, nie po podobieństwie kodu.
- Zasoby gry (sprite'y, dźwięki, mapy) pochodzą z lokalnej instalacji KaM Remake i **nigdy nie trafiają do repo**.
- Workflow, role, decyzyjność, raportowanie: [docs/workflow.md](docs/workflow.md) — obowiązuje każdą sesję i agenta.
- Architektura i granice modułów: [docs/architecture/overview.md](docs/architecture/overview.md).
- Decyzje: [docs/decisions/](docs/decisions/) (ADR). Status `Proposed` = jeszcze nie wiąże.
- Wiedza o KaM Remake: [docs/research/kam-remake/](docs/research/kam-remake/) — najpierw tu, potem (przez agenta) do kodu.

## Rola głównej sesji
Główna sesja to **orkiestrator-architekt**: projektuje, deleguje, weryfikuje, raportuje.
Długie czytanie, śledztwa i implementację deleguje do agentów z `.claude/agents/`, równolegle i w tle.
Raport do użytkownika: po polsku, krótko, tylko istotne rzeczy (szablon w workflow.md §3).

## Twarde reguły kodu
- C++20, CMake ≥ 3.28, MSVC (`/W4 /WX /permissive-`). Formatowanie: `.clang-format`.
- Namespace `kr::<module>`. Nagłówki publiczne: `src/<module>/include/kr/<module>/*.hpp`, implementacja: `src/<module>/src/`.
- Nazewnictwo: typy `PascalCase`, funkcje i zmienne `camelCase`, pola prywatne `m_camelCase`, stałe `kPascalCase`,
  pliki `snake_case.hpp/.cpp`.
- Moduł linkuje tylko dozwolone zależności (`kr_add_module(... DEPS ...)`), zgodnie z grafem w overview.md.
- **Symulacja jest deterministyczna**: brak `float/double` w stanie symulacji (fixed-point/int), własny RNG,
  brak czasu ściennego, brak iteracji po kontenerach haszujących wpływającej na wynik, brak zależności od adresów.
- Symulacja nie zna renderera, UI, audio ani platformy. Komunikacja w górę: zdarzenia/odczyt stanu; w dół: komendy.
- Dane gry (statystyki jednostek, budynków, towarów) — data-driven, nie hardkodowane enumy z tabelami w kodzie.
- Bez globalnych singletonów; zależności przekazywane jawnie.

## Komendy
```
cmake --preset win-debug
cmake --build --preset win-debug
ctest --preset win-debug
```
(wymaga środowiska MSVC: „Developer PowerShell for VS")

## Git
Conventional Commits po angielsku, zakres = moduł (`feat(sim): ...`). Szczegóły w workflow.md §6.
