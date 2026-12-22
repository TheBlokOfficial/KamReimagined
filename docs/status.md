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
| 9: Rdzeń | Porządki w `Shell`, `Application` i `World` przed edytorem ([projekt](design/core-split.md)) | ✓ | |
| 10: Edytor | Edytor map z paneli gry ([zakres i projekt](design/editor.md)), [format mapy](design/map-format.md), [nakładki](design/gizmo.md) | w toku | 0.5 |
| 11: Generator | Generator map od układu graczy w dół ([ustalenia i materiały](design/editor-generator.md#generator)) | | 0.6 |
| 12: Autonomiczne AI | Własne AI v1 przez `PlayerView` ([szkic](design/skirmish-ai.md)), turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | Kompletna potyczka ([ADR-0054](decisions/0054-scope-of-1-0.md)) | | 1.0 |
| Dalej: kampanie | Kampanie TSK i TPR, rozbudowa edytora; wstrzymane etapy: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | |
| Dalej: reszta | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 10: etapy

| Etap | ADR | Plasterki (zrobione/wszystkie) | Status |
|---|---|:---:|:---:|
| Research i projekt | | 5/5 | ✓ |
| Format mapy | [0055](decisions/0055-own-map-format.md) | 8/9 | w toku |
| Nakładki | [0056](decisions/0056-gizmo-module.md) | 6/6 | ✓ |
| Edytor: szkielet | [0057](decisions/0057-mapdoc-module.md) | 7/7 | ✓ |
| Edytor: teren | | 1/4 | w toku |
| Edytor: baza i gracze | | 0/3 | |
| Edytor: menu i sprawdzanie | | 2/5 | w toku |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany.

Opis każdego plasterka jest w tabeli jego projektu: F w [map-format.md](design/map-format.md), G w
[gizmo.md](design/gizmo.md), S, A, B i C w [editor.md](design/editor.md#slices). Rozmiary to szacunki z projektów;
F6 (`sim`) dostaje mapę przed startem.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| C4 | Edytor: menu i sprawdzanie | Lewy panel ([projekt](design/editor-panel.md)): wygląd B5 przyjęty; ikony, gracze, zakładki, podzakładki i stopka, potem strona terenu | 700/500 | w toku | 215 | |
| B3 | Edytor: baza i gracze | Strona graczy (dodawanie, usuwanie, drużyny i kolory są gotowe w dokumencie mapy); po C4 | 300/250 | | | |
| C1 | Edytor: menu i sprawdzanie | Strona menu: nowa mapa (tworzenie, także lekko urozmaiconej, jest gotowe w dokumencie mapy), otwieranie, zapis; po C4 | 450/250 | | | |
| A2 | Edytor: teren | Strona wysokości (pędzle są gotowe); po C4 | 200/150 | | | |
| B1 | Edytor: baza i gracze | Domy, drogi, pola; po B3 | 750/400 | | | |
| A3 | Edytor: teren | Złoża i obiekty; po A2 | 400/300 | | | |
| A5 | Edytor: teren | Usunięcie starego pędzla `--terrain-editor`; po A2 | 500/-400 | | | |
| B2 | Edytor: baza i gracze | Jednostki, oddziały, towary, edycja postawionego domu; po B1 | 900/500 | | | |
| C2 | Edytor: menu i sprawdzanie | Sprawdzanie błędów mapy (co nie pozwala jej ruszyć lub straciło miejsce po malowaniu), lista i F3; po B3 | 250/200 | | | |
| F6 | Format mapy | Osiadanie góry i grunt po węglu, miejsce na kopalnię obok węgla ([ADR-0059](decisions/0059-mining-reveals-the-ground.md), [mapa](recon/mining-ground-recon/f6-map.md)) | 1000/400 | w toku | 215 | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `35831e00` (22.12, koniec fazy 9: `TerrainState`, ekrany, zapis i uruchamianie meczu, ustawienia strony edytora,
mgła w lobby; bez poważnych uwag). Poza przeglądem: wygląd strony edytora i lobby, przejście na WinLibs. Nieaudytowane od
markera do `main`: limit graczy na serwerze i przerwany start przy innej mapie (`host`, `server`, `game`), czat przy
powrocie do meczu, usuwanie `HandLeft` przy wznowieniu zapisu (`host`, `sim`), narzędzie `map_stats`, format mapy z odczytem
cudzych plików (`content`), dokument mapy i cofanie (`mapdoc`), ekran edytora i opcja `--editor` (`game`), nakładki
(`gizmo`, `render`, `game`), wspólna reguła miejsc na kopalnie (`content`), nasze mapy w meczu, w lobby i na serwerze
(`content`, `game`, `server`), grunt pod górami i zapis v95 (`sim`, `content`), ciche usuwanie domów, jednostek i pól (`sim`),
zapis mapy i test z edytora (`mapdoc`, `game`), bezpieczne nadpisywanie mapy, kopia mapy z Remake i zamknięte miejsca
(`content`, `mapdoc`), pędzle rodzaju i wysokości, gracze w dokumencie mapy (`mapdoc`), minimapa, okienko warstw i strona
terenu w edytorze (`game`, `gizmo`, `data`), nowa mapa z urozmaiceniem (`mapdoc`), podgląd map obu formatów (`content`, `menu`).
