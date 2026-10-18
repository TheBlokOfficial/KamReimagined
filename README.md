# KaM Reimagined

Prywatny remake gry **Knights and Merchants** (Joymania, 2000): wszystkie mechaniki i interfejs odwzorowane
praktycznie 1:1, ale na nowej, modułowej architekturze w **C++20 + OpenGL**.

Punktem odniesienia dla zachowania gry i formatów zasobów jest społecznościowy
[KaM Remake](https://github.com/reyandme/kam_remake). Traktujemy go jako luźną referencję, nie jako kod do przeniesienia.

> Status: **faza 0, fundamenty.** Przyjęte ADR-0001–0003. `core` ma deterministyczne prymitywy (fixed-point, RNG,
> hash stanu, strumienie binarne) z testami Catch2. Następne kroki: ADR terenu (0004) i importer zasobów.

## Wymagania
- Windows 10/11 i JetBrains CLion (zawiera MinGW-w64, CMake i Ninja)
- Zasoby gry wyeksportowane z KaM Remake ([ADR-0003](docs/decisions/0003-asset-pipeline.md))

Biblioteki pobierają się i budują same przy pierwszej konfiguracji. Gotowa gra to plik exe + dane, bez osobnych instalacji.

## Budowanie
W CLion: otwórz katalog projektu i wybierz preset `debug`. Z terminala:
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
| `tools/` | Narzędzia pomocnicze (inspektor zasobów, konwertery) |
| `cmake/` | Funkcje CMake (`kr_add_module`) |
| `docs/architecture/` | Architektura i granice modułów |
| `docs/decisions/` | Rejestr decyzji (ADR) |
| `docs/research/` | Wiedza o oryginalnej grze i KaM Remake |
| `docs/workflow.md` | Zasady współpracy człowiek ↔ architekt ↔ agenci |
| `.claude/agents/` | Definicje subagentów Claude Code |

## Dokumentacja
- [Architektura](docs/architecture/overview.md)
- [Workflow](docs/workflow.md)
- [Decyzje](docs/decisions/)
- [Rozpoznanie KaM Remake](docs/research/kam-remake/)
