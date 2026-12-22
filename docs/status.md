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
| 10: Edytor | Edytor map z paneli gry, format mapy z warstwami terenu i moduł nakładek ([projekt](design/editor-generator.md)) | w toku | 0.5 |
| 11: Generator | Generator map od układu graczy w dół ([projekt](design/editor-generator.md#generator)) | | 0.6 |
| 12: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | Kompletna potyczka ([ADR-0054](decisions/0054-scope-of-1-0.md)) | | 1.0 |
| Dalej: kampanie | Kampanie TSK i TPR, rozbudowa edytora; wstrzymane etapy: AI ([0030](decisions/0030-enemy-ai.md), 12/14) i zdarzenia ([0031](decisions/0031-mission-events.md), 7/11) | | |
| Dalej: reszta | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 10: etapy

| Etap | ADR | Plasterki (zrobione/wszystkie) | Status |
|---|---|:---:|:---:|
| Research i projekt | | 0/5 | |

Etapy z kodem powstają z projektu (21), cięte na trzy niezależne tory: najpierw mały plasterek ze wspólnymi
interfejsami, potem trzy sloty naraz.

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 17 | Research i projekt | Research: własny format mapy z warstwami terenu ([ustalenia](design/editor-generator.md#layered-terrain-and-the-map-format)), warianty i wpływ na zapis i hash | ? | | | |
| 18 | Research i projekt | Research: pędzle i cofanie zmian ([ustalenia](design/editor-generator.md#editor)); odświeżanie tylko zmienianego kawałka mapy ([pomiary](design/terrain-state.md)) | ? | | | |
| 19 | Research i projekt | Research: osadzenie edytora w grze, czyli panele, kamera i rysowanie bez trwającego meczu ([ekrany](design/screen-contract.md)) | ? | | | |
| 20 | Research i projekt | Research: moduł nakładek ([ustalenia](design/editor-generator.md#overlays-gizmo)) | ? | | | |
| 21 | Research i projekt | Projekt edytora z wariantami, przegląd, pytania do właściciela zebrane w jednej wiadomości, ADR-y i podział na tory; po 17–20 | ? | | | |

Zakres i kolejność do 1.0: [ADR-0054](decisions/0054-scope-of-1-0.md). 17–20 idą równolegle.

## Audyt

Marker: `35831e00` (22.12, koniec fazy 9: `TerrainState`, ekrany, zapis i uruchamianie meczu, ustawienia strony edytora,
mgła w lobby; bez poważnych uwag). Poza przeglądem: wygląd strony edytora i lobby, przejście na WinLibs. Nieaudytowane od
markera do `main`: nic.
