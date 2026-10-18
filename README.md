# KaM Reimagined

Prywatny remake gry **Knights and Merchants** (Joymania, 2000) na nowej, modułowej architekturze w **C++20 + OpenGL 4.6**.
Cel to ta sama gra w odczuciu. Mechaniki i technologia mogą się różnić od oryginału, a każda różnica widoczna dla gracza
jest spisana w [rejestrze odstępstw](docs/design/deviations.md).

Referencją zachowania gry i formatów zasobów jest [KaM Remake](https://github.com/reyandme/kam_remake). Jego kod
nie jest przenoszony.

**Status i plan:** [docs/roadmap.md](docs/roadmap.md).

## Wymagania
- Windows 10/11 i JetBrains CLion (zawiera MinGW-w64, CMake i Ninja)
- Zasoby gry wyeksportowane z KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Biblioteki pobierają się i budują przy pierwszej konfiguracji. Gotowa gra to plik exe z danymi, bez osobnych instalacji.

## Budowanie
W CLion: otwórz katalog projektu i wybierz preset `debug`. Z terminala, z narzędziami CLion w `PATH`
(ścieżki: [CLAUDE.md](CLAUDE.md#budowanie)):
```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

## Struktura
| Ścieżka | Zawartość |
|---|---|
| `src/<module>/` | Moduły silnika i gry (`include/kr/<module>/` publiczne API, `src/` implementacja) |
| `tests/` | Testy jednostkowe i testy determinizmu |
| `tools/` | Narzędzia pomocnicze |
| `cmake/` | Funkcje CMake (`kr_add_module`) i zależności |
| `docs/architecture/` | Architektura i granice modułów |
| `docs/decisions/` | Rejestr decyzji (ADR) |
| `docs/design/` | Notatki projektowe, rejestr odstępstw, przeglądy projektów |
| `docs/research/` | Wiedza o oryginalnej grze, KaM Remake i bibliotekach |
| `docs/workflow.md` | Zasady pracy: użytkownik, architekt, agenci |
| `.claude/agents/` | Definicje subagentów Claude Code |

## Dokumentacja
- [Roadmapa](docs/roadmap.md)
- [Architektura](docs/architecture/overview.md)
- [Workflow](docs/workflow.md)
- [Decyzje](docs/decisions/)
- [Odstępstwa od oryginału](docs/design/deviations.md)
- [Rozpoznanie KaM Remake](docs/research/kam-remake/)
