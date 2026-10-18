# Architektura: przegląd

> Status: **szkic (faza 0).** Granice modułów obowiązują od teraz. Szczegóły modułów doprecyzowujemy ADR-ami.

## Cele architektoniczne
1. **Wierność obserwowalna:** rozgrywka i UI mają być tą samą grą w odczuciu (zasady, liczby, czasy, wygląd), a wnętrze zaprojektowane od zera, nowocześnie. Odstępstwa widoczne dla gracza: [deviations.md](../design/deviations.md).
2. **Deterministyczna symulacja** (lockstep multiplayer, replaye, testy regresji przez hash stanu).
3. **Modułowość:** jasne warstwy, zależności tylko w dół, wymuszane przez CMake.
4. **Data-driven:** definicje jednostek, budynków, towarów i receptur w danych, nie w kodzie.
5. **Testowalność:** symulacja działa bez okna i GPU (headless), więc da się ją testować i „przewijać".

## Warstwy i moduły

```
                 ┌──────────────────────────────┐
                 │ app        (main, bootstrap) │
                 └──────────────┬───────────────┘
                 ┌──────────────▼───────────────┐
                 │ game  (stany: menu, sesja,   │
                 │   wejście → komendy, kamera) │
                 └─┬──────┬──────┬──────┬───────┘
          ┌────────▼┐ ┌───▼───┐ ┌▼─────┐ ┌▼──────┐
          │ ui      │ │render │ │audio │ │ net   │   prezentacja / I/O
          └───┬─────┘ └──┬────┘ └──┬───┘ └──┬────┘
              │          │         │        │
          ┌───▼──────────▼─────────▼────────▼──┐
          │ sim  (deterministyczna symulacja)  │
          └────────────────┬───────────────────┘
          ┌────────────────▼───────────────────┐   ┌──────────┐
          │ data (definicje gry, ładowanie map)│   │ platform │
          └────────────────┬───────────────────┘   └────┬─────┘
          ┌────────────────▼───────────────────────────▼─────┐
          │ core  (typy, fixed-point, RNG, log, assert, IO)  │
          └──────────────────────────────────────────────────┘
```

| Moduł | Odpowiedzialność | Dozwolone DEPS |
|---|---|---|
| `core` | Typy bazowe, fixed-point, RNG, kontenery, logowanie, asercje, strumienie binarne, hash stanu | — |
| `platform` | Okno, kontekst GL, wejście, czas, system plików, wątki (GLFW) | core |
| `data` | Parsowanie formatów KaM (rx/rxx, palety, .map/.dat, definicje, teksty) do neutralnych struktur; definicje gry | core |
| `sim` | Stan świata i tick: teren, gracze, jednostki, budynki, ekonomia, pathfinding, walka, AI, skrypty misji | core, data |
| `render` | OpenGL: atlasy, batching sprite'ów, teren, kolejność rysowania, interpolacja | core, platform, data, sim (tylko odczyt) |
| `audio` | Dźwięki i muzyka, przestrzenne efekty z widoku kamery | core, platform, data, sim (tylko odczyt) |
| `ui` | Widgety w stylu KaM, layouty ekranów, HUD | core, platform, data, render |
| `net` | Lobby, transport, lockstep (wymiana komend, sumy kontrolne) | core, sim |
| `game` | Maszyna stanów aplikacji, sesja gry, mapowanie wejścia na komendy, edytor map | wszystkie powyżej |
| `app` | `main()`, konfiguracja, złożenie zależności | game |
| `tools/*` | Inspektor zasobów, konwertery, headless runner | core, data, sim (wg potrzeb) |

Moduły dodajemy do builda dopiero, gdy dostają prawdziwy kod. Krawędź spoza tabeli wymaga ADR-a.

## Kluczowe zasady przepływu
- **Komendy w dół:** gracz/AI/sieć/replay → `sim::Command` → kolejka na konkretny tick. Jedyna droga zmiany stanu symulacji.
- **Stan w górę:** render/audio/ui czytają stan przez interfejsy tylko do odczytu (widoki), a symulacja publikuje
  zdarzenia (np. „budynek ukończony"), z których korzystają audio i UI. Symulacja nie wie, kto słucha.
- **Stały tick 10 Hz**, render w zmiennym tempie z interpolacją między tickami.
- **Encje:** stabilne UID (komendy, zapisy, skrypty) + uchwyty generacyjne do pul per typ (bez wskaźników i ref-countingu).
- Szczegóły rdzenia symulacji: [ADR-0002](../decisions/0002-simulation-core.md).

## Antywzorce z KaM Remake, których unikamy
Źródło: [research/kam-remake/architecture.md](../research/kam-remake/architecture.md).
- Globalne singletony (~35, np. `gHands` z 2244 odwołaniami): u nas jawne zależności.
- Symulacja wołająca render, dźwięk, kursor i GUI: u nas zdarzenia i widoki tylko do odczytu.
- Zawartość gry w enumach i ~10 równoległych tabelach na typ: u nas definicje w danych.
- Pętla gry spięta z idle loopem GUI i sesja „od wszystkiego” (`TKMGame`): u nas osobne `game::Session` i `sim::World`.
- Zapisy bez wersjonowania: u nas wersjonowany schemat.

## Otwarte kwestie (do kolejnych ADR-ów)
- Format definicji gry: własne pliki tekstowe (JSON/TOML) generowane z oryginalnych `.dat` vs. czytanie oryginałów wprost.
- Skrypty misji: zgodność z PascalScript z KaM Remake vs. własny język (Lua).
- Zakres sieci w MVP.
