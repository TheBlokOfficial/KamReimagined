# KaM Reimagined

Prywatny remake gry **Knights and Merchants** (Joymania, 2000): wszystkie mechaniki i interfejs odwzorowane
praktycznie 1:1, ale na nowej, modułowej architekturze w **C++20 + OpenGL**.

Punktem odniesienia dla zachowania gry i formatów zasobów jest społecznościowy
[KaM Remake](https://github.com/reyandme/kam_remake). Traktujemy go jako luźną referencję, nie jako kod do przeniesienia.

> Status: **faza 0, fundamenty.** Jest szkielet repo, trwa rozpoznanie KaM Remake, stos technologiczny czeka na akceptację
> ([ADR-0001](docs/decisions/0001-tech-stack.md)).

## Wymagania
- Windows 10/11, Visual Studio 2022+ (lub Build Tools) z obciążeniem „Desktop development with C++"
- CMake ≥ 3.28, Ninja (oba są w Visual Studio)
- Lokalna instalacja KaM Remake jako źródło zasobów gry (zasobów nie ma w repo)

## Budowanie
Z „Developer PowerShell for VS":
```
cmake --preset win-debug
cmake --build --preset win-debug
ctest --preset win-debug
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
