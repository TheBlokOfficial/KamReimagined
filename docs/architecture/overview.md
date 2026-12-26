# Architektura: przegląd

> Status: **obowiązuje** (faza 10, edytor map), opis układu modułów na dzień 2026-12-23 (zgodny z `kr_add_module` w `src/*/CMakeLists.txt`). Granice modułów obowiązują od teraz. Szczegóły modułów doprecyzowujemy ADR-ami.
> Wnętrze symulacji (kolejność ticka, właściciel stanu, wzorzec systemu): [sim.md](sim.md).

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

Moduł `menu` leży na diagramie między `game` a `ui` i `content`: `game` zależy od niego, on od `ui`, `render` i `content`. `content` zależy też od `ai` (adapter kontrolerów), a `game` bezpośrednio od `audio`, `render` i `sim`. Moduł `net` (wiadomości i transport: pętla zwrotna w procesie i prawdziwa sieć przez ENet) leży obok `content`, zależy od `core` i `sim`. Moduł `host` (planista tur, władza lobby i meczu) zależy od `core`, `data`, `sim`, `ai`, `content` i `net`. Moduł `gizmo` (warstwy diagnostyczne nad mapą) leży nad `ui`, `render` i `sim` (z `ui` bierze panel przełączników), a `render` go nie zna, [ADR-0056](../decisions/0056-gizmo-module.md). Moduł `mapdoc` (dokument mapy edytora i świat, który go pokazuje) leży nad `content`; używa go `game`, `server` nie, [ADR-0057](../decisions/0057-mapdoc-module.md). Moduł `mapgen` (generator map) leży nad `mapdoc`; używają go `game` i `tools/mapgen`, [ADR-0061](../decisions/0061-map-generator.md).

| Moduł | Odpowiedzialność | Dozwolone DEPS |
|---|---|---|
| `core` | Typy bazowe, fixed-point, RNG, kontenery, logowanie, asercje, strumienie binarne, hash stanu | — |
| `platform` | Okno, kontekst GL, wejście, czas, system plików, wątki (GLFW), log awarii ze stosem (installCrashHandler) | core |
| `data` | Parsowanie formatów KaM (rx/rxx, palety, .map/.dat, definicje, teksty) do neutralnych struktur; definicje gry | core |
| `sim` | Stan świata i tick: teren, gracze, jednostki, budynki, ekonomia, pathfinding, walka, skrypty misji; bez AI (moduł `ai` czyta stan tylko przez `PlayerView`) | core, data |
| `render` | OpenGL: atlasy, batching sprite'ów, teren, kolejność rysowania, interpolacja | core, platform, data, sim (tylko odczyt) |
| `gizmo` | Warstwy diagnostyczne nad mapą (rejestr warstw, przechodniość): czytają `sim` przez `const` i składają neutralną listę rysowania `render::MapDrawList`, niczego nie zmieniają; panel przełączników warstw, [ADR-0056](../decisions/0056-gizmo-module.md) | core, data, sim, render, ui |
| `audio` | Dźwięki i muzyka (miniaudio), neutralne bufory PCM i własne słownictwo `Cue`/`Music`; nie zna `sim` ani `data`, [ADR-0028](../decisions/0028-sound.md) | core |
| `ui` | Widgety w stylu KaM, layouty ekranów, HUD | core, platform, data, render |
| `net` | Wiadomości sieciowe (zamiary i paczki komend tury, wiadomości lobby: dołączenie, żądania, stan, czat, start meczu, pobieranie mapy), transport z pętlą zwrotną w procesie i transport sieciowy ENet (`EnetTransport`); wersja protokołu w każdej wiadomości, [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) | core, sim |
| `host` | Władza meczu nad komendami: przyjmuje zamiary od peerów, stempluje rękę z miejsca peera, odrzuca edycje terenu, pieczętuje tury bez luk (`TurnScheduler`, klucz `max(tickCount() + D - 1, S + 1)`) i rozsyła paczki; nie posiada świata; władza lobby (`LobbyRoom`: stan, prośby, czat, Start i `MatchStart`, przekazanie peerów do `Host`; zdalny właściciel `setRemoteOwner`; wybór map lobby i żądanie meczu ze startu (`lobbyMatchRequest`) w `lobby_maps.hpp`, wspólne dla gry i serwera; powód nieudanego startu ze statusu migawki, `startFailure`); pobieranie mapy z gry hostującej (`MapSender` w routerze, `MapReceiver` po stronie gościa); zestaw kontrolerów AI (`ControllerSet`, ich tworzenie i zapis): sink kontrolera zasila `TurnScheduler` jak zamiar peera z ręki kontrolera; pauza i prędkość meczu (żądania właściciela, bramka: najwyżej jeden żywy człowiek), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) | core, data, sim, ai, content, net |
| `content` | Import misji i mapy oryginału, scenariusze testowe (parsowanie, nazwy, rozkazy, oczekiwania), [ADR-0022](../decisions/0022-content-module.md); pętla komend (`command_loop`) i kontener zapisu z częściami kontrolerów (`SavedController`); lista kolorów graczy sieciowych (`mp_colors.hpp`); własny format mapy (`MapDocument`, `readKrMap`, `writeKrMap`, `validateMap`, [ADR-0055](../decisions/0055-own-map-format.md)), miejsca kopalń (`mine_sites.hpp`) i podgląd mapy (`map_preview.hpp`) | core, data, sim |
| `mapdoc` | Edytowana mapa jako dokument (`EditorDocument`, pociągnięcia pędzla), pędzle, stawianie domów i jednostek, blokady graczy, zmiana rozmiaru, sprawdzanie mapy, nowa mapa, pliki map, żyły złóż i świat tylko do pokazywania (`DisplayWorld`, nigdy nie tickuje); bez GL i UI, [ADR-0057](../decisions/0057-mapdoc-module.md) | core, data, sim, content |
| `mapgen` | Generator map: czysta funkcja ustawień, reguł i ziaren, tylko liczby całkowite i `Fixed`; budowany element po elemencie: na razie łąka z rzeźbą terenu, gracze z drużynami i startami, a na każdym starcie spichlerz z towarami, droga i załoga, sprawdzona kontrolami mapy z `mapdoc`; wynik jako dokument mapy dla edytora; bez GL, UI i platformy, [ADR-0061](../decisions/0061-map-generator.md) | core, data, sim, content, mapdoc |
| `ai` | Gracze komputerowi: kontrolery czytające tylko `sim::PlayerView` swojej ręki i wydające zwykłe komendy gracza przez przypięty do ręki sink; nie włącza `kr/sim/world.hpp` (test `ai.boundary.no_world_include`), [ADR-0030](../decisions/0030-enemy-ai.md) | core, data, sim |
| `menu` | Strony menu głównego (główna, jeden gracz, lista map, wczytanie, opcje, błąd); zwraca własne żądania, niczego nie czyta ze stanu symulacji, [ADR-0024](../decisions/0024-main-menu.md) | core, platform, data, render, ui, content |
| `game` | Maszyna stanów aplikacji (`Shell`, ekrany menu i meczu), sesja gry, mapowanie wejścia na komendy (jako zamiary do `host` przez pętlę zwrotną `net`), edytor map | core, platform, data, sim, content, render, gizmo, ui, menu, audio, ai, host, net, mapdoc, mapgen |
| `app` | `main()`, konfiguracja (ścieżki z `platform::installDir`), złożenie zależności | game, platform |
| `server` | Host bez grafiki (biblioteka `kr::server` i program `KamReimagined-Server.exe`): tryb soak wczytuje dane i misję, prowadzi mecz z kontrolerami AI przez `Host` i pętlę zwrotną (D = 1, jak gra solo), loguje hasz stanu co N ticków (`info: tick=N event=hash hash=<16 hex>`, bez znacznika czasu) na konsolę i do pliku; domyślny tryb `serve` (`LobbyServer`) trzyma lobby przez ENet, do którego gra dołącza po adresie IP (domyślnie katalog `MapsMP` obok exe), a na Start buduje i prowadzi mecz (`ServerMatch`: migawka startu do gości, własny `Host`, bezgłowa pętla ticków w tempie prędkości meczu i najwolniejszego gościa, linie haszu co 10 ticków, adaptacyjne opóźnienie wejścia, ogłoszenie czekania na gości i wyrzucenie gościa, który wstrzymuje mecz dłużej niż 15 s, linie `event=desync`, `peer_lost`, `peer_stalled`); mecz kończy się, gdy odejdą wszyscy ludzie, i lobby otwiera się ponownie w tym samym procesie, [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md) | core, data, sim, ai, content, net, host |
| `tools/*` | Skrypty (`kr.ps1`, `check.ps1`, `package.ps1`, `env.ps1`, `slot.ps1`), importer `asset_import`, generator `market_ratios`, statystyki map `map_stats`, bezgłowy generator map `mapgen`, spike okna `window_spike`, kontrola granicy `ai`, narzędzia deweloperskie w Pythonie; spis w [tools/README.md](../../tools/README.md) | `asset_import`: data; `map_stats`: data, sim, content; `mapgen`: mapgen; reszta bez modułów gry |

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
- **Gdzie ląduje nowa część gry.** `sim` nie zna renderera, UI, dźwięku ani platformy; stan zmienia się tylko przez
  `sim::Command`, a `sim` raportuje przez `WorldEvent` i odczyty stanu. Co wymaga zegara, `float`, okna lub dialogu
  plików, leży nad `sim`. Co zmienia wynik meczu (cele, rozkazy AI, mgła jako reguła), musi być deterministyczne,
  zapisane i w haszu, więc jest w `sim` albo wchodzi jako komenda.
- **Moduły jeszcze nieistniejące.** W `src/` nie ma `hud` (panele i wejście zostają w `game`) ani `editor` (edytor map jest w `game`). Wydzielenie
  któregokolwiek, jak każdy nowy moduł lub krawędź, wymaga ADR-a.
- **Format map i misji.** Gra ma własny wersjonowany format mapy: `<nazwa>.krmap` (JSON ze wszystkim, co stoi na mapie
  i nią rządzi) i `<nazwa>.krlayers` (warstwy terenu, zlib), `content/kr_map.hpp`,
  [ADR-0055](../decisions/0055-own-map-format.md). Rozgrywa zarówno takie mapy, jak i mapy i misje `.map` + `.dat`
  Remake'a, kopiowane przy konfiguracji CMake do `Maps/`, `MapsMP/` i `Campaigns/` gry; ich tłumaczenie
  (`original_map*`, `mission_terrain*`) leży w `content`. Sprite'y, definicje, teksty, czcionki i dźwięk gra czyta z
  paczek ([ADR-0035](../decisions/0035-runtime-packs-and-provenance-manifest.md),
  [runtime-packs.md](../design/runtime-packs.md)), nie z instalacji Remake'a.
- **Dane reguł.** Reguły gry są w plikach danych, nie w kodzie; pełną listę (pliki i wpisy paczki `defines.krpk`)
  zwraca `rulesInputs` w `src/content/src/save_file.cpp`, a ten sam zestaw wchodzi w odcisk reguł zapisów
  ([saves.md](saves.md)). Obecny, ale błędny plik danych reguł kończy start gry błędem; brak pliku tylko ostrzega.
- **Wymiary mapy w regułach rozstawienia** są w naszej liczbie kafli: W = MapX − 1 wartości Remake'a; dopuszczalne są
  wszystkie kafle 0..W−1. Uwagi o sprite'ach (bez referencji, aliasy, siatka, `Units_a.rxx`):
  [runtime-packs.md](../design/runtime-packs.md) "Sprite notes".
