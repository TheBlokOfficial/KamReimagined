# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.4.0.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu, cele misji, zapis i wczytanie, dźwięk | ✓ | |
| 5: Przeciwnik | AI i zdarzenia misji (wstrzymane, wracają z kampaniami), mgła wojny | ✓ | |
| 6: Fundament | Paczka ZIP, audyt ryzyk, importer zasobów | ✓ | 0.2 |
| 7: Pętla meczu | Lobby, zwycięstwo, wyniki, rewanż | ✓ | 0.3 |
| 8: Multiplayer | Lockstep przez ENet, serwer dedykowany | ✓ | 0.4 |
| 9: Rdzeń | Porządki w `Shell`, `Application` i `World` przed edytorem ([projekt](design/core-split.md)) | w toku | |
| 10: Edytor | Edytor map z paneli gry, format mapy z warstwami terenu i moduł nakładek ([projekt](design/editor-generator.md)) | | 0.5 |
| 11: Generator | Generator map od układu graczy w dół ([projekt](design/editor-generator.md#generator)) | | 0.6 |
| 12: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | Kompletna potyczka ([ADR-0054](decisions/0054-scope-of-1-0.md)) | | 1.0 |
| Dalej: kampanie | Kampanie TSK i TPR, rozbudowa edytora; wstrzymane etapy: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | |
| Dalej: reszta | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 9: etapy

| Etap | ADR | Plasterki (zrobione/wszystkie) | Status |
|---|---|:---:|:---:|
| Przygotowanie | [0051](decisions/0051-screen-contract-and-match-launcher.md), [0052](decisions/0052-terrain-state.md) | 3/3 | ✓ |
| Ekrany i uruchamianie meczu | [0051](decisions/0051-screen-contract-and-match-launcher.md) | 0/5 | |
| Teren | [0052](decisions/0052-terrain-state.md) | 0/4 | |
| Zależności nagłówków | | 0/1 | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 3 | Ekrany i uruchamianie meczu | [`screen-core`](recon/phase9-recon/screen-core.md) (game): `Screen`, `ScreenStack`, `MenuScreen` i `MatchScreen` jako ekrany, testy z fałszywym ekranem; `Shell` woła `top().frame()` | 1867/740 | | | |
| 4 | Ekrany i uruchamianie meczu | [`run-paths`](recon/phase9-recon/run-paths.md) (game): `RunPaths`, struktury opcji dla `GameSession` i `MatchScreen` | 823/202 | | | |
| 5 | Ekrany i uruchamianie meczu | [`screen-flow`](recon/phase9-recon/screen-flow.md) (game): rodzaje `Transition`, `ScreenFlow` zastępuje dwa switche i flagi `MatchOrigin`; po 3 | 1600/853 | | | |
| 6 | Ekrany i uruchamianie meczu | [`match-launcher`](recon/phase9-recon/match-launcher.md) (game): `MatchSource`, `Launched`, `MatchLauncher`, `MatchSaver`; po 4 i 5 | 1129/1459 | | | |
| 7 | Ekrany i uruchamianie meczu | [`editor-entry`](recon/phase9-recon/editor-entry.md) (game/menu): przycisk w menu, strona edytora i `EditorScreen` jako zaślepki, `OpenEditor`, `PlayMap`, powrót do edytora; po 6 | 717/732 | | | |
| 10 | Teren | [`terrain-measure`](recon/phase9-recon/terrain-measure.md) (sim/render): pomiar `PassabilityCache::update` i `TerrainRenderer::update` na mapach 256 i 1024 | 572/126 | | | |
| 11 | Teren | [`terrain-state-core`](recon/phase9-recon/terrain-state-core.md) (sim): `TerrainState` z mutatorami, reguły przez wartość, `World` przekazuje dalej; po 2 | 1656/819 | | | |
| 12 | Teren | [`terrain-writers-a`](recon/phase9-recon/terrain-writers-a.md) (sim): drzewa, pola, domy i plany piszą przez mutatory; po 11 | 1430/259 | | | |
| 13 | Teren | [`terrain-writers-b`](recon/phase9-recon/terrain-writers-b.md) (sim): kopanie, wyrównywanie, komendy edycji, setup, generator; asercja `pending.empty()`; po 12 | 2969/521 | | | |
| 14 | Zależności nagłówków | `header-measure` (sim/game): pomiar przebudowy po dotknięciu `world.hpp` i próba na najczęściej dołączającym pliku; dalsza praca tylko przy wyraźnym zysku | 300/50 | | | |

Zakres i kolejność do 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md). Plasterki terenu (10–13) mogą iść równolegle z ekranami (3–7).

## Audyt

Marker: `4e66b37a` (21.12, audyt fazy 8: pola stanu, determinizm, parsery, otwarte poprawki, długi bieg MP z zapisem i
powrotem do gry). Nieaudytowane od markera do `main`: lokalne polecenia edycji terenu i testy zgodności stanu oraz zapisów.
