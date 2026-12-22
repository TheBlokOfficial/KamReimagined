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
| Format mapy | [0055](decisions/0055-own-map-format.md) | 9/9 | ✓ |
| Nakładki | [0056](decisions/0056-gizmo-module.md) | 6/6 | ✓ |
| Edytor: szkielet | [0057](decisions/0057-mapdoc-module.md) | 7/7 | ✓ |
| Edytor: teren | | 2/4 | w toku |
| Edytor: baza i gracze | | 1/3 | w toku |
| Edytor: menu i sprawdzanie | | 3/5 | w toku |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany.

Opis każdego plasterka jest w tabeli jego projektu: F w [map-format.md](design/map-format.md), G w
[gizmo.md](design/gizmo.md), S, A, B i C w [editor.md](design/editor.md#slices). Rozmiary to szacunki z projektów.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| C1 | Edytor: menu i sprawdzanie | [Strona menu](design/editor-panel.md#menu-and-pages-without-a-tab) wspólna z meczem: nowa mapa, wczytanie, zapis, ustawienia, „Zamknij edytor”; pytanie o niezapisane zmiany jest gotowe | 450/250 | | | |
| K1 | Kompilacje | Zmiana w głównych nagłówkach `sim` i `data` ma przebudowywać kilkadziesiąt plików zamiast ok. 316: rozbicie nagłówków, potem prekompilowane nagłówki, jeśli pomiar pokaże zysk ([diagnoza](recon/build-recon/build-time.md)); przed kodem mapa | ? | | | |
| B1 | Edytor: baza i gracze | Domy, drogi, pola | 750/400 | | | |
| A3 | Edytor: teren | Strona obiektów: kamienie, ruiny i reszta obok drzew (złoża są już w Malowaniu) | 400/250 | | | |
| A5 | Edytor: teren | Usunięcie starego pędzla `--terrain-editor` | 500/-400 | | | |
| B2 | Edytor: baza i gracze | Jednostki, oddziały (także obrót, szyk i zmiana liczebności postawionego), towary, edycja postawionego domu; najpierw obrazki strony do wyboru; po B1 | 900/500 | | | |
| C2 | Edytor: menu i sprawdzanie | Sprawdzanie błędów mapy (co nie pozwala jej ruszyć lub straciło miejsce po malowaniu), lista i F3 | 250/200 | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `35831e00` (22.12, koniec fazy 9, bez poważnych uwag). Nieaudytowane od markera do `main`
(`git log 35831e00..main`): `sim` z formatem zapisu, `content` z formatem mapy, `mapdoc`, `host` i `server`, `game`,
`render` i `gizmo`, `menu`, `tools` i build.
