# KaM Reimagined — instrukcje dla Claude

Odtwarzamy od nowa grę RTS **Knights and Merchants** (2000) na własnej, modułowej architekturze w C++20 + OpenGL 4.6.

**Filozofia: to ma być ta sama gra w odczuciu, nie kopia 1:1.**
- **Wolno:** zmieniać i usprawniać mechaniki oraz stosować nowocześniejsze rozwiązania techniczne: multiplayer i synchronizację, blendowanie terenu, generowanie świata, natywne rozdzielczości, kolory.
- **Nie dodajemy treści wymagających nowej grafiki:** nowych jednostek, budynków ani elementów interfejsu spoza oryginalnych zasobów.
- Każde **widoczne dla gracza** odstępstwo od oryginału zapisujemy w [docs/design/deviations.md](docs/design/deviations.md).

**Wierność dotyczy tego, co gracz widzi i czuje, a nie tego, jak to działa pod maską.**
- **Wierne** ma być zachowanie obserwowalne: zasady, liczby, czasy, kolejność zdarzeń widoczna w grze, wygląd i UI.
- **Nowoczesne, modułowe i najlepsze dostępne** ma być wnętrze: struktury danych, algorytmy, harmonogram aktualizacji, model encji, formaty.
  Nie odtwarzamy rozwiązań Remake'a tylko dlatego, że tak było. Odtwarzamy je wtedy, gdy obiektywnie są najlepsze dla tego samego efektu.
- Każdy projekt mechaniki oparty na researchu Remake'a przechodzi przez agenta `design-reviewer`, zanim trafi do ADR-a lub implementacji (workflow.md §4).

## Fundamenty (czytaj zawsze)
- **KaM Remake** ([reyandme/kam_remake](https://github.com/reyandme/kam_remake), Delphi/Pascal) to **referencja**
  zachowania gry, liczb, formuł, układu UI i formatów zasobów. **Nie** przenosimy jego struktury kodu ani rozwiązań
  wewnętrznych (algorytmów, kolejności aktualizacji, struktur danych), chyba że `design-reviewer` uzna je za najlepsze.
  Wierność oceniamy po rozgrywce i UI, nie po podobieństwie kodu.
- Zasoby gry (grafika, dźwięki, definicje) eksportujemy z KaM Remake. Formę i miejsce przechowywania ustala
  [ADR-0003](docs/decisions/0003-asset-pipeline.md).
- Gra jest samowystarczalna: wszystkie biblioteki są budowane z projektem i dołączane do gry, a użytkownik niczego nie instaluje osobno.
- **Plan pracy: [docs/roadmap.md](docs/roadmap.md).** Sesja zaczyna od sekcji „Następna sesja” i aktualizuje ją na koniec.
- Workflow, role, decyzyjność, raportowanie: [docs/workflow.md](docs/workflow.md). Obowiązuje każdą sesję i każdego agenta.
- Architektura i granice modułów: [docs/architecture/overview.md](docs/architecture/overview.md).
- Decyzje: [docs/decisions/](docs/decisions/) (ADR). Status `Proposed` jeszcze nie wiąże.
- Wiedza o KaM Remake: [docs/research/kam-remake/](docs/research/kam-remake/). Najpierw sprawdzamy tutaj, dopiero potem (przez agenta) w kodzie.

## Rola głównej sesji
Główna sesja to **orkiestrator-architekt**: projektuje, deleguje, weryfikuje, raportuje.
Długie czytanie, śledztwa i implementację deleguje do agentów z `.claude/agents/`, równolegle i w tle.
Raport do użytkownika: po polsku, krótko, tylko istotne rzeczy (szablon w workflow.md §3).
**Każda sesja zaczyna się krótkim raportem startowym i czeka na zielone światło użytkownika**; bez raportów pośrednich,
raport końcowy po całym wycinku (rytm sesji: workflow.md §3).

## Twarde reguły kodu
- C++20, CMake ≥ 3.28, Ninja, toolchain MinGW-w64 (GCC) dołączony do CLion. Ostrzeżenia jako błędy.
  Formatowanie: `.clang-format`.
- Namespace `kr::<module>`. Nagłówki publiczne: `src/<module>/include/kr/<module>/*.hpp`, implementacja: `src/<module>/src/`.
- Nazewnictwo: typy `PascalCase`, funkcje i zmienne `camelCase`, pola prywatne `m_camelCase`, stałe `kPascalCase`,
  pliki `snake_case.hpp/.cpp`.
- Moduł linkuje tylko dozwolone zależności (`kr_add_module(... DEPS ...)`), zgodnie z grafem w overview.md.
- **Symulacja jest deterministyczna**:
  - brak `float`/`double` w stanie symulacji (fixed-point/int)
  - własny RNG
  - brak czasu ściennego
  - wynik nie może zależeć od kolejności iteracji kontenerów haszujących ani od adresów w pamięci
- Symulacja nie zna renderera, UI, audio ani platformy. Komunikacja w górę idzie przez zdarzenia i odczyt stanu, w dół przez komendy.
- Dane gry (statystyki jednostek, budynków, towarów) są w plikach danych, nie w hardkodowanych enumach z tabelami w kodzie.
- Bez globalnych singletonów; zależności przekazywane jawnie.

## Komendy
CLion wykrywa presety automatycznie. Z terminala (z narzędziami CLion w `PATH`):
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

## Git
Conventional Commits po angielsku, zakres = moduł (`feat(sim): ...`). Szczegóły w workflow.md §6.
