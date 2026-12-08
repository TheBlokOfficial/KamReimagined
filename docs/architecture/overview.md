# Architektura: przegląd

> Status: **obowiązuje** (faza 3, gospodarka), opis układu modułów na dzień 2026-12-06 (zgodny z `kr_add_module` w `src/*/CMakeLists.txt`). Granice modułów obowiązują od teraz. Szczegóły modułów doprecyzowujemy ADR-ami.
> Wnętrze symulacji (kolejność ticka, właściciel stanu, wzorzec systemu): [sim.md](sim.md). Miejsce brakujących części gry (propozycja): [game-map.md](game-map.md).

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
                 ┌──────────────▼─────────────────────────────────┐
                 │ game  (stany: menu, sesja,                     │
                 │   wejście → komendy, kamera)                   │
                 └─┬──────┬──────┬──────┬───────────┬───────────┬─┘
          ┌────────▼┐ ┌───▼───┐ ┌▼─────┐ ┌▼──────┐  │           │
          │ ui      │ │render │ │audio │ │ net   │  │           │   prezentacja / I/O
          └───┬─────┘ └──┬────┘ └──┬───┘ └──┬────┘  │           │
              │          │         │        │   ┌───▼─────┐ ┌───▼──┐
              │          │         │        │   │ content │ │ ai   │   misje, scenariusze; gracze komputerowi
              │          │         │        │   └───┬─────┘ └───┬──┘
          ┌───▼──────────▼─────────▼────────▼───────▼───────────▼──┐
          │ sim  (deterministyczna symulacja)                      │
          └────────────────┬───────────────────────────────────────┘
          ┌────────────────▼───────────────────┐   ┌──────────┐
          │ data (definicje gry, ładowanie map)│   │ platform │
          └────────────────┬───────────────────┘   └────┬─────┘
          ┌────────────────▼───────────────────────────▼─────┐
          │ core  (typy, fixed-point, RNG, log, assert, IO)  │
          └──────────────────────────────────────────────────┘
```

Moduł `menu` leży na diagramie między `game` a `ui` i `content`: `game` zależy od niego, on od `ui`, `render` i `content`. `content` zależy też od `ai` (adapter kontrolerów), a `game` bezpośrednio od `audio`, `render` i `sim`. Moduł `net` jest tylko planowany; w `src/` nie ma go ani `tools/*`.

| Moduł | Odpowiedzialność | Dozwolone DEPS |
|---|---|---|
| `core` | Typy bazowe, fixed-point, RNG, kontenery, logowanie, asercje, strumienie binarne, hash stanu | — |
| `platform` | Okno, kontekst GL, wejście, czas, system plików, wątki (GLFW), log awarii ze stosem (installCrashHandler) | core |
| `data` | Parsowanie formatów KaM (rx/rxx, palety, .map/.dat, definicje, teksty) do neutralnych struktur; definicje gry | core |
| `sim` | Stan świata i tick: teren, gracze, jednostki, budynki, ekonomia, pathfinding, walka, skrypty misji; bez AI (moduł `ai` czyta stan tylko przez `PlayerView`) | core, data |
| `render` | OpenGL: atlasy, batching sprite'ów, teren, kolejność rysowania, interpolacja | core, platform, data, sim (tylko odczyt) |
| `audio` | Dźwięki i muzyka (miniaudio), neutralne bufory PCM i własne słownictwo `Cue`/`Music`; nie zna `sim` ani `data`, [ADR-0028](../decisions/0028-sound.md) | core |
| `ui` | Widgety w stylu KaM, layouty ekranów, HUD | core, platform, data, render |
| `net` | Lobby, transport, lockstep (wymiana komend, sumy kontrolne) | core, sim |
| `content` | Import misji i mapy oryginału, scenariusze testowe (parsowanie, nazwy, rozkazy, oczekiwania), [ADR-0022](../decisions/0022-content-module.md); adapter kontrolerów `ai` do pętli komend i ich zapis (`controller_set`) | core, data, sim, ai |
| `ai` | Gracze komputerowi: kontrolery czytające tylko `sim::PlayerView` swojej ręki i wydające zwykłe komendy gracza przez przypięty do ręki sink; nie włącza `kr/sim/world.hpp` (test `ai.boundary.no_world_include`), [ADR-0030](../decisions/0030-enemy-ai.md) | core, data, sim |
| `menu` | Strony menu głównego (główna, jeden gracz, lista map, wczytanie, opcje, błąd); zwraca własne żądania, niczego nie czyta ze stanu symulacji, [ADR-0024](../decisions/0024-main-menu.md) | core, platform, data, render, ui, content |
| `game` | Maszyna stanów aplikacji (`Shell`, ekrany menu i meczu), sesja gry, mapowanie wejścia na komendy, edytor map | core, platform, data, sim, content, render, ui, menu, audio, ai (bez `net`, którego jeszcze nie ma) |
| `app` | `main()`, konfiguracja (ścieżki z `platform::installDir`), złożenie zależności | game, platform |
| `tools/*` | Inspektor zasobów, konwertery, headless runner | core, data, sim (wg potrzeb) |

Moduły dodajemy do builda dopiero, gdy dostają prawdziwy kod. Krawędź spoza tabeli wymaga ADR-a.

**Wersja gry.** Jedno źródło: linia `VERSION` w `project()` w głównym `CMakeLists.txt` (SemVer 0.x; podbijamy tam). `cmake/KrBuildInfo.cmake` generuje z niej i z gita (krótki hash, `-dirty`, `unknown` bez gita) nagłówek w katalogu builda; `kr::core::versionLabel()` (`v0.1.0 (abc1234)`) czytają menu główne i `crash.log`. Hash odświeża się przy configure (zmiana HEAD uruchamia go sama), nie przy każdej edycji. Wersje zapisów to osobna sprawa.

## Kluczowe zasady przepływu
- **Komendy w dół:** gracz/AI/sieć/replay → `sim::Command` → kolejka na konkretny tick. Jedyna droga zmiany stanu symulacji.
- **Stan w górę:** render/audio/ui czytają stan przez interfejsy tylko do odczytu (widoki), a symulacja publikuje
  zdarzenia (np. „budynek ukończony"), z których korzystają audio i UI. Symulacja nie wie, kto słucha. Zdarzenia na dźwięk tłumaczy `game` (`SoundDirector`), bo zna kamerę i lokalną rękę; `audio` zależy tylko od `core`.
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

## Ustalenia przekrojowe
Decyzje orkiestratora (D1) bez własnego ADR-u; decyzje techniczne mają ADR-y w [decisions](../decisions/).
- **Format map i misji.** Gra czyta w runtime formaty Remake'a `.map` i `.dat` misji, kopiowane przy konfiguracji
  CMake do `Maps/` i `Campaigns/` gry, jako skrót prototypu; sprite'y, definicje, teksty, czcionki i dźwięk czyta z paczek
  ([ADR-0035](../decisions/0035-runtime-packs-and-provenance-manifest.md), [runtime-packs.md](../design/runtime-packs.md)),
  nie z instalacji Remake'a. Docelowo: własny
  wersjonowany format mapy i misji (ta sama serializacja co zapisy gry), a `.map` + `.dat` stają się wejściem importera;
  tłumaczenie z `game/original_map*` i `game/mission_terrain*` przechodzi do importera bez zmiany reguł. ADR formatu mapy
  powstaje razem z encjami w `sim`.
- **Dane reguł.** Reguły gry są w plikach: `assets_src/objects/map_objects.json` (KillByRoad, etapy pól),
  `assets_src/terrain/overlays.json` (kafle dróg i kopania), flaga `factorable` w `terrain_kinds.json`. Obecny, ale
  błędny plik danych reguł (`units.json`, `movement.json`, `combat.json`, `overlays.json`, `map_objects.json`, `houses.json`, `work_plans.json`,
  `wares.json`, `player_colors.json`) kończy start gry błędem; brak pliku tylko ostrzega.
- **Sprite'y bez referencji.** Sprite'y jednostek bez referencji w tabelach używanych przez grę, w tym machiny
  oblężnicze (sloty 28–29 `unit.dat`, id 8001..9270), importer nazywa `units/unreferenced/<id>`; gra ich nie używa.
- **Sprite'y współdzielone.** Sprite'y obiektów mapy współdzielone między gatunkami to aliasy w JSON-ie definicji,
  bez duplikowania PNG.
- **Siatka sprite'ów.** Sprite'y są wyrównane do siatki 1/40 kafla (pełny piksel przy zoomie 1); przy zoomie ≠ 1 stopa
  obiektu może odstawać od terenu o 1 px.
- **Jednostki.** Rysujemy je z `Units_a.rxx`; geometria jest identyczna z `Units.rxx`, co pilnuje test. W regułach
  rozstawienia wymiary mapy są w naszej liczbie kafli: W = MapX − 1 wartości Remake'a; dopuszczalne są wszystkie kafle
  0..W−1.
- **Research bez binariów.** `researcher` nie czyta binariów (brak powłoki). Wartości tabel `.dat` weryfikuje kod:
  czytniki `.dat` ze zrzutem i asercjami pokrycia.
- **Pomiary na danych gry.** `Tileset.rxx`: 5449 sprite'ów, tablica tekstur 1066 warstw. 148 map kampanii się
  wczytuje, warstwy przejść ma 5 z nich (sesja 6).

## Otwarte kwestie (do kolejnych ADR-ów)
- Format definicji gry: własne pliki tekstowe (JSON/TOML) generowane z oryginalnych `.dat` vs. czytanie oryginałów wprost.
- Skrypty misji: zgodność z PascalScript z KaM Remake vs. własny język (Lua).
- Zakres sieci w MVP.
