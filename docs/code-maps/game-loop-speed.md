# Mapa kodu: pętla gry, skróty klawiszowe, start (pod prędkość F5-F8 i `--scenario`)

Stan: `main` @ 9ec5af7. Tymczasowa. Wszystkie ścieżki względem `src/`.

## 1. Pętla gry i czas

| Co | Gdzie |
|---|---|
| Wejście procesu: `parseCommandLine` -> `dataDir` obok exe -> `runApplication` | `app/src/main.cpp:22-33` |
| Pętla klatek `Application::run()` | `game/src/application.cpp:628-671` |
| Czas ścienny: `platform::Clock::nowNs()` (steady_clock, ns od startu zegara) | `platform/include/kr/platform/clock.hpp:15`; użycie `application.cpp:629,635-637` |
| `elapsedNs = nowNs - previousNs` (surowy, bez klampu) przekazany do sesji | `application.cpp:636,649` |
| `GameSession::advance(elapsedNs, commandSource)` -> `m_loop.advance` -> N x `simulateTick` | `game/src/game_session.cpp:20-29` |
| `simulateTick`: `commandForTick()` -> `World::enqueue` -> `World::tick()` -> zdarzenia/dirty terenu do renderera | `game_session.cpp:31-41` |
| `FixedStepLoop` (akumulator int64 ns, bez floatów w tickach) | `game/include/kr/game/fixed_step_loop.hpp:21-43`, `game/src/fixed_step_loop.cpp:22-37` |
| Długość ticka: `kDefaultTickNs = 100'000'000` (10 Hz); cap `kDefaultMaxTicksPerFrame = 5` | `fixed_step_loop.hpp:23-24` |
| `m_loop` tworzony domyślnym konstruktorem (brak parametru w opcjach) | `game_session.hpp:77` (member bez inicjalizatora) |
| Nadmiar ponad cap jest **gubiony** (akumulator trzyma tylko resztę < tickNs) | `fixed_step_loop.cpp:27-32` |
| Interpolacja: `alpha` = reszta akumulatora / tickNs, `m_alpha`; używana tylko z `--smooth-units` (`unitAlpha`), teren statyczny między tickami | `game_session.cpp:22,77-90`; `game_session.hpp:76-80`; flaga `application.hpp:47` |
| Render czyta stan symulacji bezpośrednio: `World::units()` (poprzednia/aktualna poz. dla interpolacji), `tickCount()` jako numer klatki animacji | `game_session.cpp:62,87-91`; `sim/include/kr/sim/world.hpp:97,276` |
| Pauza | **brak** (grep `pause`/`paused` w `src/game`: zero trafień poza komentarzem `group_panel.hpp:48` "Counted in sim ticks, so a pause holds it"). Escape = zamknięcie okna (`application.cpp:640-642`). |
| Tytuł okna: FPS + numer ticka + status; odświeżany co 1 s lub przy zmianie statusu | `application.cpp:111-141` (`TitleStats`), wywołanie `664-665` |
| Limit klatek `--frames N` (CI/smoke) | `application.cpp:666-668`; opcja `application.hpp:26` |

Wnioski dla prędkości:
- Najprostszy punkt: mnożnik w `Application::run()` przy `elapsedNs` (`application.cpp:649`) albo parametr w `FixedStepLoop`/`GameSession` (tickNs lub mnożnik). `m_input.update` dostaje realne `elapsedNs` (`646`) - kamera/panning nie powinny się przyspieszać, więc mnożyć tylko wejście do `m_session.advance`.
- Przy x10 = 100 ticków/s; cap 5/klatkę (`fixed_step_loop.hpp:24`) ogranicza do 5 ticków/klatkę, więc przy 60 FPS max 300 ticków/s - ok; poniżej ~20 FPS x10 zacznie gubić backlog i cichnie "zwalnia". Cap trzeba podnieść/skalować z mnożnikiem, jeśli x10 ma być wierne przy ciężkiej symulacji (decyzja dla projektu; Internal).
- `alpha` przy wielu tickach/klatkę jest bez znaczenia wizualnego (tylko `--smooth-units`).
- Testy `FixedStepLoop`: sprawdzić `tests/game/` (nie czytane tu).
- Na klatkę zdarzenia ze wszystkich ticków zbiera `m_frameEvents` (`game_session.cpp:24,37`), więc multi-tick jest już obsłużony dla `GameInput::onEvents` (`application.cpp:652`).

## 2. Wejście

| Co | Gdzie |
|---|---|
| Enum klawiszy `platform::Key` - **F1..F12 już istnieją** | `platform/include/kr/platform/input.hpp:56-67` |
| Mapowanie GLFW -> Key (F1..F12 zakres) | `platform/src/window.cpp:50-52`; callback `window.cpp:226-234` (REPEAT ignorowane, więc `wasPressed` = jedna krawędź) |
| API: `Input::isDown/wasPressed/wasReleased(Key)`, `modifiersAtPress(Key)` | `input.hpp:119-131` |
| Brak centralnej tabeli skrótów - klawisze czytane punktowo w miejscu użycia | `application.cpp:640` (Escape); `game/src/camera.cpp:91-94,143-144,217` (PgUp/PgDn, strzałki, Backspace); `game/src/terrain_editor.cpp:10-19` (H/K/E/Q, tylko z `--terrain-editor`); skróty armii przez `ui::ArmyAction` w panelu (`game_input.cpp:101-127`) |
| **F5-F8 nieużywane** w kodzie gry (grep `Key::F` w `src/game`: zero) | - |
| Kolejność w klatce: `pollEvents` -> `updateLayout` -> Escape -> `GameInput::update` (UI, świat, kamera) -> `advance` | `application.cpp:632-649`; `game_input.cpp:31-52` |

Jak dodać hotkey: najprościej w `Application::run()` obok Escape (`application.cpp:640`) - `input.wasPressed(platform::Key::F5)` itd. -> ustawia stan prędkości w `Application` (lub `GameSession`). Nie wymaga zmian w platform. Żadna warstwa nie blokuje F-klawiszy (focus-loss: `input.focusLost()` anuluje wciśnięcia tylko w logice myszy).

Wskaźnik tekstowy / overlay:
- Najtańszy istniejący: tytuł okna, `TitleStats` (`application.cpp:111-141`, status z `editStatus` `144-160`). Dopisać "x3" do statusu/tytułu = kilka linii, bez GL.
- Prawdziwy overlay w UI: `ui::UiTree::addLabel(Box, text, FontId, parent)` (`ui/include/kr/ui/widgets.hpp:160`), `Control::text/font/align/textColor` (`widgets.hpp:109-113`). Drzewo należy do `PanelUi` (`m_tree`, `game/src/panel_ui.cpp:10-24`, `game/include/kr/game/panel_ui.hpp:42-78`), rysowane w `GameUi::draw` (`game/src/game_ui.cpp:151-164`) przez `UiDrawList` na pełnym framebufferze po świecie; `UiTree` rysuje też pasek podpowiedzi (`kHintX = 259`, `widgets.hpp:144`; `hintText()` `187`). Fonty: `UiFont` enum `game_ui.hpp:33`, `GameUi::font()/fontFirstPage()` `69-75`.
- Ograniczenie: `GameUi` jest `std::optional` - pusty, gdy brak plików UI (`application.cpp:744,948-951`); panel UI jest wtedy nieobecny, więc overlay przez drzewo znika, tytuł okna działa zawsze. Brak niezależnego "debug text" renderera poza drzewem UI.
- Tekst o prędkości w oryginale/Remake'u: nie sprawdzano (poza zakresem; do researchu Remake'a).

## 3. Start

Argumenty (`--frames`, `--seed`, `--map-seed`, `--map-size`, `--map`, `--kam-dir`, `--smooth-units`, `--terrain-editor`, `--lang`, `--hand`):
- Struktura: `ApplicationOptions` `game/include/kr/game/application.hpp:24-61`; usage `71-74`; `parseCommandLine` deklaracja `90`, definicja `game/src/application.cpp:803-912` (ręczny łańcuch `if (arg == "...")`, `hasValue`, błędy w `result.error`, nieznany argument = błąd `901`; wzajemne wykluczanie `904-909`).
- `--map` -> `resolveMapPath` (plik lub katalog mapy) `application.cpp:751-801`, zapis `options.mapPath` `852-864`.
- `--scenario` jeszcze nie istnieje; nowy argument = nowe pole w `ApplicationOptions`, gałąź w `parseCommandLine`, wpis w `kCommandLineUsage`, testy `tests/game/command_line_test.cpp` (35 trafień `--map|--frames`, wzorzec do skopiowania). Brak jakiegokolwiek formatu "scenario file" w kodzie; w testach "scenariusz" = `.map`+`.dat` z edytora Remake'a (`docs/sessions/2026-10-31-scenario-tests.md:13`), `tests/data/scenarios/` jeszcze puste, `tests/game/scenario_support.hpp` jeszcze nie istnieje. `--map` już uruchamia taki plik na żywo.

Kolejność kroków `runApplication` (`application.cpp:914-967`):

| # | Krok | GL/okno? |
|---|---|---|
| 1 | `loadStartupAssets` (terrain_kinds/transitions JSON, tiles.json, Tileset.rxx, drzewa/domy/jednostki rxx, mapelem.dat, houses.dat, unit.dat, opcjonalne JSON-y, paleta) `402-471` | nie (pliki) |
| 2 | `loadStartingMap` -> generowany teren albo `loadMapWithMission` -> `loadMapFile(mapPath, transitions, &rules, note)` `521-557`, `503-517` | nie |
| 3 | `loadUiAssets` (GUI.rxx, fonty, teksty) `926` | nie (pliki) |
| 4 | `platform::Window::create` `927-932` | tworzy okno i kontekst GL |
| 5 | `TerrainRenderer::create` `933-942`; `createWorldSpriteLayer` `943,476-493`; `GameUi::create` `948-951` | GL |
| 6 | `matchSeed` (`--seed` lub losowy; wypisany) `952-955` | nie |
| 7 | `buildWorld(OriginalMap&, const StartupAssets&, std::uint64_t matchSeed)` -> `sim::World` `956`, def. `570-586` | nie |
| 8 | `chooseLocalHand` `957`, `592-611`; `assets.reset()` `959` | nie |
| 9 | `GameSession(terrainRenderer, sprites, options, world, look, unitDat)` `960-961` (konstruktor `game_session.cpp:11-18`, `setTerrain`) | GL (renderer w środku) |
| 10 | `Application(...)`, `run()` `964-966` | GL |

`buildWorld` (jedyne miejsce wywołania `application.cpp:956`; brak innych): składa `sim::PassabilityRules` z `terrainKinds`+`mapElements`, tworzy `sim::World(terrain, seed, houseTypes, unitDefinitions, passability)` (`575-577`), potem `populateWorld(world, map)` (`original_map.cpp:201`, deklaracja `original_map.hpp:183`) - domy, jednostki/grupy w kolejności misji, rozkazy SEND_GROUP przed pierwszym tickiem. `buildWorld` jest w anonimowej przestrzeni nazw `application.cpp` - nie jest dostępne z testów (to temat osobnego slice'u o składaniu świata).

Krok 1-3, 6-8 nie potrzebują GL; 4-5, 9-10 tak. Dla `--scenario` na żywo wystarczy ta sama ścieżka co `--map` (kroki 1-10) plus ewentualne dodatkowe wejście (np. komendy/limity) - decyzja o formacie pliku scenariusza należy do projektu.

## Uwagi
- Wszystkie numery linii z odczytu `main` @ 9ec5af7; plik `application.cpp` ma ~970 linii i rośnie - nowe opcje/parsing warto wydzielić.
- `--frames` i `m_options.maxFrames` zliczają klatki renderowane, nie ticki (`application.cpp:663-668`); przy x10 testy dymne zrobią więcej ticków na klatkę.
- Czy `FixedStepLoop` ma testy parametryczne (tickNs/cap): niezweryfikowane.
