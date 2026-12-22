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
| Format mapy | [0055](decisions/0055-own-map-format.md) | 0/9 | w toku |
| Nakładki | [0056](decisions/0056-gizmo-module.md) | 0/6 | w toku |
| Edytor: szkielet | [0057](decisions/0057-mapdoc-module.md) | 1/4 | w toku |
| Edytor: teren | | 0/4 | |
| Edytor: baza i gracze | | 0/3 | |
| Edytor: menu i sprawdzanie | | 0/3 | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie`; `?` to plasterek niezmapowany.

Opis każdego plasterka jest w tabeli jego projektu: F w [map-format.md](design/map-format.md), G w
[gizmo.md](design/gizmo.md), S, A, B i C w [editor.md](design/editor.md#slices). Rozmiary to szacunki z projektów;
S1, F5 i G1 (zapis, `sim` albo nowy moduł) dostają mapę przed startem.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| F7 | Format mapy | Wspólna reguła miejsc na kopalnie | 250/100 | w toku | 212 | |
| F1 | Format mapy | Zapis i odczyt mapy z samym terenem | 500/600 | w toku | 212 | |
| S1a | Edytor: szkielet | Malowanie i usuwanie drzew i obiektów w edytorze, moduł dokumentu mapy ([mapa](recon/mapdoc-recon/s1.md)); po F1 | 1200/700 | | | |
| S1b | Edytor: szkielet | Cofanie i ponawianie, pomiar przebudowy świata; po S1a | 800/450 | | | |
| F2 | Format mapy | Domy, jednostki, gracze i teksty w mapie, sprawdzanie poprawności; po F1 | 500/600 | | | |
| G1a | Nakładki | Moduł nakładek i warstwy przechodniości, bez rysowania ([mapa](recon/gizmo-recon/g1.md)) | 450/390 | w toku | 212 | |
| G1b | Nakładki | Pierwsza nakładka widoczna w meczu (przechodniość); po G1a | 800/410 | | | |
| F3a | Format mapy | Granie na naszej mapie dla jednego gracza, nasze mapy na listach; po F2 | 700/300 | | | |
| S2 | Edytor: szkielet | Cała pętla: zapisz, zagraj, wróć; kolumna z zakładkami; po S1b i F3a | 900/450 | | | |
| F5 | Format mapy | Grunt pod złożem i docelowe wysokości w `sim`, zapis v95; po F3a | 700/400 | | | |
| F3b | Format mapy | Nasza mapa w lobby: hash, miejsca graczy, serwer dedykowany; po F3a | 500/200 | | | |
| A1 | Edytor: teren | Pędzel rodzajów terenu; po S2 i F7 | 600/300 | | | |
| B3 | Edytor: baza i gracze | Strona graczy: miejsca, drużyny, kolory, starty; po S2 | 400/300 | | | |
| C1 | Edytor: menu i sprawdzanie | Nowa mapa (trawa, opcja lekko urozmaicona), otwieranie, zapis, przyciski cofania; po S2 | 650/480 | | | |
| F8 | Format mapy | Mapa z Remake zapisana jako nasza kopia; po F2 i F5 | 300/200 | | | |
| A2 | Edytor: teren | Pędzle wysokości; po A1 | 300/300 | | | |
| B1 | Edytor: baza i gracze | Domy, drogi, pola; po S2 i B3 | 750/400 | | | |
| A3 | Edytor: teren | Złoża i obiekty; po A2 i F5 | 400/300 | | | |
| A5 | Edytor: teren | Usunięcie starego pędzla `--terrain-editor`; po A2 | 500/-400 | | | |
| B2 | Edytor: baza i gracze | Jednostki, oddziały, towary, edycja postawionego domu; po B1 | 900/500 | | | |
| C2 | Edytor: menu i sprawdzanie | Sprawdzanie mapy i liczniki zasobów; po S2 i B3 | 500/350 | | | |
| G2 | Nakładki | Panel włączania nakładek; po G1 | 500/180 | | | |
| G3 | Nakładki | Siatka, wysokości, rodzaje, pozostałe warstwy terenu; po G1 | 600/400 | | | |
| A4 | Nakładki | Warstwa stromości; po G1 | 250/80 | | | |
| G4 | Nakładki | Nakładki na minimapie; po G1 | 350/80 | | | |
| C3 | Edytor: menu i sprawdzanie | Minimapa z domami i jednostkami, nakładki w edytorze; po S2, G2 i G4 | 500/200 | | | |
| F4 | Format mapy | Podgląd i strony menu dla obu formatów; po F3a | 900/350 | | | |
| F6 | Format mapy | Osiadanie góry i grunt po węglu; po F5, czeka na decyzję właściciela | 500/250 | | | |

G5 (trasy i zajętość jednostek) i G6 (warstwy AI) wchodzą z fazą 12. Zakres i kolejność do 1.0:
[ADR-0054](decisions/0054-scope-of-1-0.md).

## Audyt

Marker: `35831e00` (22.12, koniec fazy 9: `TerrainState`, ekrany, zapis i uruchamianie meczu, ustawienia strony edytora,
mgła w lobby; bez poważnych uwag). Poza przeglądem: wygląd strony edytora i lobby, przejście na WinLibs. Nieaudytowane od
markera do `main`: limit graczy na serwerze i przerwany start przy innej mapie (`host`, `server`, `game`), czat przy
powrocie do meczu, usuwanie `HandLeft` przy wznowieniu zapisu (`host`, `sim`), narzędzie `map_stats`.
