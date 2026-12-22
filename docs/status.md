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
| Ekrany i uruchamianie meczu | [0051](decisions/0051-screen-contract-and-match-launcher.md) | 0/7 | |
| Teren | [0052](decisions/0052-terrain-state.md) | 0/4 | |
| Zależności nagłówków | | 0/1 | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 3 | Ekrany i uruchamianie meczu | [`screen-core`](recon/phase9-recon/screen-core.md) (game): stos ekranów, menu i mecz jako ekrany; `Shell` woła tylko górny | 1500/650 | | | |
| 4 | Ekrany i uruchamianie meczu | [`run-paths`](recon/phase9-recon/run-paths.md) (game): `RunPaths` i małe struktury opcji dla `GameSession` i `MatchScreen` | 823/202 | | | |
| 5 | Ekrany i uruchamianie meczu | [`screen-flow`](recon/phase9-recon/screen-flow.md) (game): `ScreenFlow` zastępuje dwa switche i flagi powrotu; po 3 | 1400/700 | | | |
| 6 | Ekrany i uruchamianie meczu | [`editor-page`](recon/phase9-recon/editor-page.md) (game/menu): przycisk w trybie deweloperskim, strona i ekran edytora jako zaślepki; pierwszy efekt widoczny w grze; po 5 | 900/650 | | | |
| 7 | Ekrany i uruchamianie meczu | [`match-saver`](recon/phase9-recon/match-saver.md) (game): zapis meczu jako osobna część ekranu meczu; po 4 i 5 | 600/450 | | | |
| 8 | Ekrany i uruchamianie meczu | [`match-launcher`](recon/phase9-recon/match-launcher.md) (game): jedno miejsce uruchamiania meczu zamiast czterech funkcji; po 7 | 1000/900 | | | |
| 9 | Ekrany i uruchamianie meczu | [`editor-play`](recon/phase9-recon/editor-play.md) (game): szybka gra z edytora i powrót do niego, ładowanie i błąd na górnym ekranie; po 6 i 8 | 900/350 | | | |
| 10 | Teren | [`terrain-measure`](recon/phase9-recon/terrain-measure.md) (sim/render): pomiar przechodniości i rysowania terenu na mapach 256 i 1024; na bezczynnej maszynie | 570/130 | | | |
| 11 | Teren | [`terrain-state-core`](recon/phase9-recon/terrain-state-core.md) (sim): `TerrainState` z mutatorami, `World` przekazuje dalej | 1500/820 | | | |
| 12 | Teren | [`terrain-writers-a`](recon/phase9-recon/terrain-writers-a.md) (sim): drzewa, pola, domy i plany piszą przez mutatory; po 11 | 1250/110 | | | |
| 13 | Teren | [`terrain-writers-b`](recon/phase9-recon/terrain-writers-b.md) (sim): reszta zapisów `World` i usunięcie starej ewidencji zmian; po 12 | 1250/180 | | | |
| 14 | Zależności nagłówków | `header-measure` (sim/game): pomiar przebudowy po dotknięciu `world.hpp` i próba na najczęściej dołączającym pliku; dalsza praca tylko przy wyraźnym zysku | 300/50 | | | |

Zakres i kolejność do 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md). Dwa równoległe tory: ekrany (3–9) i teren (10–13), każdy w swoim slocie; wspólny jest tylko `tests/CMakeLists.txt`. Tor terenu zaczyna się od 11, bo pomiar (10) wymaga maszyny bez innych buildów.

## Audyt

Marker: `958142af` (22.12, przegląd zmian po audycie fazy 8: polecenia edycji terenu w scenariuszach, testy zgodności
stanu i zapisów, sprawdzone celowo wprowadzonymi błędami). Nieaudytowane od markera do `main`: polecenie `demolish` w
scenariuszach, testy pilnujące terenu, przejście na WinLibs.
